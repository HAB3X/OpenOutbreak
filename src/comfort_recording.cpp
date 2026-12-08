// A key that hides everything this program adds to the picture (item 89), for clean video: the counters, boxes and lists drawn with
// src/hud.h. The game's own HUD is part of its picture and stays. Pressed again, they come back.
#include "comfort.h"
#include "comfort_features.h"

#include "hud.h"
#include "mod_settings.h"

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
constexpr const char* ControlName = "recording_mode";
bool g_hidden = false; // the extras are hidden because of this key
}

void RecordingAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Controls", "Recording key hides extras",
                              "O hides or shows these extras",
                              OffOn, 0, nullptr, nullptr, AdvancedShown});
}

void RecordingControls(std::vector<Ps2GameControl>& controls, int playMode)
{
    controls.push_back({ControlName, "Hide the extras (Comfort)", "port", "O", playMode});
}

void RecordingFrame()
{
    const int presses = ps2_take_control_presses(ControlName);
    const bool on = g_row >= 0 && ModSettings::Choice(g_row) != 0;
    if (!on)
    {
        if (g_hidden)
        {
            g_hidden = false;
            Hud::SetHidden(false); // switched off while hidden: they come back
        }
        return;
    }
    if (presses % 2 == 1)
    {
        g_hidden = !g_hidden;
        Hud::SetHidden(g_hidden);
    }
}
}
