// The community mods ported to this game: the Modern camera (src/modern_camera.h) on the PC menus' Camera tab and the cheats
// (src/cheats.h) on its Cheats tab. Installed into
// the game's description before it runs: their rows after the game's own settings, the mouse's look while the camera drives,
// and the camera's own control (swap shoulder) among play's controls.
#pragma once

#include "cheats.h"
#include "controls.h"
#include "modern_camera_game.h"

#include "ps2/runtime.h"

namespace Mods
{
// The Classic mode setting (the PC menus' Gameplay tab; called Original game before 2026-12): the game played as it was on the PS2, every change of this port's to
// how it plays left out (the RE4 pack's enemies, objects and weapons, the partners' AI, the cheats, the cameras, 60 fps): each
// override of ours calls the game's own function instead. What a Mac needs to play it at all stays (the controls, the menus'
// pointer, the online fixes), and so do the display's own settings (resolution, widescreen). Read as it is chosen: the
// setting asks for a restart, as switching in the middle of a scene could leave one of ours half done
bool Original();
}

// An override of the recompiled function `original` that calls `call(c, original)` (each game's config names `name`), or
// the game's own function alone when Original is on
#define MOD_OVERRIDE(name, call, original)                                                                                     \
    extern "C" void original(Ps2Cpu* c);                                                                                      \
    extern "C" void name(Ps2Cpu* c)                                                                                            \
    {                                                                                                                          \
        if (Mods::Original())                                                                                                  \
            original(c);                                                                                                       \
        else                                                                                                                   \
            call(c, original);                                                                                                 \
    }

namespace Mods
{
// After the game's own settings, controls and mouse are in `game` (BiohazardControls::Apply, the partners' AI)
void Install(Ps2GameInfo& game, const ModernCamera::Layout& camera, const BiohazardControls::Layout& play,
             const Cheats::Layout& cheats);
// The game frame's end (the override of the executable's frame function: `original` as recompiled), then the mods' frame
void FrameEnd(Ps2Cpu* c, Ps2Function original);
}
