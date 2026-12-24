// File 3's own screens (docs/file3-architecture.md): each draws and reads its input once a frame
#pragma once

#include "ps2/recomp.h"

namespace File3
{
// The scenario select over the game's own: up while the game's scenario select is, and the choice handed back to the game
void SelectFrame(Ps2Cpu* c);
// The title's banner over the game's logo, and the setting that chooses its colours (the Game rules tab)
void TitleFrame(Ps2Cpu* c);
// Whether the title's banner is up (the game's own sprites under it are left out)
bool TitleCovering();
void AddTitleSettings();

// Each frame: the characters put in the room the browser asked for, once the game is in play (src/file3_hooks.cpp)
void RoomFrame(Ps2Cpu* c);

// Whether it covers the game's select now (the game's own sprites and text are left out)
bool SelectCovering();
// The scenario chosen on it, -1 before one is
int Chosen();
}
