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
// chainsaw; the dash (em10DashCk, Dash) and the running grab (DashCatch); a carrier's Plaga (em10ChgParasiteCk: a killing hit
// may burst its head open into em25's, re4_plaga.h: ParasiteAtk, its going out when the Ganado dies); the flash (em10DmSetWep23,
// Dm_Flash) and fire (em10DmCk's fire branch, Dm_Frame).
// Not yet: Bombhold (the hold from behind instead), the spare weapon picked up (Pickup), a weapon shot out of the hand, falls off
// ledges, the Ganado's own Plaga (pCore, em10's archive's), ladders, racks in the way, a door broken to pieces, an unbroken window
// smashed (WindowAtk: every window placed is broken), goto orders, the kick prompt, the player's damage reactions (PlSetDamage,
// his burning motion), voices.
#pragma once

#include "re4_enemy.h"
#include "re4_motion_player.h"
#include "re4_plaga.h"
#include "re4_thrown.h"
#include "re4_world.h"

#include <cstdint>
#include <vector>

namespace re4
{
class Ganado;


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


// A weapon in the Ganado's hand (em10's Wep_type and where em10WeaponSet hangs it: on a bone, moved and turned)
struct GanadoWeapon
{
    int type = 0;          // 0 none; em10's village weapons: 1 the pitchfork, 2 the hatchet, 3 the sickle, 4 the chainsaw, 5 the
                           // bucket, 7 the torch, 9 the dynamite
    int bone = 0;
    Vec3 offset{}, turn{};
};

class Ganado : public Enemy
{
public:
    // Its type (em10's types: 0 the village Ganado), hit points
    Ganado(int type, int hp, std::uint32_t setNumber) : Enemy(type, hp), m_setNumber(setNumber), m_walkStyle(setNumber % 5) {}
    // A game frame: the routine of the moment (its branch check, then its move)
    void Step(World& world, Vec3& travel) override;
    // A hit this frame: the reaction (em10DmCk); headLost when it takes the head (em10LostHead)
    void Hit(World& world, const re4::Hit& hit) override;
    bool WeaponShown() const override { return weapon.type != 0; }
    // dying, and the moves that hold its damage off: the saw in the player, the ends of the holds
    bool IgnoresHits() const override;
    // em10DmCk's fire branch: standing in a fire (an incendiary's): true when it took (not dying, 120 frames since its last)
    bool InFire(World& world);
    Ganado* AsGanado() override { return this; }
    const Ganado* AsGanado() const override { return this; }
    GanadoWeapon weapon;   // what it holds (pose: where its hand is)
    bool parasiteCarrier = false;   // em->flag 0x100000: a Plaga in it (em10ChgParasiteCk: a killing hit may bring it out)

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
    void Look(World& world);               // the distances and angles to the player the routines read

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
    bool ParasiteChange(World& world);     // em10ChgParasiteCk and em10LostHead(2): the Plaga coming out
    void GrowParasite(World& world);       // em10SetParasite (the em25 Plaga: em10SearchParasite)
    bool ParasiteAttackCheck(World& world);// em10ParasiteAtkCk
    void ParasiteGoOut(World& world);      // em10ParasiteGoOut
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
    void Flash(World& world);        // Dm_Flash
    void Burn(World& world);         // Dm_Frame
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
    void ParasiteAttack(World& world);   // ParasiteAtk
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
    int m_parasite = 0;                  // pParasite: the em25 out of its neck (the game's key: World::GrowParasite)
    int m_parasiteWait = 0, m_poisonWait = 0;   // Parasite_wait, Poison_wait
    int m_fireWait = 0;                  // Eff_timer: frames before a fire burns it again
    bool m_started = false;              // its waits set (em10's init, on its first frame)
    int m_dashWait = 0;                  // Dash_wait: frames before it may run at the player again
    int m_jumpCatchWait = 0;             // Jcatch_wait: frames before it may try the running grab again

    // the work (FREE_EM10) these routines use
    std::uint32_t m_flags = 1;             // Be_flg: 1 active, 0x10 / 0x1000000 down, 0x20 kicked, 0x100 found the player, 0x800 holding
    int m_timer = 0, m_timer2 = 0, m_timer3 = 0, m_wakeTimer = 0, m_attackWait = 0;
    int m_lunge = 0;                       // TmpU32 of Catch
    float m_tmpF = 0, m_tmpF2 = 0;
    float m_toPlayer2 = 0;                 // l_pl: the square of the distance to the player
    float m_playerAngle = 0;               // Pl_rot: how far it would turn to face the player
    float m_goAngle = 0, m_goDir = 0;      // Go_rot, Go_dir: the same to where it goes (the player)
    int m_lifeAtHold = 0;
    bool m_throwHurt = false;
    std::uint32_t m_walkStyle = 0;          // emset_no % 5: which of the walk's sequences
    re4::Hit m_hit;                        // the hit being reacted to
    int m_timer4 = 0, m_timer5 = 0;
};
}  // namespace re4
