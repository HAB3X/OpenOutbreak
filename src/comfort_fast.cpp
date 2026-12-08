// A fast-forward key (item 53): while it is held in play the game runs at 2, 3 or 4 times its speed (its vertical blanks and its
// clock together, the runtime's ps2_set_speed). The sound does not follow the speed up. Offline only.
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "mod_settings.h"

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const Choices[] = {"Off", "2 times", "3 times", "4 times", nullptr};
constexpr double Speeds[] = {1.0, 2.0, 3.0, 4.0};
constexpr const char* ControlName = "fast_forward";
bool g_fast = false;
}

void FastAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Saving time", "Fast-forward key",
                              "Hold F9 (set in Controls) to run the game faster: the speed you choose here. Offline only", Choices, 0});
}

void FastControls(std::vector<Ps2GameControl>& controls, int playMode)
{
    controls.push_back({ControlName, "Fast-forward, hold (Comfort)", "port", "F9", playMode});
}

void FastFrame()
{
    const int choice = g_row >= 0 ? ModSettings::Choice(g_row) : 0;
    const bool want = choice != 0 && ps2_control_held(ControlName) != 0 && SinglePlay() && BiohazardControls::InPlay();
    if (want != g_fast)
    {
        ps2_set_speed(want ? Speeds[choice] : 1.0);
        g_fast = want;
    }
}
}
