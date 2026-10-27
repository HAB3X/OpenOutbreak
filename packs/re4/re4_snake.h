// Resident Evil 4's snake (em24), as RE4 plays it: its routines and the rules that move it between them, read from the decomp's
// em24.cpp (reference only; this is our own code) and kept to its numbers. It runs against the shared World (re4_world.h).
//
// Ported: the snake in a box (set 0, BoxWait): coiled, facing the player, out of the hits' way until its box is opened
// (its placement flag's bit 0: Release), then 45 frames on it springs at him (the bite on its head, em24AtkCk: 100 off his
// life, never the last of it, once a spring) and lands on the floor, free; the free snake (any other set, Free): slithering
// about away from him and pausing when it's held back; em24DmCk's hits (every one kills it but the mine's, the flash's and
// 0x14, 0x16, 0x2A); its death (the motion, then sinking 2 mm a frame and fading away).
// Present in em24.cpp but not reachable, so not ported: CoilWait and Coil (coiled up facing him) and R0_Damage. Nothing sets
// routine 1 or 3 (no setRno(1, 1 / 3) in the decomp; the PS2 em24.rel, its routine table at 0x5c10, stores only 0 and 2 to
// r_no_1) and nothing sets r_no_0 2.
// Release is the box's hook: RE4's room code sets the flag when the box breaks (cEmBox, not here yet: the Studio's placement
// flag 1 starts it open). Not yet: its effects (EFF_EM24: blood, the splash in water), the egg it drops (id 8, 9 or 0xA), its
// tilt on a slope (em24SlopeMove), the fire's kill.
#pragma once

#include "re4_enemy.h"
#include "re4_math.h"
#include "re4_world.h"

#include <cstdint>

namespace re4
{
class Snake : public Enemy
{
public:
    // Its type (em24's: 0), hit points, its set number (emset_no)
    Snake(int type, int hp, std::uint32_t setNumber) : Enemy(type, hp), m_setNumber(setNumber) {}
    // A game frame (cEm24::move): the routine of the moment, held back counted
    void Step(World& world, Vec3& travel) override;
    // A hit this frame (em24DmCk): dead but for a few weapons
    void Hit(World& world, const re4::Hit& hit) override;
    bool IgnoresHits() const override { return hp <= 0 || m_noHits; }
    // in box mode (checkAir, not the floor), or dead (cEm24::move holds only a living snake to the floor: it sinks)
    bool Airborne() const override { return m_inBox || hp <= 0; }
    int HitSpheres() const override { return 2; }
    // (RE4's EM_STATUS_LOCKOFF, em24_R0_Init, isn't Enemy::SetAside: the aim skips a set-aside record too, and a ready-forward shot
    // flies over a snake, so set aside nobody could shoot it.) But in its closed box it's out of sight: no one's to aim at or
    // fight, as the box in front would take the shots
    bool SetAside() const override { return InClosedBox(); }
    bool Untargetable() const override { return InClosedBox(); }
    bool Hidden() const override { return m_visible <= 0.0f; }
    float Scale() const override { return m_scale; }
    // Its box opened (cEm::flag bit 0, which RE4's room code sets as the box breaks): a snake in a box springs out
    void Release() { flag |= 1; }

    // em24's routines (r_no_1 of group 1, its moves; group 3 is dying, its steps in r_no_1)
    enum Routine
    {
        RBoxWait = 0, RFree = 2
    };

private:
    bool InClosedBox() const { return group == 1 && routine == RBoxWait && !(flag & 1); }
    void Set(int newRoutine, int newStep = 0, int newSub = 0)
    {
        group = 1;
        routine = newRoutine;
        step = newStep;
        sub = newSub;
    }
    void Start(World& world);                // em24_R0_Init, before its first frame or hit
    Vec3 Now() const { return Plus(place, m_travel); }
    Vec3 PartPlace(int bone) const;          // a bone's place in the room as last posed
    void Bite(World& world);                 // em24AtkCk

    void BoxWait(World& world);
    void Free(World& world);
    void Die(World& world);

    std::uint32_t m_setNumber = 0;
    bool m_started = false;
    int m_life = 0;                          // its own life as its last frame left it (em24DmCk's rules, not the game's damage)
    bool m_noHits = false;                   // dmg.m_Timer 2: in its box, springing
    bool m_inBox = false;                    // Be_flg 4: in box mode (off the floor's hold: checkAir)
    float m_visible = 1.0f;                  // invisible_factor
    float m_scale = 1.1f;                    // its size (em24_R0_Init's: 1.1 to 1.25)
    Vec3 m_head{}, m_headLast{};             // its head's (part 5's) place last frame and the frame before
    bool m_headKnown = false;
    Vec3 m_placeLast{}, m_travelLast{};      // where it was and how far it meant to go last frame (HoseiCnt)
    // its work (FREE_EM24)
    int m_timer = 0, m_timer2 = 0;
    int m_held = 0;                          // HoseiCnt: frames it moved under half of what it meant to
    int m_motionEnded = 0;                   // motEnd
    bool m_bit = false;                      // Atk_ck: this spring has bitten
    Vec3 m_speed{};                          // spd
    float m_targetDir = 0;                   // Target_dir
};
}  // namespace re4
