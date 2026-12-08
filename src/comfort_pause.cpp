// The status screen and the map stop the game (item 34). Offline, the original lets the scenario run behind them: the enemies move and
// the clock counts. The game's own frame of play (the decompilation's service_scenario_gameplay_workers..., called by GameState_Playing
// each frame) and its play-time count are left out while the status screen or the map is up, so nothing moves, no time passes and
// the screen's own task, which runs separately, goes on as usual. The SELECT pause is the game's own and already stops play.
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
constexpr int StatusScreen = 1, MapScreen = 2;

bool Stopped()
{
    if (g_row < 0 || ModSettings::Choice(g_row) == 0 || !SinglePlay())
    {
        return false;
    }
    const int screen = BiohazardControls::StatusScreen();
    return screen == StatusScreen || screen == MapScreen;
}
}

void PauseAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Saving time", "Status and map pause game",
                              "Off: the scenario goes on behind the status screen and the map, as on the PS2. On: it stops. Offline only",
                              OffOn, 0});
}

void PauseWorkers(Ps2Cpu* c, Ps2Function original)
{
    if (!Stopped())
    {
        original(c);
    }
}

void PauseTime(Ps2Cpu* c, Ps2Function original)
{
    if (!Stopped())
    {
        original(c);
    }
}
}
