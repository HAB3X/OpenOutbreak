// Hold any button to skip a cutscene (item 39). A scene plays over the game's loop; holding any button, key or mouse button for a
// second sends the game its START, which skips it, and a bar at the bottom of the picture shows how far the hold has come. The
// hold must begin after the scene has: a button already down when it started is let go first.
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "hud.h"
#include "mod_settings.h"
#include "saving_time.h"

#include "ps2/iop.h"

#include <chrono>

namespace Comfort
{
namespace
{
using Clock = std::chrono::steady_clock;

int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};

constexpr double HoldSeconds = 1.0, HintSeconds = 4.0;
constexpr uint32_t PadStart = 1u << 3;

bool g_inScene = false;
bool g_released = false;        // a button was let go since the scene began
Clock::time_point g_sceneStart; // when the scene began
Clock::time_point g_holdStart;  // when the hold began
bool g_holding = false;
float g_progress = 0.0f;        // 0 to 1 along the hold

void Draw(Ps2Cpu* c)
{
    if (!g_inScene || g_row < 0 || ModSettings::Choice(g_row) == 0 || !SinglePlay())
    {
        return;
    }
    const double sinceStart = std::chrono::duration<double>(Clock::now() - g_sceneStart).count();
    if (!g_holding && sinceStart > HintSeconds)
    {
        return; // the hint has been shown; it comes back while a button is held
    }
    const std::string text = "Hold any button to skip";
    const int width = static_cast<int>(text.size()) * 10 + 16, left = (640 - width) / 2, top = 392;
    Hud::Box(c, left, top, left + width, top + 36, Hud::Rgb(8, 14, 32, 0x50));
    Hud::Text(c, left + 8, top + 4, Hud::Rgb(235, 235, 235), text);
    // the bar under the words fills as the hold comes to a second
    Hud::Box(c, left + 8, top + 26, left + width - 8, top + 30, Hud::Rgb(40, 50, 70, 0x60));
    if (g_progress > 0.0f)
    {
        Hud::Box(c, left + 8, top + 26, left + 8 + static_cast<int>((width - 16) * g_progress), top + 30, Hud::Rgb(110, 235, 130));
    }
}

// A line in the log when a scene begins and ends, whether the option is on or not, so a run shows how long each one took
void LogScene(bool inScene, const Clock::time_point& now)
{
    static bool logged = false;
    static Clock::time_point began;
    if (inScene && !logged)
    {
        began = now;
        Ps2::Log("scene: begins");
    }
    else if (!inScene && logged)
    {
        Ps2::Log("scene: ends after %.1f s", std::chrono::duration<double>(now - began).count());
    }
    logged = inScene;
}
}

void SkipAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Saving time", "Hold any button to skip",
                              "Hold any button 1 s to skip scenes",
                              OffOn, 0});
    Hud::Add(Draw, Hud::Place::Screen);
}

void SkipTick()
{
    LogScene(BiohazardControls::InCutscene(), Clock::now());
    const bool on = g_row >= 0 && ModSettings::Choice(g_row) != 0;
    // Offline only: online, a player who skipped a scene the others watch would be out of step with them (src/saving_time.h)
    const bool scene = SavingTime::SkipAllowed(on, SinglePlay(), BiohazardControls::InCutscene());
    if (!scene)
    {
        g_inScene = false;
        g_holding = false;
        g_progress = 0.0f;
        return;
    }
    const Clock::time_point now = Clock::now();
    if (!g_inScene)
    {
        g_inScene = true;
        g_released = false;
        g_sceneStart = now;
    }
    if (ps2_any_input_held() == 0)
    {
        g_released = true;
        g_holding = false;
        g_progress = 0.0f;
        return;
    }
    if (!g_released)
    {
        return; // held since before the scene: not this scene's hold
    }
    if (!g_holding)
    {
        g_holding = true;
        g_holdStart = now;
    }
    g_progress = static_cast<float>(std::chrono::duration<double>(now - g_holdStart).count() / HoldSeconds);
    if (g_progress >= 1.0f)
    {
        Ps2::Log("scene: held %.1f s, START sent to it", HoldSeconds);
        ps2_press_buttons(PadStart, 0.05);
        g_holding = false;
        g_progress = 0.0f;
        g_released = false; // one skip a hold
    }
}
}
