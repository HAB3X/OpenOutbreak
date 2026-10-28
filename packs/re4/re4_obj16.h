// Resident Evil 4's cObj16 (game/obj16.cpp, object 0x16; reference only, this is our own code): a head model hung on a part of an
// enemy's body, with its own skeleton and motions, that looks at the player, bites, spits and fades once its enemy is dead (the
// Plaga heads: em3c's parasite and its tentacles here). Its enemy's brain owns it, steps it and hands its drawing to the runtime
// (Enemy::Objects).
//
// Ported: its life (growing to its scale, shrinking and fading out once its enemy is dead or its lost wait runs out), the idle
// cycle (CoreMove: the idle and wait motions, a spitting head's spit and wind-up, its bite window open while it waits), the bite
// (Atk: two bites, their hit windows on parts 0x10-0x15), the decapitation (Critical: the bite chosen by where his head is, its
// hit on part 9 killing him), the hit reaction (Damage), its neck turned toward him (obj16NeckMove), obj16AtkCk's hits (the
// knock-down on a bite, his head off on the decapitation) and its sounds (block 8 of its enemy's bank).
// Not yet: its effects (EFF_EM3C, EFF_EM10), the partner as a target, the burn tint, types other than em3c's (0xB, 0xC, 0xD).
#pragma once

#include "re4_enemy.h"
#include "re4_math.h"
#include "re4_world.h"

#include <array>
#include <cstdint>
#include <vector>

namespace re4
{
class HeadParasite
{
public:
    // A head of obj16 type `type` (em3c's: 0xB the parasite over a light armour, 0xC its tentacles, 0xD the one over a dark armour),
    // the pack's object `entry`, on part `part` of its parent placed by `place` and `turn` (RotMatrix's x, y, z) in the part's frame;
    // its 11 motions (setMotData: the decomp's numbers, 0 none) and the player's knock-down on its bite (setPlDmgMot: whether it
    // has one)
    HeadParasite(int type, int entry, int part, const Vec3& place, const Vec3& turn);
    void SetMotions(const std::array<int, 11>& motions, bool knocksDown);
    // MotSetObj16: a looping motion from frame `frame` (the tentacles' own, each a quarter loop on)
    void SetLoop(World& world, int motion, int frame);
    // A frame of it (cObj16::move): `parent` its parent part's matrix in the room (its scale in it), `owner` the enemy it belongs to
    // (its life and place), `ownerPlace` where the enemy stands this frame
    void Step(World& world, const Mat4& parent, const Enemy& owner, const Vec3& ownerPlace);
    void SetAttack(int mode);          // setAtk
    void SetCritical();                // setCritical
    void SetDamage();                  // setDamage
    void ClearLostWait();              // clearLostWait: fade out now
    bool AttackEnabled() const { return m_attackEnable; }   // ckAtkEnable: in its idle cycle
    bool AttackHit() const { return m_attackHit; }          // ckAtkHit
    bool Gone() const { return m_gone; }
    int Entry() const { return m_entry; }
    int Part() const { return m_part; }                    // the parent's part it hangs on
    // Its bones' matrices in the room as last posed (millimetres), its fade
    const std::vector<Mat4>& Bones() const { return m_room; }
    float Fade() const { return m_fade; }

private:
    void CoreMove(World& world, const Vec3& ownerPlace);
    void Attack(World& world, const Vec3& ownerPlace);
    void Critical(World& world, const Vec3& ownerPlace);
    void Damage(World& world, const Vec3& ownerPlace);
    void Pose(World& world, const Mat4& parent, const Enemy& owner, const Vec3& ownerPlace);    // obj16MatCalc
    bool AttackCheck(World& world, int kind, int part, const Enemy& owner, const Vec3& ownerPlace);   // obj16AtkCk
    std::uint16_t MoveMotion();
    void SetMotion(World& world, int number, int blend, std::uint32_t flags, int frame = 0);
    void Sound(World& world, int number, const Vec3& at);

    int m_type, m_entry, m_part;
    Vec3 m_place, m_turn;
    std::array<int, 11> m_motions{};
    bool m_knocksDown = false;
    MotionPlayer m_motion;
    bool m_hasMotion = false;
    int m_group = 1, m_routine = 0, m_step = 0, m_sub = 0;   // r_no_0..3 (routine: 0 Set, 1 CoreMove, 2 Atk, 3 Critical, 4 Damage)
    // its work (FREE_OBJ16)
    bool m_lostRuns = false;           // Be_flag bit 0
    int m_timer = 0, m_timer2 = 0;
    int m_lostWait = 150;
    float m_neck = 0;                  // Neck_dir
    int m_hitWait = 0;                 // At_hit_wait
    bool m_waitMode = false;           // Wait_mode
    int m_appear = 60;
    bool m_attackEnable = false, m_attackHit = false;
    float m_scale = 0.0f, m_scaleTo = 1.0f;
    float m_fade = 1.0f;               // invisible_factor
    bool m_gone = false;
    bool m_pendingStart = false;       // setMotData's motion to start on its first frame
    int m_checkKind = -1;              // this frame's obj16AtkCk: its kind, on its parts (-1 none)
    std::array<int, 6> m_checkParts{};
    std::vector<Mat4> m_room;          // its bones in the room
    Vec3 m_partsWorld[32]{};           // its parts' places as last posed
};
}  // namespace re4
