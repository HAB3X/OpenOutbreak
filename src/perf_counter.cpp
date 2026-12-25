// The performance counter (perf_counter.h)
#include "perf_counter.h"

#include "hud.h"
#include "mod_settings.h"

#include <chrono>
#include <cstdio>
#include <string>

namespace PerfCounter
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};

void Draw(Ps2Cpu* c)
{
    if (g_row < 0 || ModSettings::Choice(g_row) == 0)
    {
        return;
    }
    using Clock = std::chrono::steady_clock;
    static Clock::time_point since = Clock::now();
    static int pictures = 0;
    static uint32_t gameFrames = Hud::GameFrames();
    static int fps = 0, updates = 0;
    static double milliseconds = 0.0;
    pictures++;
    const double elapsed = std::chrono::duration<double>(Clock::now() - since).count();
    if (elapsed >= 0.5)
    {
        fps = static_cast<int>(pictures / elapsed + 0.5);
        updates = static_cast<int>(static_cast<double>(Hud::GameFrames() - gameFrames) / elapsed + 0.5);
        milliseconds = pictures > 0 ? elapsed * 1000.0 / pictures : 0.0;
        pictures = 0;
        gameFrames = Hud::GameFrames();
        since = Clock::now();
    }
    char line[64];
    std::snprintf(line, sizeof(line), "%d FPS  %d UPS  %.1f ms", fps, updates, milliseconds);
    const std::string text = line;
    const int width = static_cast<int>(text.size()) * 10 + 16;
    Hud::Box(c, 636 - width, 6, 636, 30, Hud::Rgb(8, 14, 32, 0x50));
    Hud::Text(c, 636 - width + 8, 10, Hud::Rgb(110, 235, 130), text);
}
}

void AddSettings()
{
    g_row = ModSettings::Add({"Display", "Performance", "Performance counter",
                              "Shows the pictures a second, the game's own updates a second (30 as it was) and the time a picture takes", OffOn, 0});
    Hud::Add(Draw, Hud::Place::Screen);
}
}
