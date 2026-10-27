// Resident Evil 4's crow (em23), as RE4 plays it: its routines and the rules that move it between them, read from the decomp's
// em23.cpp (reference only; this is our own code) and kept to its numbers. It runs against the shared World (re4_world.h).
//
// Ported: pecking about on the ground (Wait) until the player comes within 5 m, taking off turning away from him (Takeoff, the
// folded wings swapped for the spread ones on its flap), circling at its height over him for good (Turn, 8 to 12 m by its set
// number, banking with the glides of its sequences), the start of a set 1 crow (R20ALanding: on the ground with 1 hit point,
// then the same take-off), em23DmCk's hits (900 to 1099 off its life from a handgun or a far shotgun, 9999 from the rest, none
// from a mine), shot out of the air or off the ground (Dm_Air: tumbling down spinning, then dead or flapping back up to take
// off again) and dying (Die_Normal, left lying).
// Present in em23.cpp but not reachable, so not ported: Landing, ToCorpse and Eat (the crow landing on a corpse the room hands
// it and pecking at it) and TakeoffDash (from ToCorpse). Nothing sets routine 5 (Landing): no setRno(1, 5) in the decomp, no
// r_no_1 store of 5 in the PS2 em23.rel (its routine table at 0x6c90, Landing's 0x18e8), and no room code sets pCorpse.
// Stand-ins: the player shooting (STA_PL_FIRE, which startles it from 10 m): never; the burning death's darkening: not drawn. Not yet: its blood and feathers (EFF_EM23), the dropped item, a ceiling over it
// (RE4's checkAir: Outbreak's rooms have floors and walls only, so indoors it circles up through the roof).
#pragma once

#include "re4_enemy.h"
#include "re4_world.h"

#include <cstdint>

namespace re4
{
class Crow : public Enemy
{
public:
    // Its type (em23's: 0), hit points, its set number (emset_no: its height over the player, its take-off's sequence)
    Crow(int type, int hp, std::uint32_t setNumber) : Enemy(type, hp), m_setNumber(setNumber) {}
    // A game frame (cEm23::move): its waits, the routine of the moment, its wing beat's sound
    void Step(World& world, Vec3& travel) override;
    // A hit this frame (em23DmCk): its damage by weapon, then shot down
    void Hit(World& world, const re4::Hit& hit) override;
    // falling shot or dead (Dm_Air's dmg.m_Timer 0x80, the atari off), and gliding up from R20ALanding's take-off: no hits
    bool IgnoresHits() const override { return m_noHits; }
    bool Airborne() const override { return m_airborne; }
    int HitSpheres() const override { return 2; }
    // (RE4's EM_STATUS_LOCKOFF, em23_R0_Init, isn't Enemy::SetAside: the aim skips a set-aside record too, and a ready-forward shot
    // flies over a snake and under a crow, so set aside nobody could shoot it)
    float Scale() const override { return m_scale; }
    // set 1 its folded wings (em23SetWing(1), ARC 7), set 2 its spread ones (ARC 6)
    bool SetShown(int set) const override { return set == 1 ? m_wing == 1 : set == 2 ? m_wing == 0 : true; }

    // em23's routines (r_no_1 of group 1, its moves; of group 2 being hit; of group 3 dying)
    enum Routine
    {
        RR20ALanding = 0, RWait = 1, RTakeoff = 2, RTurn = 4,
        RDmAir = 0,              // group 2
        RDieNormal = 0           // group 3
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
    bool Ended();                            // MotionMove's end (a looping motion's each time round)
    bool PlayerNear(float near2) const;      // EM23_PL_NEAR (the player shooting's 10 m: a stand-in, never)
    void WaitMotion(World& world);           // em23WaitMotion
    void TakeoffMotion(World& world);        // em23TakeoffMotion
    void TakeoffStart(World& world);         // Takeoff's (and R20ALanding's) start: still, a heading away, its timers
    void FlyMove(World& world);              // em23FlyMove
    bool AddSpeedAir(World& world, float ang);   // em23AddSpeedAir: moved by its speed; true when it came down on the floor
    void SetWing(int on) { m_wing = on; }    // em23SetWing: 1 the folded wings, 0 the spread ones

    void R20ALanding(World& world);
    void Wait(World& world);
    void Takeoff(World& world);
    void Turn(World& world);
    void DmAir(World& world);
    void DieNormal(World& world);

    std::uint32_t m_setNumber = 0;
    bool m_started = false;
    int m_life = 0;                          // its own life as its last frame left it: em23DmCk's damage is its own, not the
                                             // game's (which the record has taken already)
    bool m_airborne = false;
    bool m_noHits = false;                   // dmg.m_Timer 0x80: falling, no more hits
    float m_toPlayer2 = 1e16f;               // l_pl: the square of the distance to him, flat
    // its work (Em23Work)
    int m_timer = 0, m_turnTimer = 0, m_turnDir = 0;
    float m_targetAng = 0;                   // the take-off's heading; Dm_Air: its height last frame
    Vec3 m_speed{};                          // spd: its speed in its own frame
    float m_dmRotSpeed = 0, m_dmAng = 0;
    float m_flyHeight = 8000.0f;             // its height over the player
    int m_moveTimer = 0, m_stateTimer = 0;
    int m_wing = -1;                         // em23SetWing's: 1 folded, 0 spread, -1 none yet
    float m_startY = 0;                      // its height at the frame's start (pos_old.y)
    float m_scale = 1.0f;                    // its size (em23_R0_Init's: 0.9 to 1.1)
};
}  // namespace re4
