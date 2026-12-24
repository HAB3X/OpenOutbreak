// The Saves tab's own code (src/saves.cpp) with stand-ins for the runtime and the settings list: keeping saves as files from the
// game's side. The card image handed to the game, the one-time import, the game's writes taken into the slot's file (only once
// the game has finished), a run that ended before that, the slot row and actions, the folder row. No disc and no game needed.
#include "saves.h"

#include "mod_settings.h"
#include "save_slots.h"

#include "ps2/recomp.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace fs = std::filesystem;

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);              \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

// --- the runtime's and the settings list's stand-ins
static std::string g_root, g_cards;
static const char* (*g_source)() = nullptr;
static unsigned g_writes = 0;
static int g_inPlay = 0;
static std::vector<uint8_t> g_memory(0x400000);
u8* ps2_mem = g_memory.data();
u32 ps2_io_read32(u32) { return 0; }
extern "C" const char* ps2_settings_root(void) { return g_root.c_str(); }
static std::string g_settings;
extern "C" const char* ps2_settings_dir(void) { return g_settings.c_str(); }
extern "C" const char* ps2_memcard_dir(void) { return g_cards.c_str(); }
extern "C" void ps2_memcard_set_image(const char* (*source)(void)) { g_source = source; }
extern "C" unsigned ps2_memcard_writes(void) { return g_writes; }
int ps2_settings_in_play(void) { return g_inPlay; }

namespace ModSettings
{
static std::vector<Row> g_rows;
int AddKept(const Row& row)
{
    g_rows.push_back(row);
    return static_cast<int>(g_rows.size()) - 1;
}
}

namespace
{
constexpr uint32_t WritingWord = 0x308D80 + 0xA8; // File 1's MemcardWork.writing

const ModSettings::Row& Row(const char* name)
{
    for (const ModSettings::Row& row : ModSettings::g_rows)
    {
        if (std::strcmp(row.name, name) == 0)
        {
            return row;
        }
    }
    std::printf("no row named %s\n", name);
    std::exit(1);
}

std::vector<std::string> Choices(const char* name)
{
    std::vector<std::string> labels;
    for (const char* const* label = Row(name).choices; *label != nullptr; label++)
    {
        labels.push_back(*label);
    }
    return labels;
}

std::string Result() { return Row("Last result").choices[0]; }

std::vector<Ps2GameAction> g_actions;
void Run(const char* name)
{
    for (const Ps2GameAction& action : g_actions)
    {
        if (std::strcmp(action.name, name) == 0)
        {
            action.run();
            return;
        }
    }
    std::printf("no action named %s\n", name);
    std::exit(1);
}
bool Available(const char* name)
{
    for (const Ps2GameAction& action : g_actions)
    {
        if (std::strcmp(action.name, name) == 0)
        {
            return action.available == nullptr || action.available() != 0;
        }
    }
    return false;
}

SaveCard::Card Sample(uint8_t seed)
{
    SaveCard::Card card;
    card.formatted = true;
    SaveCard::Folder save;
    save.name = "BISLPM-65428";
    save.files.push_back({"BISLPM-65428", 0x8497, {}, {}, std::vector<uint8_t>(229632, seed)});
    save.files.push_back({"icon.sys", 0x8497, {}, {}, std::vector<uint8_t>(964, 3)});
    card.folders.push_back(save);
    return card;
}

std::vector<uint8_t> Bytes(const fs::path& path)
{
    std::vector<uint8_t> bytes;
    std::string why;
    SaveFile::ReadAll(path, bytes, why);
    return bytes;
}

void Put(const fs::path& path, const std::vector<uint8_t>& bytes)
{
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

// "The game saved": the card image the game was given now holds `card`, written through the runtime
void GameWrites(const char* image, const SaveCard::Card& card)
{
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK(SaveCard::Build(card, bytes, why));
    Put(image, bytes);
    g_writes += 300;
}

void Frames(int count)
{
    for (int i = 0; i < count; i++)
    {
        Saves::Frame();
    }
}

SaveCard::Card Slot(const fs::path& folder, const std::string& slot)
{
    SaveFile::Save save;
    std::string why;
    if (!SaveFile::Load(SaveSlots::Path(folder, slot), save, why))
    {
        std::printf("slot %s: %s\n", slot.c_str(), why.c_str());
    }
    return save.card;
}
}

int main()
{
    std::freopen("/dev/null", "w", stderr); // (the saves' own log lines)
    const fs::path top = fs::temp_directory_path() / ("saves_tab_test_" + std::to_string(getpid()));
    fs::remove_all(top);
    const fs::path settings = top / "Game";
    fs::create_directories(settings / "memcards");
    fs::create_directories(top / "home" / "Documents");
    setenv("HOME", (top / "home").string().c_str(), 1);
    g_root = top.string() + "/";
    g_settings = settings.string();
    g_cards = (settings / "memcards").string();
    const fs::path folder = top / "OpenOutbreak Saves" / "File 1" / "Profile 1";
    const fs::path card = settings / "memcards" / "port0.ps2";
    std::vector<uint8_t> cardBytes;
    std::string why;
    CHECK(SaveCard::Build(Sample(1), cardBytes, why));
    Put(card, cardBytes);

    Saves::Use("file1");
    Saves::AddSettings();
    Saves::AddActions(g_actions);
    CHECK(g_source != nullptr);

    // As the original: the memory card. The game gets the real card image, no save file is made, the slot rows are not shown
    CHECK(Row("Keep saves as").read() == 0 && Row("Keep saves as").initial == 0);
    CHECK(g_source() == nullptr && !fs::exists(top / "OpenOutbreak Saves"));
    CHECK(!Row("Save slot").visible() && !Row("Save folder").visible() && !Available("New save slot"));
    Frames(200);
    CHECK(!fs::exists(top / "OpenOutbreak Saves"));

    // Save files chosen (kept in save-files.txt for the next start); at that start the card's saves are copied into a slot, the
    // card image is left as it was, and the game gets an image holding the same saves
    Row("Keep saves as").write(1);
    CHECK(Row("Keep saves as").read() == 1 && Row("Save slot").visible() && fs::exists(settings / "save-files.txt"));
    const char* image = g_source();
    CHECK(image != nullptr);
    CHECK(Bytes(card) == cardBytes);
    CHECK(Slot(folder, "Memory card") == Sample(1));
    SaveCard::Card given;
    CHECK(SaveCard::Read(Bytes(image), given, why) && given == Sample(1));
    CHECK(Choices("Save slot") == std::vector<std::string>{"Memory card"} && Row("Save slot").read() == 0);
    CHECK(SaveSlots::Backups(folder, "Memory card").size() == 1); // the backup at each start

    // The game saves. While its save job runs, and for a second after the last write, the slot's file is not touched; a marker
    // says the image holds a save not yet in the file. Then the save is in the file and the marker is gone
    const fs::path marker = std::string(image) + ".unsaved";
    g_memory[WritingWord] = 1;
    GameWrites(image, Sample(2));
    Frames(1);
    CHECK(fs::exists(marker));
    Frames(300);
    CHECK(Slot(folder, "Memory card") == Sample(1));
    g_memory[WritingWord] = 0;
    GameWrites(image, Sample(3));
    Frames(40);
    CHECK(Slot(folder, "Memory card") == Sample(1));
    Frames(30);
    CHECK(Slot(folder, "Memory card") == Sample(3) && !fs::exists(marker));
    CHECK(Result() == "Saved: Memory card");
    CHECK(Bytes(card) == cardBytes);

    // A card caught in a state that does not read is not taken, said, and taken once it reads
    std::vector<uint8_t> torn = Bytes(image);
    std::memset(torn.data() + 18 * 528, 0, 512);
    Put(image, torn);
    g_writes++;
    Frames(62);
    CHECK(Slot(folder, "Memory card") == Sample(3) && fs::exists(marker) && Result().rfind("Not saved to the file yet", 0) == 0);
    GameWrites(image, Sample(4));
    Frames(62);
    CHECK(Slot(folder, "Memory card") == Sample(4) && !fs::exists(marker));

    // The run ends (a crash, a quit) right after the game saved, before the save was taken into the file: the next start takes it
    GameWrites(image, Sample(5));
    Frames(2);
    CHECK(fs::exists(marker) && Slot(folder, "Memory card") == Sample(4));
    image = g_source(); // the next start
    CHECK(image != nullptr && !fs::exists(marker));
    CHECK(Slot(folder, "Memory card") == Sample(5));
    CHECK(SaveCard::Read(Bytes(image), given, why) && given == Sample(5));
    CHECK(Bytes(card) == cardBytes && SaveSlots::List(folder).size() == 1); // (and the card is not imported a second time)

    // A new slot: made, chosen for the next start, and that start plays it (an empty, formatted card)
    Run("New save slot");
    CHECK((Choices("Save slot") == std::vector<std::string>{"Memory card", "Save"}) && Row("Save slot").read() == 1);
    image = g_source();
    CHECK(SaveCard::Read(Bytes(image), given, why) && given.formatted && given.folders.empty());
    GameWrites(image, Sample(6));
    Frames(62);
    CHECK(Slot(folder, "Save") == Sample(6) && Slot(folder, "Memory card") == Sample(5));
    // A copy of the slot being played, and the slot as a PS2 card image
    Run("Copy save to a new slot");
    CHECK(Slot(folder, "Save copy") == Sample(6) && Choices("Save slot").size() == 3);
    Run("Write save as a PS2 card");
    CHECK(SaveCard::Read(Bytes(folder / "PS2 cards" / "Save.ps2"), given, why) && given == Sample(6));
    // Many slots: the row lists them all
    for (int n = 0; n < 30; n++)
    {
        Run("New save slot");
    }
    CHECK(Choices("Save slot").size() == 33);
    // Choosing a slot is for the next start: this run goes on saving into the slot it is playing
    Row("Save slot").write(0);
    CHECK(Row("Save slot").read() == 0 && Choices("Save slot")[0] == "Memory card");
    GameWrites(image, Sample(7));
    Frames(62);
    CHECK(Slot(folder, "Save") == Sample(7) && Slot(folder, "Memory card") == Sample(5));

    // Back up, then put the backup back: asked now, done at the next start (the game would write its loaded save over it)
    image = g_source(); // playing Memory card (Sample 5; backed up at this start)
    GameWrites(image, Sample(8));
    Frames(62);
    CHECK(Slot(folder, "Memory card") == Sample(8));
    Run("Put back the newest backup");
    CHECK(Slot(folder, "Memory card") == Sample(8) && fs::exists(folder / "restore.txt"));
    image = g_source();
    CHECK(Slot(folder, "Memory card") == Sample(5) && !fs::exists(folder / "restore.txt"));
    CHECK(SaveCard::Read(Bytes(image), given, why) && given == Sample(5));
    Run("Back up the saves now");
    CHECK(Result().find("Memory card") != std::string::npos);

    // A slot whose file is damaged is left exactly as it is, said, and the run plays a new slot
    const std::vector<uint8_t> damaged(1000, 7);
    Put(SaveSlots::Path(folder, "Memory card"), damaged);
    image = g_source();
    CHECK(image != nullptr && Bytes(SaveSlots::Path(folder, "Memory card")) == damaged);
    CHECK(Result().rfind("Memory card is damaged; playing ", 0) == 0);
    GameWrites(image, Sample(9));
    Frames(62);
    CHECK(Bytes(SaveSlots::Path(folder, "Memory card")) == damaged);
    Run("Put back the newest backup"); // ... and the backup repairs it at the next start
    image = g_source();
    CHECK(Slot(folder, "Memory card").formatted);

    // A PCSX2 card from the import folder becomes a slot of its own
    fs::create_directories(settings / "import");
    Put(settings / "import" / "Mcd001.ps2", cardBytes);
    Run("Bring in a PCSX2 card");
    CHECK(Slot(folder, "PCSX2 card") == Sample(1));

    // The save folder: Documents. The saves are copied there (the old folder keeps its own), and this run's next save goes there
    CHECK(Row("Save folder").read() == 0);
    Row("Save folder").write(3); // Dropbox: this computer has none
    CHECK(Row("Save folder").read() == 0 && Result().find("no Dropbox") != std::string::npos);
    const size_t slots = SaveSlots::List(folder).size();
    Row("Save folder").write(1);
    const fs::path moved = top / "home" / "Documents" / "OpenOutbreak Saves" / "File 1" / "Profile 1";
    CHECK(Row("Save folder").read() == 1 && SaveSlots::List(moved).size() == slots && SaveSlots::List(folder).size() == slots);
    CHECK(Choices("Save slot").size() == slots);
    const std::string playing = Choices("Save slot")[static_cast<size_t>(Row("Save slot").read())];
    GameWrites(image, Sample(10));
    Frames(62);
    CHECK(Slot(moved, playing) == Sample(10));
    image = g_source(); // the next start plays from the new folder
    CHECK(SaveCard::Read(Bytes(image), given, why) && given == Sample(10));

    // Another profile has its own folder and its own card to import
    g_cards = (settings / "memcards-2").string();
    image = g_source();
    CHECK(image != nullptr && SaveSlots::List(moved.parent_path() / "Profile 2") == std::vector<std::string>{"Save 1"});
    // A run given its own memory card folder (a test run) keeps that card
    g_cards = (top / "elsewhere" / "card").string();
    CHECK(g_source() == nullptr);
    Frames(100);

    // Back to the memory card: the game gets the real card image again, which was never changed
    g_cards = (settings / "memcards").string();
    Row("Keep saves as").write(0);
    CHECK(g_source() == nullptr && Bytes(card) == cardBytes);

    fs::remove_all(top);
    std::printf(g_failures == 0 ? "saves_tab_test: ok\n" : "saves_tab_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
