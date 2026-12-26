// The problem report (report.h)
#include "report.h"

#include "mod_settings.h"

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace Report
{
namespace
{
namespace fs = std::filesystem;

char g_report[96] = "Nothing made yet";
const char* const ReportLabels[] = {g_report, nullptr};

void MakeReport()
{
    const fs::path root = ps2_settings_dir();
    const std::time_t now = std::time(nullptr);
    const std::tm* local = std::localtime(&now);
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H-%M-%S", local);
    const fs::path folder = root / "reports" / stamp;
    std::error_code ec;
    fs::create_directories(folder, ec);
    int copied = 0;
    for (const char* name : {"options.txt", "bindings.txt", "profile.txt", "graphics.txt", "online.txt", "logs/latest.log", "logs/previous.log"})
    {
        const fs::path from = root / name;
        if (fs::exists(from, ec) && fs::copy_file(from, folder / fs::path(name).filename(), fs::copy_options::overwrite_existing, ec))
        {
            copied++;
        }
    }
    std::ofstream note(folder / "about.txt");
    note << "OpenOutbreak problem report, made " << stamp << "\n"
         << "Settings folder: " << root.string() << "\n"
         << "Memory cards: " << ps2_memcard_dir() << "\n"
         << "Attach this folder (zipped) to an issue. Nothing was sent anywhere. The log may name your computer's folders.\n";
    if (copied == 0)
    {
        std::snprintf(g_report, sizeof(g_report), "No files to collect yet");
        return;
    }
    std::snprintf(g_report, sizeof(g_report), "Made: reports/%s", stamp);
}
}

void AddSettings()
{
    ModSettings::AddKept({"Help", "Problem report", "Last result", "What the last problem report did", ReportLabels, 0, [] { return 0; }, [](int) {}});
}

void AddActions(std::vector<Ps2GameAction>& actions)
{
    actions.push_back({"Help", nullptr, "Make a problem report", nullptr, MakeReport,
                       "Writes a folder of files to send with a bug report"});
}
}
