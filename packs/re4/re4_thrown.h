// A Ganado's weapon out of its hand, as RE4's cEmWep (game/emwep.cpp, reference only; this is our own code) moves it: thrown
// (emWep_R1_Throw: a hatchet, sickle or bucket flying end over end at the player), a lit stick of dynamite thrown
// (emWep_R1_BombThrow: tumbling and bouncing until its fuse burns down and it blows up) or dropped (cEm10::setWeaponFall).
// It runs against the Ganado's World (re4_ganado.h) for the room and the player. Places in millimetres, a matrix row-major
// 3x4 (column 3 the place), as RE4's Mtx.
#pragma once

#include "re4_effects.h"
#include "re4_motion_player.h"

namespace re4
{
class World;

struct Thrown
{
    enum class Kind
    {
        Throw,     // emWep_R1_Throw
        Bomb,      // emWep_R1_BombThrow
        Fall,      // setFall: dropped (not RE4's three-node rope: it falls straight, lies flat where it lands)
        Rest,      // LostWait: lying still, then fading
        Spit,      // obj08 with em25's poison: flying straight under its gravity for its life
        Gone
    };
    Kind kind = Kind::Gone;
    int type = 0;                  // em10's Wep_type
    int module = 0x10;             // the module whose sounds and effects it plays (em10's; em25's poison)
    effects::Mtx matrix{};         // its frame in the room (pEm->mat)
    Vec3 place{}, before{};        // pos, pos_old
    Vec3 speed{};                  // throw_v
    float gravity = 0;
    int fuse = 0;                  // Bomb_wait
    int timer = 0, ticks = 0;      // Timer (the throw's sound, the rest), Timer2 (the fuse's ticks)
    bool bounced = false;          // the dynamite's first bounce heard (TmpU32)
    float fade = 1.0f;
};
constexpr int Spat = -1;           // a Thrown's type for the Plaga's poison: no model drawn

// cEmWep::setThrow: the weapon in its frame `held` (its hand's) thrown at `speed` (millimetres a frame) under `gravity`
Thrown ThrowOf(int type, const effects::Mtx& held, const Vec3& speed, float gravity);
// cEmWep::setBombThrow: the lit dynamite thrown at `speed`, going off `fuse` frames on
Thrown BombOf(const effects::Mtx& held, const Vec3& speed, int fuse);
// cEmWep::setFall: the weapon let fall from its hand
Thrown FallOf(int type, const effects::Mtx& held);

// em25SetPoison: the Plaga's poison spat from `from` at `speed` (SetObj08Spd: 10 a frame of gravity, 30 frames of life); em2dSetPoison's
// the same with the Novistador's (`module` 0x2D: its effects, its power, its sound)
Thrown SpitOf(const Vec3& from, const Vec3& speed, int module = 0x25);

// A frame of it; false once it's gone (blown up, faded)
bool Step(Thrown& thrown, World& world);

// PlBombHitCk: a blast at `at` (radius `radius`) against the player: within 2500 mm of his hips and nothing between, 1200 of his
// life (left 1 when he had 501 or more); true when it reached him (farther, up to radius + 300 mm, it only knocks him: not yet)
bool BombHitsPlayer(World& world, const Vec3& at, float radius);
}  // namespace re4
