// Resident Evil 4's Ganado (em10) as RE4 plays it: its routines and the rules that move it between them, read from the decomp's
// em10.cpp (reference only; this is our own code) and kept to its numbers. It runs against a World, the game it is put in, which
// gives it the player and the room and carries out what it does to the player.
//
// So far: waiting, finding the player, walking at him (turning by RE4's rate), turning round, the grab (the lunge picked by
// where the player is, the catch frame, the box he must be in) and its two holds: the strangle from the front (his life
// drained, the button mash, the throw down or the kick off) and the hold from behind (when others are near), getting up
// after being kicked down; and being hit (em10DmCk and the reactions by weapon class: the flinch by where it's hit, the
// head hit, blown off its feet, a twitch on the floor, knocked to its knees) and dying (collapsing, dying where it lies, the
// head lost to a killing head shot); doors and windows on its way (em10DoorOpenCk: a closed door in front opened, or bashed
// open with the player near; em10WindowCk: a broken window climbed through, or jumped down from when the floor beyond is low);
// the village's weapons in hand (em10AtkRtnCk's checks: AxeAtk, the swing of a hatchet, sickle or bucket; SukiAtk, the
// pitchfork's thrust; TorchFrame, the torch's flame setting the player on fire; their hit spheres, damage and the room's shared
// attack waits), the throws (ThrowAxe: a hatchet, sickle or bucket thrown at the player; BombIgnition and ThrowBomb: the
// dynamite lit and thrown, re4_thrown.h, or going off in its hand), the weapon dropped when it's knocked down or dies, the
// chainsaw; the dash (em10DashCk, Dash) and the running grab (DashCatch).
// Not yet: Bombhold (the hold from behind instead), the spare weapon picked up (Pickup), a weapon
// shot out of the hand, falls off ledges, the parasite, ladders, racks in the way, a door broken to pieces, an unbroken window
// smashed (WindowAtk: every window placed is broken), goto orders, the kick prompt, the player's damage reactions (PlSetDamage,
// his burning motion), voices.
#pragma once

#include "re4_motion_player.h"
#include "re4_thrown.h"

#include <cstdint>
#include <vector>

namespace re4
{
class Ganado;

// An RE4 door as em10 sees one (cEmDoor): its hinge (pos; the leaf runs from it along the closed door's -x), the closed door's
// facing (base_dir), and whether it can be opened (ckOpen 0) or stands open (opening, or open)
struct GanadoDoor
{
    int object = 0;        // the World's handle
    Vec3 hinge{};
    float facing = 0;
    bool closed = true;
};

// An RE4 window (cEmWindow): its place (the sill's middle), its facing (+z), and whether an enemy can go through it (ChkWindow's
// status bit 0: broken)
struct GanadoWindow
{
    int object = 0;
    Vec3 middle{};
    float facing = 0;
    bool passable = true;
};

// em10DoorOpenCk's test of a door: whether a Ganado at `place` facing `facing` stands at it (within 2500 mm of its hinge, facing
// within 45 degrees of its axis either way, within 800 mm in front of it on the side it faces, across its leaf, within 500 mm
// of its height)
bool DoorAhead(const Vec3& place, float facing, const GanadoDoor& door);
// em10AtkDoorCk's: whether a door being bashed still stands before the Ganado (within 2000 mm, its near half within 45 degrees
// of its facing and the Ganado within 800 mm of it, across its half width + 300 mm, not open)
bool DoorStillBefore(const Vec3& place, float facing, const GanadoDoor& door);
// em10SetDamageDoor's: whether the blow lands on the door (within 2000 mm; the leaf's middle or either half's middle in the box
// 1500 mm ahead of the Ganado, 500 mm to each side, 500 mm up or down)
bool DoorInBlow(const Vec3& place, float facing, const GanadoDoor& door);
// em10WindowCk2's ChkWindow: whether the point 1000 mm ahead of a Ganado at `place` facing `facing` (400 mm up) is in the
// window's field (500 mm across either way of its middle, 1000 mm out either side) on the other side of it from the Ganado;
// `across` is then the facing that goes through it (the window's facing, or its back)
bool WindowAhead(const Vec3& place, float facing, const GanadoWindow& window, float& across);

// The player as an RE4 attack meets him: Outbreak's characters have no RE4 hit parts, so his body is taken as an upright capsule
// from 200 to 1700 mm over his feet, 250 mm round
constexpr float PlayerBodyLow = 200.0f, PlayerBodyHigh = 1700.0f, PlayerBodyRadius = 250.0f;
// EmAtkHitCk2's emSphereAtCk: whether a sphere of `radius` swept from `from` to `to` meets the player standing at `player`
bool PlayerInSweep(const Vec3& from, const Vec3& to, float radius, const Vec3& player);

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
    // how many other Ganados, alive, stand within `distance` of the player (em10DashCk's count)
    virtual int OtherGanadosNearPlayer(const Ganado& self, float distance) = 0;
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
    // The room's RE4 doors and windows: up to `most` into `out`, how many
    virtual int Doors(GanadoDoor* out, int most) = 0;
    virtual int Windows(GanadoWindow* out, int most) = 0;
    // cEmDoor::setOpen from the Ganado at `from` (kicked or bashed open away from it, with its sound) and setShock (rattled
    // shut, with its sound); nothing for a door that isn't closed
    virtual void OpenDoor(int object, const Vec3& from) = 0;
    virtual void ShockDoor(int object, const Vec3& from) = 0;
    // SatMgr.getFloor: the floor's height under `at`, the highest at most 600 mm over it; false for none
    virtual bool FloorHeight(const Vec3& at, float& height) = 0;
    // em10DootAtkCk: another Ganado is bashing a door or a window (one at a time)
    virtual bool OtherGanadoBashing(const Ganado& self) = 0;
    // The Ganado is climbing through (or jumping down from) the window this frame: RE4 lets it by the window's own collision
    virtual void ThroughWindow(int object) = 0;
    // The room's Ganados' shared waits (em10's ctrl12 timers, counted down a frame each): while one runs, none of them starts
    // that kind of attack. Ctrl12Set sets one (over what is left), Ctrl12Ck reads it
    enum class GroupWait
    {
        Attack,    // CTRL12_ID_EM10_ATK
        Throw,     // CTRL12_ID_EM10_THROW
        NotNear,   // CTRL12_ID_EM10_NOT_NEAR
        Count
    };
    virtual int GroupWaitLeft(GroupWait wait) = 0;
    virtual void SetGroupWait(GroupWait wait, int frames) = 0;
    // EstSet of the Ganado's effects (EFF_EM10): set `set` at a place, or on the Ganado's or the player's own parts
    virtual void Effect(int set, const Vec3& at) = 0;
    virtual void EffectOn(int set, bool onPlayer) = 0;
    // A weapon out of the Ganado's hand (thrown, dropped: re4_thrown.h), for the game to move and draw from now on
    virtual void Release(const Thrown& thrown) = 0;
    // A blast at `at` (PlWepHitCheck2 of the grenade's 0x13, 2000 mm against enemies) on the room's Ganados; the player's side is
    // BombHitsPlayer's
    virtual void Blast(const Vec3& at) = 0;
};

// LifeDownSet2 on the player: `power` by RE4's rank (x0.1 a rank over 0.5) off his life; left 1 when it would kill him if
// `spare` (its flag 1), as also for one blow in four while he has more than 300 (every one at rank 2 and under)
void LifeDown(World& world, int power, bool spare);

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
    int type = 0;          // 0 none; em10's village weapons: 1 the pitchfork, 2 the hatchet, 3 the sickle, 4 the chainsaw, 5 the
                           // bucket, 7 the torch, 9 the dynamite
    int bone = 0;
    Vec3 offset{}, turn{};
};

class Ganado
{
public:
    // Its type (em10's types: 0 the village Ganado), hit points
    Ganado(int type, int hp, std::uint32_t setNumber) : type(type), hp(hp), m_setNumber(setNumber), m_walkStyle(setNumber % 5) {}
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
    bool AttackCheck(World& world);        // em10AtkRtnCk: the attacks in em10's order, the first that starts
    bool AxeAttackCheck(World& world);     // em10AxeAtkCk
    bool SukiAttackCheck(World& world);    // em10SukiAtkCk (EM10_WEP_ATK_CK)
    bool CatchStartCheck(World& world);    // em10CatchPLRtnCk
    bool PlayerRunsAt(World& world);       // em10PlRunCk
    void AttackLocks(World& world);        // the shared waits an attack started sets (its check's Ctrl12Set)
    bool AttackHit(World& world, const Vec3& at, const Vec3& from, int attack);   // em10AtkCk
    bool ThrowAxeCheck(World& world);      // em10ThrowAxeCk
    bool ThrowBombCheck(World& world);     // em10ThrowBombCk
    bool IgnitionCheck(World& world);      // em10IgnitionCk's dynamite
    bool DashCheck(World& world);          // em10DashCk
    bool PlayerLooksAt(World& world, float limit);   // the player facing it within `limit` (Muku of his facing to it)
    void WeaponFall(World& world);         // cEm10::setWeaponFall
    void FuseBurns(World& world);          // cEm10::move's lit dynamite in hand (Fire_timer)
    effects::Mtx WeaponMatrix() const;     // the weapon in hand's frame in the room (its cEmWep mat)
    void AttackEnd(World& world);          // the end of a weapon swing: its wait, then the walk
    int WaitMotion() const;                // em10SetWaitMotion's idle for what it holds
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
    void AxeAttack(World& world);    // AxeAtk
    void SukiAttack(World& world);   // SukiAtk
    void TorchFrame(World& world);   // TorchFrame
    void ThrowAxe(World& world);     // ThrowAxe
    void ThrowBomb(World& world);    // ThrowBomb
    void BombIgnition(World& world); // BombIgnition
    void Dash(World& world);         // Dash
    void DashCatch(World& world);    // DashCatch
    void SawStart(World& world);     // C_SawStart
    void SawAttack(World& world, bool critical);   // C_SawAtk / C_SawCriAtk
    void SawHit(World& world);       // C_SawHit
    void SawCriticalHit(World& world);   // C_SawCriHit
    bool SawAttackCheck(World& world);   // em10CsawAtkCk
    bool SawHitCheck(World& world);      // em10CsawHitCk
    Vec3 WeaponPoint(float z) const;     // the point (0, 0, z) of the weapon in its hand, in the room (its cEmWep mat)
    bool WeaponPosed() const;            // a weapon in hand and its hand posed
    void Blocked();                      // cEm10::move's HoseiCnt: how long the walls have held it back
    bool DoorOpenCheck(World& world, bool kick);   // em10DoorOpenCk
    bool WindowCheck(World& world);      // em10WindowCk
    void DamageDoor(World& world, int kind);   // em10SetDamageDoor: 0 a shock, 1 opened, 2 broken (opened: no break here)
    bool AnyDoorStillBefore(World& world);     // em10AtkDoorCk
    void DoorAttack(World& world);       // DoorAtk
    void ClimbOver(World& world);        // ClimbOver
    void JumpDown(World& world);         // JumpDown
    void Land(World& world, float floor);// EM10_JUMP_DOWN_LAND
    int m_blocked = 0;                   // HoseiCnt
    Vec3 m_placeLast{}, m_travelLast{};  // where it was and how far it meant to go last frame
    Vec3 m_target{};                     // Target_pos: where a climb or a jump starts from, then what's left of the way
    int m_window = -1;                   // the window it's climbing through or jumping down from (the World's handle)
    Vec3 m_fall{};                       // Spd: the fall's speed
    int m_sawGuard = 0;
    std::uint32_t m_sawSound = 0;        // Seid_csaw: the saw's own sound playing
    bool m_headSound = false;                  // Csaw_regist: hits a chainsaw Ganado shrugs off before it flinches
    bool m_attackHit = false;            // Atk_ck: this swing has hit
    int m_burn = 0;                      // plemDmFrame's m_Work0: the frames of the player's burning left
    int m_fuse = 0;                      // Fire_timer: the dynamite in hand lit (9999 until it's about to be thrown, then frames)
    int m_fuseTicks = 0;                 // Bomb_se_wait
    std::uint32_t m_frames = 0;          // its frames (as pG->Frame_cnt for the throws' checks, once in 16)
    std::uint32_t m_setNumber = 0;       // emset_no
    bool m_started = false;              // its waits set (em10's init, on its first frame)
    int m_dashWait = 0;                  // Dash_wait: frames before it may run at the player again
    int m_jumpCatchWait = 0;             // Jcatch_wait: frames before it may try the running grab again
    bool m_looped = false;               // the looping motion went round this frame (MotionMove's end for a loop)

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
