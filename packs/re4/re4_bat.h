// Resident Evil 4's bats (em29), as RE4 plays them: their routines and the rules that move them between them, read from the
// decomp's em29.cpp (reference only; this is our own code) and kept to its numbers. They run against the shared World
// (re4_world.h).
//
// Ported: waiting on the ground (WaitLand) or hanging from the ceiling (WaitCeiling) until the player comes within 5 m, flying
// about him (Walk: toward him, or back to their start beyond their guard radius, or away from him for a while, kept 100 mm to
// 2500 mm over the floor), banking round (Turn), shying off within 60 cm of him (em29RouteCk's escape), pushed apart from the
// other bats and out of his way (em29ObaHitCk); em29DmCk's hits (999 or 1000 off their 1000 from a handgun or a far shotgun,
// 9999 from the rest, none from a mine); shot down in the air, off the ceiling or on the ground (Dm_Air, Dm_Ceiling, Dm_Land)
// and getting up again (Dm_Recovery); dying, fading away and, while another bat is alive, coming back at their start
// (Die_Normal, Die_Reset), until ten have died in the room, when the rest fly off and fade (Die_FadeOut).
// Present in em29.cpp but not reachable, so not ported: AtkDash (a swoop biting him for 10) and AtkRush (the swarm on his
// head, 20 a touch). Nothing sets routine 4 or 5: Walk's timer starts Walk again, no setRno(1, 4 / 5) in the decomp, no
// r_no_1 store of 4 or 5 in the PS2 em29.rel (its routine table at 0x7390, Walk's 0xd08), no room code drives them.
// Stand-ins: RE4's route finding (RouteCkToPos: straight at him), RouteCkEscEm's escape point (straight away from him); fading
// in and out (invisible_factor) drawn as there or not. Not yet: their effects (EFF_EM29), the grenade's and the flash's
// blasts (DmgMgr's types), a ceiling over them (Outbreak's rooms have none), a placement's height for a ceiling bat.
#pragma once

#include "re4_enemy.h"
#include "re4_math.h"
#include "re4_world.h"

#include <cstdint>

namespace re4
{
class Bat : public Enemy
{
public:
    // Its type (em29's: 0), hit points (em29_R0_Init gives it 1000), its set number (emset_no: which frames it looks on)
    Bat(int type, int hp, std::uint32_t setNumber) : Enemy(type, hp), m_setNumber(setNumber) {}
    // A game frame (cEm29::move): its waits, its look at the player, the routine of the moment, kept apart from the others
    void Step(World& world, Vec3& travel) override;
    // A hit this frame (em29DmCk): its damage by weapon; the reaction by where it was (flying, on the ceiling, on the ground)
    void Hit(World& world, const re4::Hit& hit) override;
    bool IgnoresHits() const override { return hp <= 0 || !m_inPlay; }
    bool Airborne() const override { return m_airborne; }
    int HitSpheres() const override { return 2; }
    bool Hidden() const override { return m_visible <= 0.0f; }
    float Scale() const override { return 1.5f; }        // em29_R0_Init's

    // em29's routines (r_no_1 of group 1, its moves; of group 2 being hit; of group 3 dying)
    enum Routine
    {
        RWaitLand = 0, RWaitCeiling = 1, RWalk = 2, RTurn = 3,
        RDmAir = 0, RDmCeiling = 1, RDmLand = 2, RDmRecovery = 3,      // group 2
        RDieNormal = 0, RDieReset = 1, RDieFadeOut = 2                 // group 3
    };

private:
    void Set(int newRoutine, int newStep = 0, int newSub = 0) { SetIn(1, newRoutine, newStep, newSub); }
    void SetIn(int newGroup, int newRoutine, int newStep = 0, int newSub = 0)
    {
        group = newGroup;
        routine = newRoutine;
        step = newStep;
        sub = newSub;
    }
    Vec3 Now() const { return Plus(place, m_travel); }   // where it is so far this frame
    void Start(World& world);                // em29_R0_Init, before its first frame or hit
    bool Ended();                            // MotionMove's end (a looping motion's each time round)
    void Look(World& world);                 // em29RouteCk
    void SetSpeed(World& world, float rate); // em29SetSPeed
    void KeepApart(World& world);            // em29ObaHitCk
    bool FriendAlive(World& world) const;    // em29FriendCk
    void Squeak(World& world, bool rushing); // em29CallSe
    bool TenDead(World& world) const;        // Ctrl12CntCk(CTRL12_ID_CNT_EM29_DIE, 10)
    float FloorUnder(World& world, const Vec3& at) const;   // SatMgr.getFloor (-100000 for none)
    // the fall of Dm_Air and Dm_Ceiling: its speed and its spin; true when it came down on the floor
    bool Fall(World& world, bool spin);

    void WaitLand(World& world);
    void WaitCeiling(World& world);
    void Walk(World& world);
    void Turn(World& world);
    void DmAir(World& world);
    void DmCeiling(World& world);
    void DmLand(World& world);
    void DmRecovery(World& world);
    void DieNormal(World& world);
    void DieReset(World& world);
    void DieFadeOut(World& world);

    std::uint32_t m_setNumber = 0;
    std::uint32_t m_frames = 0;
    bool m_started = false;
    int m_life = 0;                          // its own life as its last frame left it: em29DmCk's damage is its own, not the
                                             // game's (which the record has taken already)
    bool m_airborne = false;
    bool m_inPlay = true;                    // be_flag 2
    float m_visible = 1.0f;                  // invisible_factor
    float m_toPlayer2 = 1e16f;               // l_pl: the square of the distance to him, flat
    float m_startY = 0;                      // its height at the frame's start (pos_old.y)
    // its work (Em29Work)
    std::uint32_t m_flags = 0;               // 1 its way to him found, 8 hit or dying, 0x10 rushing, 0x20 on the ground,
                                             // 0x40 on the ceiling, 0x80 killed by a blast
    int m_timer = 0;
    float m_dmRot = 0;
    float m_routeAng = 0, m_routeAngAbs = 0;
    float m_targetAng = 0, m_targetAngAbs = 0, m_targetDist = 0;
    Vec3 m_routePlace{}, m_targetPlace{};
    Vec3 m_speed{}, m_targetSpeed{};
    Vec3 m_startPlace{};
    float m_startFacing = 0;
    float m_gravity = 0;
    int m_atkTimer = 0, m_escTimer = 0;
};
}  // namespace re4
