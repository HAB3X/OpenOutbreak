// Resident Evil 4's cow (em26), as RE4 plays it: standing in its field, read from the decomp's em26.cpp (reference only; this is
// our own code) and kept to its numbers. It runs against the shared World (re4_world.h).
//
// Ported: chewing and now and then lowing (its breath now and then), half the herd's motions mirrored; its hits (em26DmCk: the
// weapon's damage, the game's here; the incendiary, the flash, the mine, 0x16, 0x2A and the knife nothing), a flinch for a hit on
// its head or its tail or one hit in five (Dm_Small by where), and once it has taken over 500 in all, the butt at
// the player beside its head (Atk: em26_atk_info, 300 off his life, never the last of it); its death (Die_Normal: the corpse stays,
// its item dropped). Out of the partners' and the aim's way (EM_STATUS_LOCKOFF). Its hit spheres: its head (part 5) and its body
// (YarareInit's part 2).
// Not yet: its effects (EFF_EM26), fire's death and the darkened corpse, a sphere on its tail (part 0x18: its tail's flinch).
#pragma once

#include "re4_enemy.h"
#include "re4_math.h"
#include "re4_world.h"

#include <cstdint>

namespace re4
{
class Cow : public Enemy
{
public:
    Cow(int type, int hp, std::uint32_t setNumber) : Enemy(type, hp), m_setNumber(setNumber) {}
    void Step(World& world, Vec3& travel) override;
    void Hit(World& world, const re4::Hit& hit) override;
    bool IgnoresHits() const override { return group == 3; }
    int HitSpheres() const override { return 2; }
    bool SetAside() const override { return true; }

    enum Routine
    {
        RWait = 0, RAttack = 1,     // group 1
        RSmall = 0,                 // group 2
        RDie = 0                    // group 3
    };

private:
    void SetIn(int newGroup, int newRoutine)
    {
        group = newGroup;
        routine = newRoutine;
        step = 0;
        sub = 0;
    }
    std::uint32_t Flags(std::uint32_t plain) const { return m_mirrored ? (plain | Mirrored) : plain; }
    Vec3 PartPlace(int bone) const;
    void Breath(World& world);               // em26BreathSe
    void Wait(World& world);
    void Attack(World& world);
    void Small(World& world);
    void Die(World& world);

    std::uint32_t m_setNumber = 0;
    bool m_started = false;
    int m_life = 0;
    bool m_mirrored = false;                 // flags 0x10: its motions mirrored
    int m_damageTotal = 0;                   // dmgTotal
    std::uint32_t m_voice = 0;               // sndId
    int m_breath = 0;                        // breathTimer
    bool m_hitPlayer = false;                // atkHit
    Vec3 m_head{}, m_headLast{};             // its head's (part 4's) place this frame and last
    bool m_headKnown = false;
    int m_hitPart = 0;                       // the hit's part
};
}  // namespace re4
