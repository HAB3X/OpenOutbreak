// Resident Evil 4's effects in Outbreak (File 1): RE4's effect sets (packs/re4/re4_effects.h, from the RE4 pack's effects folder)
// played by the game's steps and drawn into the game's own pictures, as GS packets appended to the picture's chain the way the game
// appends its own (its packet space and chain list), depth-tested against the scene.
//
// GS memory: the game's texture pool takes every page the frame buffers and Z leave (see re4_effects_game.cpp's Reserve), so
// RE4's textures stream through 16 pages kept from the pool while effects play.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>

namespace Re4Effects
{
// RE4's effect set `set` of the owner `owner` (its effect data's: EFF_EM10 16, EFF_CORE 0) started on a character's or an enemy's
// record (0 none) at its RE4 part `part` (-1 the set's own), at `placeCm` (the room's centimetres; null the set's own place) turned
// `turn` (radians; null the set's own); false when there's no such set or no RE4 pack
bool Spawn(int owner, int set, std::uint32_t record, int part, const float* placeCm, const float* turn);
// Once a game step, after its logic: the effects stepped
void Step(Ps2Cpu* c);
// Everything stopped and the GS pages kept for the effects given back (the original game, Mods::Original)
void Stop(Ps2Cpu* c);
// Inside the draw phase, after the game's own drawing (once a picture: twice a step with 60 fps animation, the halfway picture
// first): the effects drawn
void Draw(Ps2Cpu* c);
}
