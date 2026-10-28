// Resident Evil 4's Armadura (em3c), the suit of armour a Plaga wears, as RE4 plays it: its routines and the rules that move it
// between them, read from the decomp's em3c.cpp (reference only; this is our own code) and kept to its numbers. It runs against the
// shared World (re4_world.h).
//
// Its types: 0 and 1 the light armour, 2 and 3 the dark one; 1 and 3 hold the second weapon and play the second set of motions
// (Wep_type). Its body is the armour with its chainmail and weapon on the same bones (em3cModelInit), 1.2 times its size.
// Ported: standing still as armour until its placement's flag bit 0 is set (set 1: StartWait), then rising; waiting until it finds
// the player, walking or running at a point beside him (em3cRouteCk: a group spreads out, pulled in front of walls), turning, holding
// back while others are nearer (em3cStayCk), the swing and the lunging kick (MoveAtk: em3c_atk_tbl, its weapon's way at four points;
// the kick knocks him down), em3cDmCk's reactions (the head's own life and count: Dm_Head; below half its life the heavy stagger,
// Dm_Big), the head bursting (em3cPartsBombHead: the head flying off, hidden 45 frames on) and the Plaga growing in its place
// (em3cSetParasite: re4_obj16's head, the light armour's spitting one with its four tentacles, the dark armour's decapitating one;
// CoreAtk: its bite or its decapitation), and its death (Die_Normal: the armour falling apart, em3cPartsBombSet and Control's
// five-point pieces bouncing on the floor, then fading).
// Not yet: the ambush grab (set 2: AtkWait, its escape by the action button the World doesn't have: started as set 0), doors
// (em3cDoorOpenCk), its effects (EFF_EM3C), the partner, RE4's route finding (straight at the point beside him).
#pragma once

#include "re4_enemy.h"
#include "re4_math.h"
#include "re4_obj16.h"
#include "re4_world.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace re4
{
class Armadura : public Enemy
{
public:
    Armadura(int type, int hp, std::uint32_t setNumber) : Enemy(type, hp), m_setNumber(setNumber) {}
    void Step(World& world, Vec3& travel) override;
    void Hit(World& world, const re4::Hit& hit) override;
    bool IgnoresHits() const override { return m_wait || group == 3; }
    int HitSpheres() const override { return 2; }
    float Scale() const override { return 1.2f; }
    bool Hidden() const override { return m_visible <= 0.0f; }
    // its head off (hidden from HeadOffTimer on) and its pieces where they fell
    void Repose(std::vector<Mat4>& pose) const override;
    void Objects(std::vector<DrawnObject>& out) const override;

    enum Routine
    {
        RStartWait = 0, RAttackWait = 1, RWait = 2, RWalk = 3, RRun = 4, RTurn = 5, RMoveAttack = 6, RCoreAttack = 7,
        RNormal = 0, RBig = 1, RHead = 2,    // group 2
        RDie = 0                              // group 3
    };

private:
    // a piece of the armour falling (PBOMB_INFO): its five points and their speeds, its wait, its frame in the room
    struct Piece
    {
        int bone = 0, kind = 0;
        Vec3 point[5]{}, speed[5]{};
        int delay = 0;
        bool falling = false;           // motParts 0x01000000
        bool loose = false;             // a piece at all (0x25000002: its own matrix from now on)
        Mat4 room{};
    };
    void Set(int newRoutine, int newStep = 0, int newSub = 0) { SetIn(1, newRoutine, newStep, newSub); }
    void SetIn(int newGroup, int newRoutine, int newStep = 0, int newSub = 0)
    {
        group = newGroup;
        routine = newRoutine;
        step = newStep;
        sub = newSub;
    }
    void Start(World& world);                // em3c_R0_Init
    Mat4 Frame() const;                      // its model's frame in the room (its place, facing and size)
    Mat4 PartRoom(int bone) const;           // a bone's matrix in the room as last posed
    void Look(World& world);                 // em3cRouteCk
    bool Find(World& world);                 // em3cFindCk
    bool Stays(World& world) const;          // em3cStayCk
    void Choose(World& world, bool turning); // Walk's and Run's attack or turn
    void AttackCheck(World& world, int kind);// em3cAtkCk2
    void SetAttackWait(World& world);
    void AfterHit(World& world);             // the damage routines' exit
    void BombHead(World& world);             // em3cPartsBombHead
    void BombAll(World& world, int delay);   // em3cPartsBombSet
    void BombControl(World& world);          // em3cPartsBombControl
    void SetParasite(World& world);          // em3cSetParasite
    void Motion2(World& world, int light, int lightSeq, int dark, int darkSeq, int blend, std::uint32_t flags, int frame = 0);

    void StartWait(World& world);
    void Wait(World& world);
    void Walk(World& world);
    void Run(World& world);
    void Turn(World& world);
    void MoveAttack(World& world);
    void CoreAttack(World& world);
    void DmNormal(World& world);
    void DmBig(World& world);
    void DmHead(World& world);
    void Die(World& world);

    std::uint32_t m_setNumber = 0;
    std::uint32_t m_frames = 0;
    bool m_started = false;
    int m_life = 0, m_lifeMax = 0;
    bool m_wait = false;                     // Be_flg 0x400: still armour, no hits
    float m_visible = 1.0f;
    Vec3 m_drawPlace{};                      // where it stands after this frame's move (its pose's room frame)
    // its work (FREE_EM3C)
    std::uint32_t m_flags = 0;               // Be_flg: 1 a way to him, 0x10 head burst, 0x40 its fall heard, 0x80 found, 0x100 hit
                                             // routine, 0x200 head routine, 0x800 parasite out
    int m_timer = 0;
    float m_turnTo = 0;                      // TmpF
    float m_routeAngle = 0, m_routeAngleAbs = 0;
    float m_routeDistance = 1e8f;            // L_pl_route
    float m_toPlayer2 = 1e16f;               // l_pl
    Vec3 m_routePlace{};
    int m_coreVoice = 60;                    // Core_se_wait
    int m_runWait = 300;
    int m_attackWait = 0;
    int m_headLife = 0, m_headCount = 0;     // Head_hp, Head_cnt
    int m_headOff = 0;                       // HeadOffTimer
    bool m_headHidden = false;
    int m_held = 0;                          // HoseiCnt
    bool m_attackHit = false;                // Atk_ck
    int m_attackType = 0;
    bool m_secondSet = false;                // Wep_type
    Vec3 m_weaponPast[2]{};                  // its weapon part's place the last two frames (world_old2)
    bool m_weaponKnown = false;
    Vec3 m_placeLast{}, m_travelLast{};
    Vec3 m_playerPast[2]{};
    re4::Hit m_hit;
    bool m_near = false;
    std::vector<Piece> m_pieces;
    std::unique_ptr<HeadParasite> m_core;
    std::vector<std::unique_ptr<HeadParasite>> m_tentacles;
};
}  // namespace re4
