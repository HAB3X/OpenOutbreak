// The status screen and the map stop the game (item 34). Offline, the original lets the scenario run behind them: the enemies move and
// the clock counts. The characters' update (Players_Update), the enemies' update, the room's script (Script_Update) and the play-time count, which
// GameState_Playing's frame of play calls, are left out while the status screen or the map is up, so nothing moves, no time passes and
// the screen's own task, which runs separately, goes on as usual. The SELECT pause is the game's own and already stops play.
// (The whole frame of play cannot be left out: the status screen is closed by code in it.)
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "mod_settings.h"
#include "photo.h"

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
constexpr int StatusScreen = 1, MapScreen = 2;

bool Stopped()
{
    // Photo mode stops the game the same way, whatever the row says (src/photo.h: it only starts in single play)
    if (Photo::Active())
    {
        return true;
    }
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
                              "The game stops on the status screen",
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
