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
}

void RecordingAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Seeing things", "Recording key hides extras",
                              "F10 (set in Controls) hides the counters, boxes and lists this adds; press again to bring them back",
                              OffOn, 0});
}

void RecordingControls(std::vector<Ps2GameControl>& controls, int playMode)
{
    controls.push_back({ControlName, "Hide the extras (Comfort)", "port", "F10", playMode});
}

void RecordingFrame()
{
    const int presses = ps2_take_control_presses(ControlName);
    const bool on = g_row >= 0 && ModSettings::Choice(g_row) != 0;
    if (!on)
    {
        if (Hud::Hidden())
        {
            Hud::SetHidden(false); // switched off while hidden: they come back
        }
        return;
    }
    if (presses % 2 == 1)
    {
        Hud::SetHidden(!Hud::Hidden());
    }
}
}
