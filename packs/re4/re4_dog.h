// Resident Evil 4's Colmillos, the wolf-dogs (em22), as RE4 plays them: their routines and the rules that move them between them,
// read from the decomp's em22.cpp (reference only; this is our own code) and kept to its numbers. They run against the shared World
// (re4_world.h), as the Ganado does.
//
// Ported: waiting (turning to the player), running about at him, the charge, turning, the growl facing him, the side step, running
// away when he is near (em22_R1_Escape), the leap (JumpAtk) and the bite on top of him (JumpAtkHit: his life drained while he
// mashes, a failed mash bitten harder, a kill when he has 1 left), the lash of the parasites out of its back (ParaAtk, ParaAtkHit),
// getting up, the flinch (Dm_Small), blown off its feet (Dm_Blow, the fall's landing taking more life) and the corpse sinking
// (Die_Lost); em22DmCk's reactions by weapon.
// Stand-ins where the World has no answer yet: RE4's route finding (Em22RouteCk's RouteCkToPos: straight at the player here, and
// RouteCkEscEm's escape point straight away from him), the player aiming at it (em22LockCk: never), on the screen
// (em22ScreenInCk: always). Not yet: the parasites drawn (em22SetParasite's cObj16 models on its back: the lash hits him unseen),
// low walls jumped (em22JumpCk, Jump), doors opened (em22DoorOpenCk), the neck turned to him and the run's tilt (em22NeckMove,
// em22DirMatrix), the bite's cut-in camera (em22CamMove), its effects (drool, blood, splashes), its footsteps (em22FootSeControl),
// the kennel, cage and goto routines (R11B_A-C, InCage, JumpWait, Goto: a room's scripts start them).
#pragma once

#include "re4_enemy.h"
#include "re4_world.h"

#include <cstdint>

namespace re4
{
class Colmillo : public Enemy
{
public:
    // Its type (em22's: 0), hit points, its set number (emset_no: which of the run's sequences, which frames it looks round on)
    Colmillo(int type, int hp, std::uint32_t setNumber) : Enemy(type, hp), m_setNumber(setNumber) {}
    // A game frame (cEm22::move): its waits, its look at the player, the routine of the moment (its branch check, then its move)
    void Step(World& world, Vec3& travel) override;
    // A hit this frame (em22DmCk): the reaction by weapon; a kill blows it away
    void Hit(World& world, const re4::Hit& hit) override;

    // em22's routines (r_no_1 of group 1, its moves; of group 2 being hit; of group 3 dying)
    enum Routine
    {
        RWait = 6, RRunAbout = 7, RRun = 8, RTurn = 9, REscape = 0xA, RThreat = 0xB, RSideStep = 0xC, RJumpAttack = 0xD,
        RJumpAttackHit = 0xE, RParaAttack = 0xF, RParaAttackHit = 0x10, RWakeup = 0x11, RParasite = 0x12,
        RSmall = 0, RBlow = 1,   // group 2
        RLost = 0                // group 3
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
    void Look(World& world);                 // Em22RouteCk
    void RunMotion(World& world);            // em22SetRunMotion
    void RunTurn();                          // em22RunTurn
    bool ParasiteCheck();                    // em22SetParasiteCk
    bool PlayerRunsAt(World& world);         // em22PlRunCk2
    bool PlayerFacesIt(World& world, float limit) const;   // Muku of his facing to it within `limit`
    bool Seen(World& world) const;           // the line from it to him clear 500 mm up (EatMgr / SatMgr at its height)
    // em22_R1_br_JumpAtk's box: him inside 500 mm across, 1200 mm ahead, 500 mm up or down
    bool InBox(World& world, float ahead) const;

    void Wait(World& world);
    void RunAbout(World& world);
    void Run(World& world);
    void Turn(World& world);
    void Escape(World& world);
    void Threat(World& world);
    void SideStep(World& world);
    void JumpAttack(World& world);
    void JumpAttackHit(World& world);
    void ParaAttack(World& world);
    void ParaAttackHit(World& world);
    void Wakeup(World& world);
    void Parasite(World& world);
    void Small(World& world);                // Dm_Small
    void Blow(World& world);                 // Dm_Blow
    void Lost(World& world);                 // Die_Lost

    std::uint32_t m_setNumber = 0;
    std::uint32_t m_frames = 0;              // its frames (as pG->Frame_cnt for the look once in 4)
    // the work (Em22Work) these routines use
    std::uint32_t m_flags = 0;               // 1 he's in sight, 2 waking up, 4 its neck follows him, 8 leaping, 0x10 parasites out,
                                             // 0x20 growing them, 0x80 in the air, 0x200 the lash
    int m_timer = 0, m_timer2 = 0;
    float m_delta = 0;                       // Turn: the angle left; Jump: the height left
    float m_routeAngle = 0, m_routeAngleAbs = 0;    // routeAng: how far it would turn to the way to him
    float m_targetAngleAbs = 0;              // targetAngAbs: the same to where it goes (him, or the escape point)
    float m_toPlayer2 = 0;                   // l_pl: the square of the distance to him
    float m_playerDistance = 1e8f;           // plDist: the way's length to him (straight here)
    Vec3 m_routePlace{};                     // routePos: where it runs to
    Vec3 m_blowSpeed{};                      // blowSpd
    int m_playerHurtWait = 0;                // plDeadWait: frames since he was hurt (no attack)
    int m_stuckTimer = 0;                    // stuckTimer: it turns slower while stuck
    int m_escapeTimer = 0;                   // escTimer: running away (the escape point is its target)
    int m_stuckCount = 0;                    // stuckCnt
    int m_parasiteWait = 0;                  // paraWait: frames until the parasites may grow (300 to 1199)
    int m_lockCount = 0;                     // lockCnt
    std::uint32_t m_sounds[3] = {};          // sndId: the bite's sounds
    float m_scale = 1.0f;                    // scale: the corpse squashed
    bool m_started = false;
    Vec3 m_placeLast{}, m_travelLast{};      // where it was and how far it meant to go last frame (stuckCnt)
    re4::Hit m_hit;                          // the hit being reacted to
};
}  // namespace re4
