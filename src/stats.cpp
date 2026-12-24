// The statistics (stats.h)
#include "stats.h"

#include "cheats.h"
#include "hud.h"
#include "mod_settings.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace Stats
{
namespace
{
struct Totals
{
    uint64_t frames = 0, scenarios = 0, bites = 0, hits = 0; // frames: the game's logic frames, 30 a second
};
Totals g_totals;
bool g_loaded = false, g_dirty = false;
std::string g_loadedFrom;

char g_time[32] = "0h 00m", g_scenarios[32] = "0", g_bites[32] = "0", g_hits[32] = "0";
const char* const TimeLabels[] = {g_time, nullptr};
const char* const ScenarioLabels[] = {g_scenarios, nullptr};
const char* const BiteLabels[] = {g_bites, nullptr};
const char* const HitLabels[] = {g_hits, nullptr};

std::string Path() { return std::string(ps2_memcard_dir()) + "/stats.txt"; }

void Load()
{
    const std::string path = Path();
    if (g_loaded && path == g_loadedFrom)
    {
        return;
    }
    g_loaded = true;
    g_loadedFrom = path;
    g_totals = Totals();
    std::ifstream in(path);
    std::string key;
    unsigned long long value;
    while (in >> key >> value)
    {
        if (key == "frames") g_totals.frames = value;
        else if (key == "scenarios") g_totals.scenarios = value;
        else if (key == "bites") g_totals.bites = value;
        else if (key == "hits") g_totals.hits = value;
    }
}

void Save()
{
    if (!g_dirty)
    {
        return;
    }
    g_dirty = false;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(Path()).parent_path(), ec);
    std::ofstream out(Path());
    out << "frames " << g_totals.frames << "\nscenarios " << g_totals.scenarios << "\nbites " << g_totals.bites << "\nhits " << g_totals.hits << "\n";
}

// The rows' texts, made as each is read
int ReadTime()
{
    Load();
    const uint64_t seconds = g_totals.frames / 30;
    std::snprintf(g_time, sizeof(g_time), "%lluh %02llum", static_cast<unsigned long long>(seconds / 3600), static_cast<unsigned long long>(seconds / 60 % 60));
    return 0;
}
int ReadScenarios() { Load(); std::snprintf(g_scenarios, sizeof(g_scenarios), "%llu", static_cast<unsigned long long>(g_totals.scenarios)); return 0; }
int ReadBites() { Load(); std::snprintf(g_bites, sizeof(g_bites), "%llu", static_cast<unsigned long long>(g_totals.bites)); return 0; }
int ReadHits() { Load(); std::snprintf(g_hits, sizeof(g_hits), "%llu", static_cast<unsigned long long>(g_totals.hits)); return 0; }
void Ignore(int) {}
}

void AddSettings()
{
    ModSettings::AddKept({"Help", "Statistics", "Time played", "Time spent in scenarios, in this save profile", TimeLabels, 0, ReadTime, Ignore});
    ModSettings::AddKept({"Help", nullptr, "Scenarios started", "How many scenarios you have started", ScenarioLabels, 0, ReadScenarios, Ignore});
    ModSettings::AddKept({"Help", nullptr, "Bites taken", "How many times you were bitten", BiteLabels, 0, ReadBites, Ignore});
    ModSettings::AddKept({"Help", nullptr, "Hits taken", "How many hits you took", HitLabels, 0, ReadHits, Ignore});
}

void Frame()
{
    static bool inScenario = false;
    static uint32_t last = 0;
    static uint32_t sinceSave = 0;
    Load();
    static uint32_t refresh = 0;
    if (refresh++ % 30 == 0)
    {
        ReadTime();
        ReadScenarios();
        ReadBites();
        ReadHits();
    }
    float health;
    const bool now = Cheats::PlayerHealth(health);
    const uint32_t frames = Hud::GameFrames();
    if (now && !inScenario)
    {
        g_totals.scenarios++;
        g_dirty = true;
    }
    else if (now && frames > last && frames - last < 10)
    {
        g_totals.frames += frames - last;
        sinceSave += frames - last;
        g_dirty = true;
    }
    if (!now && inScenario)
    {
        Save(); // the scenario is over: written
    }
    if (sinceSave >= 1800)
    {
        sinceSave = 0;
        Save();
    }
    inScenario = now;
    last = frames;
}

void Bite()
{
    Load();
    g_totals.bites++;
    g_dirty = true;
}

void Hit()
{
    Load();
    g_totals.hits++;
    g_dirty = true;
}
}
