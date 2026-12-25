// The run timer (run_timer.h)
#include "run_timer.h"

#include "cheats.h"
#include "hud.h"
#include "mod_settings.h"

#include <cstdio>

namespace RunTimer
{
namespace
{
int g_row = -1;
const char* const Places[] = {"Off", "Top left", "Bottom left", nullptr};

void Draw(Ps2Cpu* c)
{
    const int place = g_row >= 0 ? ModSettings::Choice(g_row) : 0;
    static bool running = false;
    static uint32_t start = 0;
    float health;
    const bool inScenario = Cheats::PlayerHealth(health);
    if (inScenario && !running)
    {
        start = Hud::GameFrames(); // a scenario's player has appeared: the run starts
    }
    running = inScenario;
    if (place == 0 || !inScenario)
    {
        return;
    }
    const uint32_t frames = Hud::GameFrames() - start;
    const uint32_t seconds = frames / 30;
    char text[24];
    if (seconds >= 3600)
    {
        std::snprintf(text, sizeof(text), "%u:%02u:%02u.%02u", seconds / 3600, seconds / 60 % 60, seconds % 60, frames % 30 * 100 / 30);
    }
    else
    {
        std::snprintf(text, sizeof(text), "%02u:%02u.%02u", seconds / 60, seconds % 60, frames % 30 * 100 / 30);
    }
    const int width = static_cast<int>(std::char_traits<char>::length(text)) * 10 + 16;
    const int y = place == 1 ? 6 : 414;
    Hud::Box(c, 6, y, 6 + width, y + 24, Hud::Rgb(8, 14, 32, 0x50));
    Hud::Text(c, 14, y + 4, Hud::Rgb(255, 230, 140), text);
}
}

void AddSettings()
{
    g_row = ModSettings::Add({"Gameplay", "Tools", "Run timer",
                              "The scenario's own time in a corner (it stops while the game is paused). Off keeps the picture as it was", Places, 0});
    Hud::Add(Draw, Hud::Place::Screen);
}
}
