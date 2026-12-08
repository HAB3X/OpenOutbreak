// A one-key quick turn (item 43). The game already turns her about when run is pressed while the stick is pulled back (its
// Char_CheckQuickTurn); this key does both at once: it pulls the stick back and presses run for a moment.
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "mod_settings.h"

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
constexpr const char* ControlName = "quick_turn";
constexpr uint32_t PadCross = 1u << 14;
constexpr double HoldSeconds = 0.12;
}

void QuickTurnAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Controls", "Quick turn key",
                              "One key turns you about (default X, set in Controls). The game's own run + back still works", OffOn, 0});
}

void QuickTurnControls(std::vector<Ps2GameControl>& controls, int playMode)
{
    controls.push_back({ControlName, "Quick turn (Comfort)", "port", "X", playMode});
}

void QuickTurnFrame()
{
    const int presses = ps2_take_control_presses(ControlName);
    if (presses == 0 || g_row < 0 || ModSettings::Choice(g_row) == 0 || !BiohazardControls::InPlay())
    {
        return;
    }
    ps2_push_stick(0, 0.0f, 1.0f, HoldSeconds);
    ps2_press_buttons(PadCross, HoldSeconds);
}
}
