// What the mouse and keyboard can do beyond the PS2's buttons, each a row in the game's own Controls tab that starts Off (the game as
// it was) and is held Off in a Classic (PS2) scenario (src/original.h):
//
// - Aim at the mouse pointer: with the fixed cameras, she faces the place on the floor the pointer is over while the weapon is ready,
//   with a crosshair at the pointer, a laser line from her to that place, or both.
// - Invert mouse aim: the mouse's up and down swapped for the game's own mouse aiming.
// - Raw mouse input: the mouse's own motion, without the system's pointer acceleration (On is how it has always been here).
// - Drag items with the mouse: on the status screen, an item dropped on another combines them, on a partner offers it, and a
//   partner's item dropped on your own asks for it (src/item_drop.h).
// - Wheel changes weapon: the mouse wheel in play equips the next or the previous weapon in her pockets.
// - Quick item keys: four keys (5, 6, 7, 8 unless rebound) equip the weapon, or use the recovery item, in pockets 1 to 4.
// - Hold or toggle, for each control that is held (run, ready, ready forward, call a partner).
// - Four keys that call a partner in one press (the PS2's L2 with the right stick).
#pragma once

#include "modern_camera_game.h"

#include "ps2/recomp.h"
#include "ps2/runtime.h"

#include <vector>

namespace PcInput
{
// The rows of the Controls tab; once, before the game starts
void AddSettings();
// The keys these add to the Controls tab's list, for the controls' mode named Play
void AddControls(std::vector<Ps2GameControl>& controls, int playMode);
// Once a game frame, at its end (src/mods.cpp): the keys and the wheel acted on, the rows passed on to the runtime
void Frame(Ps2Cpu* c);

// Whether items on the status screen can be dragged (src/menus_play.cpp asks)
bool DragItems();
// Whether the wheel in play is the weapons' (the Modern camera then leaves it alone: it zooms with it otherwise)
bool WheelChangesWeapon();
// Whether the pointer is what she aims at now: the mouse is then left free in play and not captured to push the aiming stick
bool AimsAtPointer();
// Before the game's walking step for the player (src/modern_camera.cpp's override, with the fixed cameras): she is turned toward the
// place the pointer is over while she aims
void TurnToPointer(const ModernCamera::Game& game);
}
