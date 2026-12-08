// The status screen and the map stop the game (item 34). Offline, the original lets the scenario run behind them: the enemies move
// and the clock counts. The game has a switch that stops the tasks that make play (src/comfort.h's Layout::paused), which its own
// SELECT pause uses; this holds it while the status screen or the map is up, and gives it back when they close.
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
bool g_held = false; // the switch is on because of this option (the game's own use of it is left alone)

constexpr int StatusScreen = 1, MapScreen = 2;
}

void PauseAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Saving time", "Status and map pause game",
                              "Off: the scenario goes on behind the status screen and the map, as it did on the PS2. On: it stops until you close them. "
                              "Offline only",
                              OffOn, 0});
}

void PauseFrame()
{
    const int screen = BiohazardControls::StatusScreen();
    const bool want = g_row >= 0 && ModSettings::Choice(g_row) != 0 && SinglePlay() && (screen == StatusScreen || screen == MapScreen);
    const uint32_t word = Game().paused;
    if (want)
    {
        if (rd16(word) == 0)
        {
            wr16(word, 1);
            g_held = true;
        }
    }
    else if (g_held)
    {
        wr16(word, 0);
        g_held = false;
    }
}
}
