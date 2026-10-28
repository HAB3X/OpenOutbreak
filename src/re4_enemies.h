// Resident Evil 4's enemies in Outbreak, played by RE4's own rules rather than Outbreak's: an RE4 enemy (a zombie whose model
// tools/guest/re4_as_enemy.py made from RE4's) runs RE4's routines (packs/re4/re4_ganado.h) in place of the zombie's, and its
// skeleton is posed each frame by RE4's motions as RE4 plays them (packs/re4/re4_motion_player.h). Outbreak keeps what the
// game around it needs: its record, its hit points and the hits it takes, its collision with the room.
//
// The pack it reads is the RE4 pack's em10/ (src/re4_pack.h; tools/guest/re4_as_enemy.py's PACK folder writes it: the skeleton,
// the model's nodes, em10's motions and sequences). A Ganado that grabs the player holds him as RE4 holds Leon: Kevin plays Leon's side of the grab (his
// motion banks' 127-131, tools/guest/re4_player_motion.py), held still, his presses counted as RE4's button mash.
// Single play, File 1 only.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>

namespace Re4Enemies
{
// The zombies' frame routine (game 0x664290, the enemy in a0; `original` as recompiled): an RE4 enemy's frame with RE4's
// routines in place of the zombie's
void EnemyFrame(Ps2Cpu* c, Ps2Function original);
// An enemy's hit spheres placed for the frame (game 0x5AB840, the enemy in a0: each sphere of its table on its model node, the
// count of them set, as each frame): an RE4 brain's count kept to its own (re4::Enemy::HitSpheres)
void EnemySpheres(Ps2Cpu* c, Ps2Function original);
// Whether an enemy record is an RE4 box standing (re4::Box)
bool IsBox(uint32_t record);
// Whether the partners leave an enemy record alone (PartnerAi::SetIgnored): a box, or one its brain sets aside (a snake in its
// closed box), from the room's first frame (before its brain's, by its class's choice)
bool PartnersLeave(uint32_t record);
// The aim's target finder (game 0x62D6A0, a0 the character; it writes the target at +0x24): an RE4 box only when no enemy would
// do, as RE4's crates are shot when the coast is clear, and only the player's. The boxes are untargetable for a first call; with
// no target, the player's call is made again as the game has them
void AimTarget(Ps2Cpu* c, Ps2Function original);
// The gun's elevation (game 0x556800, a0 the character; +0xBC8): the player's from his pad's up and down only, the partners'
// toward their target (0x346E40). With an RE4 enemy that sits under his hand his aim target (a crate, a snake, a Plaga on the
// floor), his tilted down at it too, as the partners' are: the one place that decides the player's tilt at RE4 targets
void GunElevation(Ps2Cpu* c, Ps2Function original);
// The game's skeleton walk of a model (a0 a node, a1 its parent's world matrix): an RE4 enemy's nodes' local matrices written
// before its root is walked
void SkeletonWalk(Ps2Cpu* c, Ps2Function original);
// Once a game frame, before RE4's effects step: the Ganados' weapons out of their hands (thrown, dropped) moved and shown
void ThrownFrame(Ps2Cpu* c);
// An enemy's damage taken off (game 0x60F0C0: a0 the enemy, a1 the attacker; `next` the rest of the chain): a hit on a
// Ganado noted for its reaction (where it landed, who made it)
void EnemyDamage(Ps2Cpu* c, Ps2Function next);
// A character's control step (a0 the character; `next` the rest of the chain): the player held by a Ganado has his pad taken
// away, his presses counted as the mash
void ControlStep(Ps2Cpu* c, Ps2Function next);
// An RE4 enemy's bone (its pack skeleton's, as posed last frame) in the room: rows the bone's axes, the last column its place,
// in RE4's millimetres (Outbreak's centimetres x 10); false when the record isn't an RE4 enemy or the bone isn't posed. For
// RE4's effects on its parts (src/re4_effects_game.h)
bool PartWorld(uint32_t record, int bone, float world[3][4]);
// Whether a hit on this enemy (`killing`: it takes its last hit points) has its RE4 effects played by the enemies here, after
// the Ganado's own reaction decides them (the head lost or not): an enemy the Ganado runs or will run, its death RE4's. The
// weapons (src/guest_weapons.cpp) play the effects of every other RE4 weapon hit
bool PlaysHitEffects(uint32_t record, bool killing);
// RE4's fire on an enemy standing in it (an incendiary's flames: src/guest_weapons.h), for the enemy's brain to take by RE4's rules
// (the Ganado's em10DmCk fire: burning, 500 and 10 a frame, or 500 down; not again for 120 frames); false when the record isn't run
// by an RE4 Ganado's brain (the fire's own damage is then the caller's)
bool InFire(uint32_t record);
}
