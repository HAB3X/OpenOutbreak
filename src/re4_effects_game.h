// Resident Evil 4's effects in Outbreak (File 1): RE4's effect sets (packs/re4/re4_effects.h, from the RE4 pack's effects folder)
// played by the game's steps and drawn into the game's own pictures, as GS packets appended to the picture's chain the way the game
// appends its own (its packet space and chain list), depth-tested against the scene.
//
// GS memory: the game's texture pool takes every page the frame buffers and Z leave (see re4_effects_game.cpp's Reserve), so
// RE4's textures stream through 16 pages kept from the pool while effects play.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>
#include <filesystem>

namespace Re4Effects
{
// RE4's effect set `set` of the owner `owner` (its effect data's: EFF_EM10 16, EFF_CORE 0) started on a character's or an enemy's
// record (0 none) at its RE4 part `part` (-1 the set's own), at `placeCm` (the room's centimetres; null the set's own place) turned
// `turn` (radians; null the set's own); false when there's no such set or no RE4 pack
bool Spawn(int owner, int set, std::uint32_t record, int part, const float* placeCm, const float* turn);
// RE4's effects of an RE4 weapon's hit on an enemy (em10's damage check), nothing in the original game. Its head shot off
// (`headLost`, em10LostHead): the burst on its head and neck; else blood where it was hit (em10BloodSet), on its hit sphere `sphere`
// (Outbreak's, the enemy's +0x13E) on the side facing `fromMm` (where the shot came from, the room's millimetres: re4::Hit's from).
// `near` is a shotgun's within 6 m (the Ganado's own test). The enemy's record is 0x3FFCA0 + 0xD90 n.
void EnemyHit(std::uint32_t record, int sphere, int weapon, const float fromMm[3], bool near, bool headLost);
// An RE4 head shot that kills an enemy whose head stays on (em10LostHead where em10LostHeadCk says no): RE4's burst for that
void HeadKept(std::uint32_t record);
// The enemy blown apart (em10_R1_Die_Bomb as its timer runs out): its gibs, or seen from afar its burst; the caller hides the body
void BlownApart(std::uint32_t record);
// An RE4 model of the pack's em10/weapons.efm (a Ganado's weapon out of its hand: src/re4_thrown.h) shown for this step at
// `worldMm` (rows its axes, column 3 its place, in the room's millimetres), its vertices' alpha `fade` (0 to 1); `key` tells one
// from another for the halfway picture. Called each step it should be seen, before Step
void ShowModel(std::uint32_t key, int model, const float worldMm[3][4], float fade);
// The same for a posed model (an enemy the runtime draws itself: src/re4_enemies.h): `bonesMm` each of its `count` bones' matrix in
// the room (its bind pose's frame moved to its pose: 12 floats a bone, its rows), the model's bone count
void ShowPosed(std::uint32_t key, int model, const float* bonesMm, int count, float fade);
// The RE4 models of a model file (an .efm the RE4 pack's tools wrote: a brain's drawn objects) added to those ShowModel and
// ShowPosed draw; false when it can't be read (logged) or there's no RE4 pack
bool LoadModels(const std::filesystem::path& file);
// Once a game step, after its logic: the effects stepped
void Step(Ps2Cpu* c);
// Everything stopped and the GS pages kept for the effects given back (the original game, Mods::Original)
void Stop(Ps2Cpu* c);
// Inside the draw phase, after the game's own drawing (once a picture: twice a step with 60 fps animation, the halfway picture
// first): the effects drawn
void Draw(Ps2Cpu* c);
}
