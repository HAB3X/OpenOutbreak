// Instant menus (the owner's item 11). The menus' fades in and out are the game's two covers, the full-screen fade and the area fade:
// a menu starts one with a number of frames and waits until it has arrived (the decompilation's engine/drawing/fade.c:
// FullFade_Start, AreaFade_Start). Both are stepped once a game frame by one function, Fade_StepFullAndArea. With this on, while a menu is
// up that function is run many times in the frame, so a fade arrives in the frame it starts in and the menu's wait is over at once.
// The room changes' own cover (the level fade) and every fade outside the menus are left as they are.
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
// The steps run in one frame: the menus' longest fades are well under this many frames (an arrived fade is not moved by a step)
constexpr int StepsAFrame = 120;
}

void FadesAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Saving time", "Instant menu fades", "Menus open and close at once, with no fade", OffOn, 0});
}

void FadeStep(Ps2Cpu* c, Ps2Function original)
{
    const bool instant = g_row >= 0 && ModSettings::Choice(g_row) != 0 && BiohazardControls::InMenu();
    for (int step = 0; step < (instant ? StepsAFrame : 1); step++)
    {
        original(c);
    }
}
}
