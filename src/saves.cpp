// The saves tab (saves.h)
#include "saves.h"

#include "mod_settings.h"
#include "save_slots.h"

#include "ps2/recomp.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace Saves
{
namespace
{
namespace fs = std::filesystem;

constexpr int Profiles = 4;
constexpr uintmax_t CardBytes = 528ull * 16384ull; // an 8 MB card's image: 16384 pages of 528 bytes

const char* const ProfileLabels[] = {"Profile 1", "Profile 2", "Profile 3", "Profile 4", nullptr};
char g_report[96] = "Nothing done yet";
const char* const ReportLabels[] = {g_report, nullptr};

int g_profile = -1;      // the row's index
fs::path Cards() { return fs::path(ps2_memcard_dir()); }
fs::path Root() { return Cards().parent_path(); }

// The profile chosen is a number in profile.txt in the settings folder, read as the game starts: profile 1 is the folder memcards (the
// saves from before profiles), the others memcards-2... (runtime: boot.cpp)
int ProfileRead()
{
    std::ifstream in(Root() / "profile.txt");
    int n = 1;
    if (in >> n)
    {
        return std::clamp(n, 1, Profiles) - 1;
    }
    return 0;
}

void ProfileWrite(int choice)
{
    std::ofstream out(Root() / "profile.txt");
    out << (choice + 1) << "\n";
    std::snprintf(g_report, sizeof(g_report), "Profile %d is used from the next start", choice + 1);
}

std::string Stamp()
{
    const std::time_t now = std::time(nullptr);
    const std::tm* local = std::localtime(&now);
    char text[32];
    std::strftime(text, sizeof(text), "%Y-%m-%d %H-%M-%S", local);
    return text;
}

// The backups, oldest first: "port0 2026-12-08 20-11-42.ps2" in the cards' backups folder
std::vector<fs::path> Backups()
{
    std::vector<fs::path> list;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator(Cards() / "backups", ec))
    {
        const std::string name = entry.path().filename().string();
        if (entry.path().extension() == ".ps2" && name.rfind("port0 ", 0) == 0)
        {
            list.push_back(entry.path());
        }
    }
    std::sort(list.begin(), list.end());
    return list;
}

bool Copy(const fs::path& from, const fs::path& to)
{
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    return fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
}

bool BackUpNow(const char* kind)
{
    const fs::path card = Cards() / "port0.ps2";
    std::error_code ec;
    if (!fs::exists(card, ec))
    {
        std::snprintf(g_report, sizeof(g_report), "There is no card to back up yet");
        return false;
    }
    const fs::path to = Cards() / "backups" / ("port0 " + Stamp() + ".ps2");
    if (!Copy(card, to))
    {
        std::snprintf(g_report, sizeof(g_report), "The backup could not be made");
        return false;
    }
    std::snprintf(g_report, sizeof(g_report), "%s: %s", kind, to.filename().string().c_str());
    return true;
}

// --- save files (saves.h)

constexpr size_t BackupsKept = 10;     // of each slot, as the runtime keeps of a card
constexpr int QuietFrames = 60;        // the card left alone this long before its saves are taken out
constexpr size_t SlotsListed = 1000;   // the slot row's room (the folder itself has no limit)
const char* const StorageLabels[] = {"PS2 memory card", "Save files", nullptr};
const char* const FolderLabels[] = {"Settings folder", "Documents", "iCloud Drive", "Dropbox", "OneDrive", "Custom", nullptr};
enum { FolderSettings, FolderDocuments, FolderICloud, FolderDropbox, FolderOneDrive, FolderCustom };
constexpr const char* SavesFolderName = "OpenOutbreak Saves";

int g_game = 0;                        // 1 File 1, 2 File 2
// The game's memory card job's "writing" word (the decompilation's MemcardWork.writing: 1 from the start of a save or a format
// until the job ends): File 1 0x308D80 + 0xA8, File 2 0x315FC0 + 0xE0
uint32_t g_writingWord = 0;

// save-files.txt in the settings folder: "storage=files" (else the card), "folder=<a path>" (else the settings folder's)
struct Config
{
    bool loaded = false;
    bool files = false;
    std::string folder;
} g_config;

fs::path SettingsFolder() { return fs::path(ps2_settings_dir()); }

void Report(const std::string& text) { std::snprintf(g_report, sizeof(g_report), "%s", text.c_str()); }

int64_t Now() { return static_cast<int64_t>(std::time(nullptr)); }

Config& Settings()
{
    if (!g_config.loaded)
    {
        g_config.loaded = true;
        std::ifstream in(SettingsFolder() / "save-files.txt");
        for (std::string line; std::getline(in, line);)
        {
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
            if (line == "storage=files")
            {
                g_config.files = true;
            }
            else if (line.rfind("folder=", 0) == 0)
            {
                g_config.folder = line.substr(7);
            }
        }
    }
    return g_config;
}

bool SettingsWrite()
{
    const std::string text = std::string("storage=") + (g_config.files ? "files" : "card") + "\nfolder=" + g_config.folder + "\n";
    std::string why;
    if (!SaveFile::WriteSafely(SettingsFolder() / "save-files.txt", std::vector<uint8_t>(text.begin(), text.end()), why))
    {
        Report("The choice could not be kept: " + why);
        return false;
    }
    return true;
}

fs::path Home()
{
    const char* home = std::getenv("HOME");
    if (home == nullptr)
    {
        home = std::getenv("USERPROFILE");
    }
    return home != nullptr ? fs::path(home) : fs::path();
}

// Where a folder choice keeps the saves: an empty path when this computer has no such place
fs::path FolderOf(int choice)
{
    const fs::path home = Home();
    fs::path parent;
    switch (choice)
    {
    case FolderSettings:
        return fs::path(ps2_settings_root()) / SavesFolderName;
    case FolderDocuments:
        parent = home / "Documents";
        break;
    case FolderICloud:
        parent = home / "Library" / "Mobile Documents" / "com~apple~CloudDocs";
        break;
    case FolderDropbox:
        parent = home / "Dropbox";
        break;
    case FolderOneDrive:
        parent = home / "OneDrive";
        break;
    default:
        return {};
    }
    std::error_code ec;
    return !home.empty() && fs::is_directory(parent, ec) ? parent / SavesFolderName : fs::path();
}

fs::path SavesRoot() { return Settings().folder.empty() ? FolderOf(FolderSettings) : fs::path(Settings().folder); }

// The profile this run plays: 1 for the folder memcards, N for memcards-N; 0 when the run was given its own memory card folder
// (--memcards: a test run with its own card), which then keeps the card
int SessionProfile()
{
    const std::string leaf = Cards().filename().string();
    if (leaf == "memcards")
    {
        return 1;
    }
    const int n = leaf.rfind("memcards-", 0) == 0 ? std::atoi(leaf.c_str() + 9) : 0;
    return n >= 2 && n <= 8 ? n : 0;
}

fs::path SlotFolder() { return SavesRoot() / (g_game == 2 ? "File 2" : "File 1") / ("Profile " + std::to_string(std::max(SessionProfile(), 1))); }

// The slot the profile plays from the next start: its name in active.txt beside the slots
std::string g_active;
bool g_activeKnown = false; // (read once: the settings screen asks every frame it is up)

std::string ActiveRead()
{
    if (!g_activeKnown)
    {
        g_activeKnown = true;
        g_active.clear();
        std::ifstream in(SlotFolder() / "active.txt");
        std::getline(in, g_active);
    }
    return g_active;
}

bool ActiveWrite(const std::string& slot)
{
    std::string why;
    if (!SaveFile::WriteSafely(SlotFolder() / "active.txt", std::vector<uint8_t>(slot.begin(), slot.end()), why))
    {
        Report("The slot could not be chosen: " + why);
        return false;
    }
    g_active = slot;
    g_activeKnown = true;
    return true;
}

// The slot row's choices: the slots' names, kept at fixed places so the settings screen can hold on to them
std::deque<std::string> g_names;                       // every name seen (never removed: the labels point into it)
std::vector<std::string> g_slots;                      // the slots now, in the row's order
const char* g_slotLabels[SlotsListed + 1] = {"-", nullptr};
bool g_slotsListed = false;

void SlotsRefresh()
{
    g_slotsListed = true;
    g_slots = SaveSlots::List(SlotFolder());
    if (g_slots.size() > SlotsListed)
    {
        std::fprintf(stderr, "saves: %zu save slots; the Save slot row lists the first %zu\n", g_slots.size(), SlotsListed);
        g_slots.resize(SlotsListed);
    }
    size_t n = 0;
    for (const std::string& slot : g_slots)
    {
        auto kept = std::find(g_names.begin(), g_names.end(), slot);
        g_slotLabels[n++] = (kept != g_names.end() ? *kept : g_names.emplace_back(slot)).c_str();
    }
    if (n == 0)
    {
        g_slotLabels[n++] = "-";
    }
    g_slotLabels[n] = nullptr;
}

int SlotRead()
{
    if (!g_slotsListed)
    {
        SlotsRefresh();
    }
    const auto at = std::find(g_slots.begin(), g_slots.end(), ActiveRead());
    return at != g_slots.end() ? static_cast<int>(at - g_slots.begin()) : 0;
}

void SlotWrite(int choice)
{
    if (choice >= 0 && choice < static_cast<int>(g_slots.size()) && ActiveWrite(g_slots[static_cast<size_t>(choice)]))
    {
        Report(g_slots[static_cast<size_t>(choice)] + " is played from the next start");
    }
}

int StorageRead() { return Settings().files ? 1 : 0; }

void StorageWrite(int choice)
{
    Settings().files = choice != 0;
    if (SettingsWrite())
    {
        Report(choice != 0 ? "Saves are kept as files from the next start" : "Saves are kept on the card from the next start");
    }
}

bool FilesChosen() { return Settings().files; }

void FolderMoved();

int FolderRead()
{
    if (Settings().folder.empty())
    {
        return FolderSettings;
    }
    for (int choice = FolderDocuments; choice < FolderCustom; choice++)
    {
        if (FolderOf(choice) == fs::path(Settings().folder))
        {
            return choice;
        }
    }
    return FolderCustom;
}

// The save folder chosen: the saves there now are copied to the new place (never moved, and never over a file already there), so
// nothing is lost whichever folder is looked at later
void FolderWrite(int choice)
{
    if (choice == FolderCustom)
    {
        Report(FolderRead() == FolderCustom ? "The folder is the one in save-files.txt" : "Write folder=<path> in save-files.txt");
        return;
    }
    const fs::path to = FolderOf(choice);
    if (to.empty())
    {
        Report(std::string("This computer has no ") + FolderLabels[choice] + " folder");
        return;
    }
    const fs::path from = SavesRoot();
    std::error_code ec;
    if (from != to && fs::is_directory(from, ec))
    {
        fs::create_directories(to, ec);
        fs::copy(from, to, fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
        if (ec)
        {
            Report("The saves could not be copied there: " + ec.message());
            return;
        }
    }
    Settings().folder = choice == FolderSettings ? std::string() : to.string();
    if (!SettingsWrite())
    {
        Settings().folder = from == FolderOf(FolderSettings) ? std::string() : from.string();
        return;
    }
    // From now on: this run's next save goes to the new folder too, which has everything the old one had
    g_activeKnown = false;
    SlotsRefresh();
    FolderMoved();
    Report(std::string("Saves are now kept in ") + FolderLabels[choice]);
}

// --- playing from a slot

std::string g_playing;        // the slot whose card image the game has (empty: the game has a real card image)
fs::path g_work;              // that image
unsigned g_writesSeen = 0;
int g_quiet = 0;
bool g_unsaved = false;       // the image has writes not yet in the slot's file

fs::path UnsavedMarker(const fs::path& work) { return fs::path(work).concat(".unsaved"); }

// The marker beside the image while it holds a save not yet in the slot's file: the slot's name and folder
void MarkUnsaved()
{
    std::ofstream marker(UnsavedMarker(g_work));
    marker << g_playing << "\n" << SlotFolder().string() << "\n";
}

void FolderMoved()
{
    if (g_unsaved)
    {
        MarkUnsaved();
    }
}

// A card image left by a run that ended before its saves were taken out (the marker names the slot): taken out now. An image that
// does not read is kept aside under a dated name, never thrown away
void RecoverUnsaved(const fs::path& work)
{
    std::error_code ec;
    const fs::path marker = UnsavedMarker(work);
    if (!fs::exists(marker, ec) || !fs::exists(work, ec))
    {
        return;
    }
    std::string slot, folder, why;
    {
        std::ifstream in(marker);
        std::getline(in, slot);
        std::getline(in, folder);
    }
    bool wrote = false;
    if (!slot.empty() && !folder.empty() && SaveSlots::ImageToSlot(work, SaveSlots::Path(folder, slot), static_cast<uint32_t>(g_game), Now(), wrote, why))
    {
        std::fprintf(stderr, "saves: the last run's save taken into %s\n", slot.c_str());
    }
    else
    {
        const fs::path aside = work.parent_path() / ("unsaved " + SaveSlots::Stamp(Now()) + ".ps2");
        fs::rename(work, aside, ec);
        std::fprintf(stderr, "saves: the last run's card could not be taken into a save file (%s); it is kept as %s\n", why.c_str(),
                     aside.string().c_str());
        Report("Last run's save was not kept: see " + aside.filename().string());
    }
    fs::remove(marker, ec);
}

// A backup the player asked to put back (restore.txt names the slot): done now, before the slot is played
void RestorePending(const fs::path& folder)
{
    std::error_code ec;
    const fs::path pending = folder / "restore.txt";
    std::string slot, restored, why;
    {
        std::ifstream in(pending);
        std::getline(in, slot);
    }
    if (slot.empty())
    {
        return;
    }
    fs::remove(pending, ec);
    if (SaveSlots::RestoreNewest(folder, slot, Now(), restored, why))
    {
        Report("Put back: " + restored);
    }
    else
    {
        Report("The backup was not put back: " + why);
    }
}

// The card image the game plays from (ps2_memcard_set_image: asked once, when the game first uses the card): the profile's slot
// laid out as a card, or NULL for the real card image
const char* CardImage()
{
    static std::string path;
    const int profile = SessionProfile();
    const fs::path work = SettingsFolder() / "save-files" / ("profile-" + std::to_string(std::max(profile, 1)) + ".ps2");
    RecoverUnsaved(work);
    if (!FilesChosen() || profile == 0)
    {
        return nullptr;
    }
    const fs::path folder = SlotFolder();
    const uint32_t game = static_cast<uint32_t>(g_game);
    std::string slot, why;
    // The saves on the card image this profile used before, once
    switch (SaveSlots::ImportOnce(Cards() / "port0.ps2", folder, game, Now(), slot, why))
    {
    case SaveSlots::Import::Imported:
        ActiveWrite(slot);
        std::fprintf(stderr, "saves: the memory card's saves copied into %s\n", slot.c_str());
        break;
    case SaveSlots::Import::Failed:
        std::fprintf(stderr, "saves: the memory card's saves were not copied into a save file: %s\n", why.c_str());
        Report("The card was not brought in: " + why);
        break;
    default:
        break;
    }
    RestorePending(folder);
    // The slot to play: the chosen one, else the first there is, else a new one
    std::vector<std::string> slots = SaveSlots::List(folder);
    slot = ActiveRead();
    if (std::find(slots.begin(), slots.end(), slot) == slots.end())
    {
        slot = slots.empty() ? "Save 1" : slots.front();
        if (slots.empty() && !SaveSlots::NewSlot(folder, slot, game, Now(), why))
        {
            std::fprintf(stderr, "saves: no save file could be made in %s (%s): the memory card is used\n", folder.string().c_str(), why.c_str());
            Report("Save files cannot be written: " + why);
            return nullptr; // (said on the Saves tab and in the log: the game still needs somewhere to save)
        }
        ActiveWrite(slot);
    }
    bool made = false;
    if (!SaveSlots::BackUp(folder, slot, Now(), BackupsKept, made, why))
    {
        std::fprintf(stderr, "saves: %s\n", why.c_str());
    }
    if (!SaveSlots::SlotToImage(SaveSlots::Path(folder, slot), work, why))
    {
        // The slot's file is damaged: it is left exactly as it is (a backup can be put back from the Saves tab), and this run plays
        // a new slot so that nothing the player does now is lost either
        const std::string fresh = SaveSlots::FreeName(folder, "Save");
        std::fprintf(stderr, "saves: %s could not be played (%s)\n", slot.c_str(), why.c_str());
        Report(slot + " is damaged; playing " + fresh);
        if (!SaveSlots::NewSlot(folder, fresh, game, Now(), why) || !SaveSlots::SlotToImage(SaveSlots::Path(folder, fresh), work, why))
        {
            std::fprintf(stderr, "saves: no save file could be made (%s): the memory card is used\n", why.c_str());
            return nullptr;
        }
        slot = fresh; // (for this run only: the chosen slot stays chosen)
    }
    g_playing = slot;
    g_work = work;
    g_writesSeen = ps2_memcard_writes();
    SlotsRefresh();
    std::fprintf(stderr, "saves: playing the save file %s\n", SaveSlots::Path(folder, slot).string().c_str());
    path = work.string();
    return path.c_str();
}

bool GameWriting() { return g_writingWord != 0 && rd32(g_writingWord) != 0; }

void BackUpAction()
{
    if (!FilesChosen())
    {
        BackUpNow("Backed up");
        return;
    }
    const std::string slot = g_playing.empty() ? ActiveRead() : g_playing;
    bool made = false;
    std::string why;
    if (!SaveSlots::BackUp(SlotFolder(), slot, Now(), BackupsKept, made, why))
    {
        Report("The backup could not be made: " + why);
        return;
    }
    Report((made ? "Backed up: " : "Already backed up: ") + slot);
}

// --- the slots' actions (while saves are kept as files)

int FilesShown() { return FilesChosen() ? 1 : 0; }
int FilesAvailable() { return FilesChosen() && SessionProfile() != 0 ? 1 : 0; }

void NewSlotAction()
{
    const std::string slot = SaveSlots::FreeName(SlotFolder(), "Save");
    std::string why;
    if (!SaveSlots::NewSlot(SlotFolder(), slot, static_cast<uint32_t>(g_game), Now(), why))
    {
        Report("The slot could not be made: " + why);
        return;
    }
    SlotsRefresh();
    if (ActiveWrite(slot))
    {
        Report(slot + " is new, and played from the next start");
    }
}

void CopySlotAction()
{
    const std::string from = g_playing.empty() ? ActiveRead() : g_playing;
    const std::string to = SaveSlots::FreeName(SlotFolder(), from + " copy");
    std::vector<uint8_t> bytes;
    SaveFile::Save check;
    std::string why;
    if (!SaveFile::ReadAll(SaveSlots::Path(SlotFolder(), from), bytes, why) || !SaveFile::Decode(bytes, check, why) ||
        !SaveFile::WriteSafely(SaveSlots::Path(SlotFolder(), to), bytes, why))
    {
        Report("The copy could not be made: " + why);
        return;
    }
    SlotsRefresh();
    Report("Copied to: " + to);
}

// The slot as a PS2 memory card image (PCSX2's .ps2), in "PS2 cards" beside the slots: for an emulator, or for the card way of
// keeping saves (through the import folder)
void CardFromSlotAction()
{
    const std::string slot = g_playing.empty() ? ActiveRead() : g_playing;
    const fs::path to = SlotFolder() / "PS2 cards" / (slot + ".ps2");
    std::string why;
    if (!SaveSlots::SlotToImage(SaveSlots::Path(SlotFolder(), slot), to, why))
    {
        Report("The card could not be written: " + why);
        return;
    }
    Report("Written: PS2 cards/" + to.filename().string());
}

// The newest backup put back over the card, the card as it is kept first (so a restore can be undone by restoring again)
void RestoreAction()
{
    if (FilesChosen())
    {
        // The game holds the save it loaded in its memory and would write it over a file put back now: so the chosen slot's
        // backup is put back as the game next starts, before that slot is played (CardImage)
        const std::string slot = ActiveRead();
        std::string why;
        if (SaveSlots::Backups(SlotFolder(), slot).empty())
        {
            Report("There is no backup of " + slot + " to put back");
        }
        else if (SaveFile::WriteSafely(SlotFolder() / "restore.txt", std::vector<uint8_t>(slot.begin(), slot.end()), why))
        {
            Report("The newest backup is put back at the next start");
        }
        else
        {
            Report("The backup could not be put back: " + why);
        }
        return;
    }
    const std::vector<fs::path> backups = Backups();
    if (backups.empty())
    {
        std::snprintf(g_report, sizeof(g_report), "There is no backup to put back");
        return;
    }
    const fs::path newest = backups.back();
    if (!BackUpNow("Kept first"))
    {
        return;
    }
    if (!Copy(newest, Cards() / "port0.ps2"))
    {
        std::snprintf(g_report, sizeof(g_report), "The backup could not be put back");
        return;
    }
    std::snprintf(g_report, sizeof(g_report), "Put back: %s", newest.filename().string().c_str());
}

// The newest .ps2 card in the import folder (next to the cards) as the card, the card as it is kept first
void ImportAction()
{
    const fs::path folder = Root() / "import";
    std::error_code ec;
    fs::create_directories(folder, ec);
    fs::path newest;
    fs::file_time_type newestTime{};
    for (const fs::directory_entry& entry : fs::directory_iterator(folder, ec))
    {
        if (entry.path().extension() == ".ps2" && (newest.empty() || entry.last_write_time() > newestTime))
        {
            newest = entry.path();
            newestTime = entry.last_write_time();
        }
    }
    if (newest.empty())
    {
        std::snprintf(g_report, sizeof(g_report), "Put a .ps2 card in the import folder first");
        return;
    }
    if (fs::file_size(newest, ec) != CardBytes)
    {
        std::snprintf(g_report, sizeof(g_report), "%s is not an 8 MB card with spare bytes", newest.filename().string().c_str());
        return;
    }
    if (FilesChosen())
    {
        std::string slot, why;
        if (!SaveSlots::ImportCard(newest, SlotFolder(), "PCSX2 card", static_cast<uint32_t>(g_game), Now(), slot, why))
        {
            Report("The card could not be brought in: " + why);
            return;
        }
        SlotsRefresh();
        Report("Brought in as the slot: " + slot);
        return;
    }
    if (fs::exists(Cards() / "port0.ps2", ec) && !BackUpNow("Kept first"))
    {
        return;
    }
    if (!Copy(newest, Cards() / "port0.ps2"))
    {
        std::snprintf(g_report, sizeof(g_report), "The card could not be brought in");
        return;
    }
    std::snprintf(g_report, sizeof(g_report), "Brought in: %s", newest.filename().string().c_str());
}
}

void Use(const char* game)
{
    g_game = std::strcmp(game, "file2") == 0 ? 2 : 1;
    g_writingWord = g_game == 2 ? 0x315FC0 + 0xE0 : 0x308D80 + 0xA8;
    ps2_memcard_set_image(CardImage);
}

void AddSettings()
{
    g_profile = ModSettings::AddKept({"Saves", "Saves", "Save profile", "Each profile has its own saves. Applies at the next start",
                                      ProfileLabels, 0, ProfileRead, ProfileWrite});
    ModSettings::AddKept({"Saves", nullptr, "Keep saves as", "A PS2 card image, or one plain file a save. Applies at the next start",
                          StorageLabels, 0, StorageRead, StorageWrite});
    ModSettings::AddKept({"Saves", nullptr, "Save slot", "The save file this profile plays. Applies at the next start", g_slotLabels, 0,
                          SlotRead, SlotWrite, FilesChosen});
    ModSettings::AddKept({"Saves", nullptr, "Save folder", "Where save files are kept. The saves are copied to the folder chosen",
                          FolderLabels, 0, FolderRead, FolderWrite, FilesChosen});
    ModSettings::AddKept({"Saves", "Backups", "Last result", "What the last backup, restore, import or slot action did", ReportLabels, 0,
                          [] { return 0; }, [](int) {}});
}

// Putting a card back or bringing one in is for the main menu: in a scenario the game is using the card (greyed there)
int InMainMenu() { return ps2_settings_in_play() == 0 ? 1 : 0; }

void AddActions(std::vector<Ps2GameAction>& actions)
{
    actions.push_back({"Saves", nullptr, "Back up the saves now", nullptr, BackUpAction, "Makes a copy of this profile's saves"});
    actions.push_back({"Saves", "Main menu only", "Put back the newest backup", InMainMenu, RestoreAction,
                       "Main menu only. Your saves become those of the last backup"});
    actions.push_back({"Saves", "Main menu only", "Bring in a PCSX2 card", InMainMenu, ImportAction,
                       "Main menu only. Uses the newest .ps2 card in the import folder"});
    actions.push_back({"Saves", "Save files", "New save slot", FilesAvailable, NewSlotAction,
                       "An empty save, played from the next start. This one is kept", FilesShown});
    actions.push_back({"Saves", "Save files", "Copy save to a new slot", FilesAvailable, CopySlotAction,
                       "A second copy of this save to play on from", FilesShown});
    actions.push_back({"Saves", "Save files", "Write save as a PS2 card", FilesAvailable, CardFromSlotAction,
                       "A copy of this save that PCSX2 can open", FilesShown});
}

// The game's card writes into the slot's file: once the card has been left alone for a second and the game's own save job has
// ended, so the card is never read half written. Until then a marker beside the image says it holds a save not yet in the file
// (taken out at the next start if this run ends first: RecoverUnsaved)
void Frame()
{
    if (g_playing.empty())
    {
        return;
    }
    const unsigned writes = ps2_memcard_writes();
    if (writes != g_writesSeen)
    {
        g_writesSeen = writes;
        g_quiet = 0;
        if (!g_unsaved)
        {
            g_unsaved = true;
            MarkUnsaved();
        }
        return;
    }
    if (!g_unsaved || ++g_quiet < QuietFrames || GameWriting())
    {
        return;
    }
    g_quiet = 0; // (a card that does not read yet is tried again in a second)
    bool wrote = false;
    std::string why;
    if (!SaveSlots::ImageToSlot(g_work, SaveSlots::Path(SlotFolder(), g_playing), static_cast<uint32_t>(g_game), Now(), wrote, why))
    {
        Report("Not saved to the file yet: " + why);
        return;
    }
    g_unsaved = false;
    std::error_code ec;
    fs::remove(UnsavedMarker(g_work), ec);
    if (wrote)
    {
        Report("Saved: " + g_playing);
    }
}
}
