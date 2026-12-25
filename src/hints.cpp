// First-time hints (hints.h)
#include "hints.h"

#include "cheats.h"
#include "hud.h"
#include "mod_settings.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace Hints
{
namespace
{
enum Hint
{
    Start,
    Gauge,
    Bitten,
    LowHealth,
    HintCount
};
struct Text
{
    const char* key;
    const char* line1;
    const char* line2;
};
// What the game never explains. Each line fits 56 letters at the size used
const Text Texts[HintCount] = {
    {"start", "The status screen shows your items, your health and the map.", "Open it any time: the game does not pause behind it."},
    {"gauge", "Your virus gauge rises over time. At 100 percent you turn", "into a zombie. Anti-virus items slow it down."},
    {"bitten", "A zombie's bite makes the virus gauge rise much faster.", "Keep your distance, or use an anti-virus item."},
    {"low", "Your health is low. Use a herb, or ask a partner for one:", "partners carry healing items and can trade with you."},
};

int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
bool g_seen[HintCount];
std::string g_loadedFrom;
int g_showing = -1;
uint32_t g_shownAt = 0;
std::vector<int> g_queue;

std::string Path() { return std::string(ps2_memcard_dir()) + "/hints.txt"; }

void Load()
{
    const std::string path = Path();
    if (path == g_loadedFrom)
    {
        return;
    }
    g_loadedFrom = path;
    std::fill(g_seen, g_seen + HintCount, false);
    std::ifstream in(path);
    std::string word;
    while (in >> word)
    {
        for (int i = 0; i < HintCount; i++)
        {
            if (word == Texts[i].key)
            {
                g_seen[i] = true;
            }
        }
    }
}

void Remember(int hint)
{
    g_seen[hint] = true;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(Path()).parent_path(), ec);
    std::ofstream out(Path(), std::ios::app);
    out << Texts[hint].key << "\n";
}

// A hint is wanted: queued once, never again once shown
void Want(int hint)
{
    if (!g_seen[hint] && g_showing != hint && std::find(g_queue.begin(), g_queue.end(), hint) == g_queue.end())
    {
        g_queue.push_back(hint);
    }
}

void Draw(Ps2Cpu* c)
{
    if (g_row < 0 || ModSettings::Choice(g_row) == 0)
    {
        return;
    }
    Load();
    static bool inScenario = false;
    static float lastHealth = 1.0f;
    static uint32_t lastGauge = 0;
    float health;
    const bool now = Cheats::PlayerHealth(health);
    uint32_t gauge = 0;
    if (now)
    {
        Cheats::PlayerGauge(gauge);
        if (!inScenario)
        {
            Want(Start);
        }
        if (gauge > 0)
        {
            Want(Gauge);
        }
        if (gauge > lastGauge + 4 && lastGauge > 0)
        {
            Want(Bitten); // a jump in the gauge, not its slow rise
        }
        if (health < 0.35f && lastHealth >= 0.35f)
        {
            Want(LowHealth);
        }
        lastHealth = health;
        lastGauge = gauge;
    }
    inScenario = now;
    const uint32_t frames = Hud::GameFrames();
    if (g_showing >= 0 && (!now || frames - g_shownAt > 30 * 7))
    {
        g_showing = -1; // seven seconds of the game's own time
    }
    if (g_showing < 0 && now && !g_queue.empty())
    {
        g_showing = g_queue.front();
        g_queue.erase(g_queue.begin());
        g_shownAt = frames;
        Remember(g_showing);
    }
    if (g_showing >= 0)
    {
        const Text& t = Texts[g_showing];
        Hud::Box(c, 40, 34, 600, 84, Hud::Rgb(8, 14, 32, 0x58));
        Hud::Text(c, 50, 40, Hud::Rgb(255, 230, 140), "HINT", 0x12);
        Hud::Text(c, 50, 54, Hud::Rgb(235, 240, 255), t.line1, 0x12);
        Hud::Text(c, 50, 68, Hud::Rgb(235, 240, 255), t.line2, 0x12);
    }
}
}

void AddSettings()
{
    g_row = ModSettings::Add({"Help", "Hints", "First-time hints",
                              "Short tips the game never gave: the status screen, the virus gauge, bites and low health. Each shown once", OffOn, 0});
    Hud::Add(Draw, Hud::Place::Screen);
}
}
