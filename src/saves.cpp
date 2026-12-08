// The saves tab (saves.h)
#include "saves.h"

#include "mod_settings.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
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
    std::tm local{};
    localtime_r(&now, &local);
    char text[32];
    std::strftime(text, sizeof(text), "%Y-%m-%d %H-%M-%S", &local);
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

void BackUpAction() { BackUpNow("Backed up"); }

// The newest backup put back over the card, the card as it is kept first (so a restore can be undone by restoring again)
void RestoreAction()
{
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

void AddSettings()
{
    g_profile = ModSettings::Add({"Saves", "Profile", "Save profile",
                                  "A separate set of memory cards for each profile. Takes effect the next time the game starts", ProfileLabels, 0, ProfileRead,
                                  ProfileWrite});
    ModSettings::Add({"Saves", "Backups", "Last result", "What the last backup, restore or import did", ReportLabels, 0, [] { return 0; },
                      [](int) {}});
}

// Putting a card back or bringing one in is for the main menu: in a scenario the game is using the card (greyed there)
int InMainMenu() { return ps2_settings_in_play() == 0 ? 1 : 0; }

void AddActions(std::vector<Ps2GameAction>& actions)
{
    actions.push_back({"Saves", nullptr, "Back up the saves now", nullptr, BackUpAction});
    actions.push_back({"Saves", "Main menu only", "Put back the newest backup", InMainMenu, RestoreAction});
    actions.push_back({"Saves", "Main menu only", "Bring in a PCSX2 card", InMainMenu, ImportAction});
}
}
