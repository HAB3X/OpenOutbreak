// Resident Evil 4's Ganado (em10) as RE4 plays it: its routines and the rules that move it between them, read from the decomp's
// em10.cpp (reference only; this is our own code) and kept to its numbers. It runs against a World, the game it is put in, which
// gives it the player and the room and carries out what it does to the player.
//
// So far: waiting, finding the player, walking at him (turning by RE4's rate), turning round, the grab (the lunge picked by
// where the player is, the catch frame, the box he must be in) and its two holds: the strangle from the front (his life
// drained, the button mash, the throw down or the kick off) and the hold from behind (when others are near), getting up
// after being kicked down; and being hit (em10DmCk and the reactions by weapon class: the flinch by where it's hit, the
// head hit, blown off its feet, a twitch on the floor, knocked to its knees) and dying (collapsing, dying where it lies, the
// head lost to a killing head shot). Not yet: weapons of its own, the dash and the dash grab, falls off ledges, the
// parasite, doors, ladders and windows, goto orders, the kick prompt, sounds and voices.
#pragma once

#include "re4_motion_player.h"

#include <cstdint>
#include <vector>

namespace re4
{
class Ganado;

// The game the Ganado is in. Places in millimetres, turns in radians (0 facing +z, a quarter turn facing +x)
class World
{
public:
    virtual ~World() = default;
    virtual Vec3 PlayerPlace() = 0;
    virtual float PlayerFacing() = 0;
    virtual int PlayerLife() = 0;              // in RE4's points (Leon's 1200)
    virtual bool PlayerHurtNow() = 0;          // in a damage reaction (RE4's pPL->dmg.isDamage)
    virtual bool PlayerRunning() = 0;
    virtual bool LineClear(const Vec3& from, const Vec3& to) = 0;   // nothing of the room between
    virtual std::uint32_t Random() = 0;
    virtual int GameLevel() = 0;               // RE4's difficulty rank, 1..10
    virtual bool OtherGanadoNear(const Ganado& self, float distance) = 0;
    virtual bool OtherGanadoFinding(const Ganado& self) = 0;
    // A motion of the Ganado's pack and its sequence (by the decomp's number in em10's archive), null when missing
    virtual const Motion* MotionOf(int number) = 0;
    virtual const Sequence* SequenceOf(int number) = 0;
    // The player held by this Ganado: his motion (one of HeldMotion), his place moved by `by`, his facing; let go
    enum class HeldMotion
    {
        Strangled,
        Thrown,
        KickOff,
        HeldBehind,
        BreakFree,
        SawStruggle,       // the chainsaw in the neck (plem10_C_SawHit)
        SawBreakFree,
        SawDecapitated,    // the overhead critical (plem10_C_SawCriHit)
        SawDeath           // the struggle lost (the player's own death, his head lost)
    };
    virtual void HoldPlayer(HeldMotion motion) = 0;
    virtual void MovePlayer(const Vec3& by, float facing) = 0;
    virtual void ReleasePlayer() = 0;
    virtual void BreakHold() = 0;              // let go at once, his side of the hold ended too (the Ganado was hit)
    virtual bool PlayerHeld() = 0;             // by anyone (RE4's STA_PL_CATCHED)
    virtual bool PlayerIsAda() = 0;            // the player held as RE4 holds Ada (pl_type 2), not Leon
    virtual int MashCount() = 0;               // the button presses since the hold began (PlGacha)
    virtual void HurtPlayer(int points) = 0;
    virtual void SetPlayerLife(int points) = 0;    // pG->pl_life set (the chainsaw leaves him 1, its kill 0)
    virtual void PlayerHeadLost() = 0;             // em10PlHeadLost: his head off
    // SndCall: an RE4 sound of a block (8 the Ganado's own, 6 the room's, where the chainsaw's are) at the Ganado (or anywhere
    // with `at` null); its ID for StopSound, 0 when none
    virtual std::uint32_t Sound(int block, int number, const Vec3* at) = 0;
    virtual void StopSound(std::uint32_t id) = 0;
};

// A hit the Ganado took this frame (cEm::dmg: what RE4's hit code leaves for em10DmCk)
struct Hit
{
    int weapon = 2;        // RE4's dmWep (Em10DmSetWep_tbl's index): 0 a bare-hand blow, 1-4 handguns, 7/8/0x21 shotguns...
    int part = 0;          // the YARARE part hit (parts_no: 5 the head, 0x13 / 0x17 the thighs, 0x14 / 0x18 the knees...)
    Vec3 from{};           // where the shot came from (m_PosFrom)
    float distance2 = 0;   // the square of the distance to it (part->len)
};

// A weapon in the Ganado's hand (em10's Wep_type and where em10WeaponSet hangs it: on a bone, moved and turned)
struct GanadoWeapon
{
    int type = 0;          // 0 none, 4 the chainsaw
    int bone = 0;
    Vec3 offset{}, turn{};
};

class Ganado
{
public:
    // Its type (em10's types: 0 the village Ganado), hit points
    Ganado(int type, int hp, std::uint32_t setNumber) : type(type), hp(hp), m_walkStyle(setNumber % 5) {}
    // A game frame: the routine of the moment (its branch check, then its move). `travel` is how far it moved in the room
    // (millimetres) and `facing` where it faces now
    void Step(World& world, Vec3& travel);
    // A hit this frame (before Step): its hit points are already the hit's (hp), this picks the reaction (em10DmCk)
    void Hit(World& world, const re4::Hit& hit);
    bool headLost = false; // its head shot off (em10LostHead): the game hides it
    GanadoWeapon weapon;   // what it holds
    std::vector<Mat4> pose;// its bones' world matrices as last posed (model space, millimetres): where its weapon is

    Vec3 place{};          // in the room (the game moves it by `travel`, keeping it out of walls, and gives it back)
    float facing = 0;      // em->ang.y
    int type = 0, hp = 0;
    MotionPlayer motion;
    int group = 1;                         // r_no_0: 1 its moves, 2 being hit, 3 dying
    int routine = 0, step = 0, sub = 0;    // r_no_1, r_no_2, r_no_3

private:
    void Set(int newRoutine, int newStep = 0, int newSub = 0) { SetIn(1, newRoutine, newStep, newSub); }
    void SetIn(int newGroup, int newRoutine, int newStep = 0, int newSub = 0)
    {
        m_travelScale = 1.0f;
        group = newGroup;
        routine = newRoutine;
        step = newStep;
        sub = newSub;
    }
    void SetMotion(World& world, int number, int sequence, int blend, std::uint32_t flags, int frame = 0);
    std::uint16_t Move();                  // MotionMove: the motion's travel added
    std::uint16_t CatchMove(World& world); // EmCatchMotionMove: the travel, following the held player, closing in
    void Look(World& world);               // the distances and angles to the player the routines read
    float Muku(const Vec3& to, float from, float limit) const;

    bool FindCheck(World& world, int a);
    void SetFind(World& world);
    void WalkSet(World& world);
    bool CatchCheck(World& world);
    bool CatchStartCheck(World& world);
    void HoldPlayer(World& world, float ang, float x, float z, World::HeldMotion held);
    void SetAttackWait(World& world);

    void Wait(World& world);
    void Find(World& world);
    void Walk(World& world);
    void Turn180(World& world);
    void Catch(World& world);
    void NeckHang(World& world);
    void Backhold(World& world);
    void DownWakeWait(World& world);
    void DownWake(World& world);
    void Damage(World& world);
    void Die(World& world);
    void HitByBullet(World& world, const re4::Hit& hit, bool react);
    void Flinch(World& world);       // Dm_Small
    void HeadHit(World& world);      // Dm_Head
    void Blow(World& world);         // Dm_Blow
    void KneeDown(World& world);     // Dm_KneeDown
    void DownHit(World& world);      // Dm_Down
    void DieCramp(World& world);     // Die_Cramp: dead, lying still
    void DieDown(World& world);      // Die_Down
    void DieNormal(World& world);    // Die_Normal
    void Stay(World& world);         // Stay: the player dead, it stands over him
    void SawStart(World& world);     // C_SawStart
    void SawAttack(World& world, bool critical);   // C_SawAtk / C_SawCriAtk
    void SawHit(World& world);       // C_SawHit
    void SawCriticalHit(World& world);   // C_SawCriHit
    bool SawAttackCheck(World& world);   // em10CsawAtkCk
    bool SawHitCheck(World& world);      // em10CsawHitCk
    int m_sawGuard = 0;
    std::uint32_t m_sawSound = 0;        // Seid_csaw: the saw's own sound playing
    bool m_headSound = false;                  // Csaw_regist: hits a chainsaw Ganado shrugs off before it flinches

    Vec3 m_travel{};
    // the work (FREE_EM10) these routines use
    std::uint32_t m_flags = 1;             // Be_flg: 1 active, 0x10 / 0x1000000 down, 0x20 kicked, 0x100 found the player, 0x800 holding
    int m_timer = 0, m_timer2 = 0, m_timer3 = 0, m_wakeTimer = 0, m_attackWait = 0;
    int m_lunge = 0;                       // TmpU32 of Catch
    float m_tmpF = 0, m_tmpF2 = 0;
    float m_toPlayer2 = 0;                 // l_pl: the square of the distance to the player
    float m_playerAngle = 0;               // Pl_rot: how far it would turn to face the player
    float m_goAngle = 0, m_goDir = 0;      // Go_rot, Go_dir: the same to where it goes (the player)
    Vec3 m_catchAdjust{}, m_playerAdjust{};// Catch_pos_adj of it and of the player: how far each still closes in
    float m_catchTurn = 0, m_playerTurn = 0;   // Catch_dir of each
    Vec3 m_targetLast{};                   // the player's place last frame (Catch_at_adj)
    int m_lifeAtHold = 0;
    bool m_throwHurt = false;
    std::uint32_t m_walkStyle = 0;          // emset_no % 5: which of the walk's sequences
    re4::Hit m_hit;                        // the hit being reacted to
    int m_timer4 = 0, m_timer5 = 0;
    float m_travelScale = 1.0f;            // Dm_Blow's TmpF
};
}  // namespace re4
