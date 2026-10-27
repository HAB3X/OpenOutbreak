// Resident Evil 4's em25, the Plaga out of a Ganado's neck, as RE4 plays it: its routines and the rules between them, read from
// the decomp's em25.cpp (reference only; this is our own code) and kept to its numbers. Attached to a host (Mode 1: P_Appear, P_Wait,
// the bite from the shoulders P_Atk, the poison spit P_Poison, flinching with its host) until the host dies; then it drops to the
// floor (Dm_P_GoOut) and crawls after the player (Wait, Walk, Run, Turn90), leaps at him (JumpAtk) and bites his face (Bite) until
// it dies by itself (Alive_timer, 900 frames: Die_Big) or is killed.
// It has no Outbreak record: the runtime draws it as RE4's own model (Frame, pose) and moves it.
// Not yet: the effects RE4 plays on its own parts (its sets 2, 3, 4, 0xB, 0xC: the effects find parts by an enemy's record), its
// tentacles (em25SetParasite's cObj16s), the burning (Dm_Frame: no fire volumes), the partner as a target, the
// player's own bite motion (em25's 0x2F/0x30 aren't in Outbreak's characters' banks: he plays the Ganado's strangle).
#pragma once

#include "re4_effects.h"
#include "re4_enemy.h"

namespace re4
{
class Plaga : public Enemy
{
public:
    Plaga(int type, int hp) : Enemy(type, hp) {}
    void Step(World& world, Vec3& travel) override;
    // em25DmCk: a hit on it (its hit points already taken down: the flash's 0x17 / 0x2A kills it, em25SetDmVal's 9999)
    void Hit(World& world, const re4::Hit& hit) override;

    // What its host asks (cEm25's virtuals as em10 calls them)
    bool Free() const { return m_host == nullptr && group == 1 && routine == 0; }   // ckParent and ckHide: waiting to be grown
    void SetParent(const Enemy& host, int part);    // setParent: out of the host's part (em10: its neck, 3)
    void SetAttack();                               // setAtk: the bite from the shoulders
    bool AttackHit() const { return m_attackHit; }  // ckAtkHit
    void SetPoison();                               // setPoison
    bool AttackEnabled() const { return m_attackEnable; }  // ckAtkEnable
    void SetDamage();                               // setDamage: its host was hit
    void GoOut(bool knocked);                       // setGoOut: its host dies, it leaves
    void SetDie();                                  // setDie: it dies with its host
    void HostGone();                                // its host's record gone (pEm_oya no longer alive): back to Hide
    const Enemy* Host() const { return m_host; }

    // For drawing: whether it is shown (be_flag 2), its frame in the room (em->mat: its bones' model space to the room), its fade
    // (invisible_factor), the parts' squash (Compress_y)
    bool shown = false;
    effects::Mtx Frame() const;
    float fade = 1.0f, compressY = 1.0f;
    float scale = 1.0f;
    int mode = 0;          // Mode: 1 attached to its host

private:
    void Set(int newRoutine, int newStep = 0, int newSub = 0) { SetIn(1, newRoutine, newStep, newSub); }
    void SetIn(int newGroup, int newRoutine, int newStep = 0, int newSub = 0)
    {
        group = newGroup;
        routine = newRoutine;
        step = newStep;
        sub = newSub;
    }
    effects::Mtx HostPart() const;                  // the host's part in the room
    Vec3 PartWorld(int part) const;                 // its part `part` in the room
    void OnParent(World& world);                    // em25OnParent
    void Route(World& world);                       // em25RouteCk
    bool CatchCheck(World& world);                  // em25CatchCk
    bool AttackCheck(World& world, int attack, int part);   // em25AtkCk
    void Poison(World& world);                      // em25SetPoison
    void DiesByItself();                            // Alive_timer out: Die_Big

    void Hide(World& world);
    void Birth(World& world);
    void Wait(World& world);
    void Crawl(World& world, bool run);             // Walk, Run
    void Turn90(World& world);
    void JumpAttack(World& world);
    void Bite(World& world);
    void Appear(World& world);
    void AttachedWait(World& world);                // P_Wait
    void AttachedAttack(World& world);              // P_Atk
    void AttachedPoison(World& world);              // P_Poison
    void DamageAttached(World& world);              // Dm_P_Normal
    void DropOut(World& world);                     // Dm_P_GoOut
    void DamageSmall(World& world);                 // Dm_Small
    void DamageBig(World& world);                   // Dm_Big
    void DieAttached(World& world);                 // Die_P_Normal
    void DieOnFloor(World& world, bool burst);      // Die_Normal, Die_Big

    const Enemy* m_host = nullptr;   // pEm_oya
    int m_hostPart = 0;              // oya_parts
    Vec3 m_local{};                  // pos: its place on the host's part (Mode 1)
    float m_localTurn = 0;           // ang.y on the host's part
    std::uint32_t m_flags = 0;       // Be_flg: 1 a way to the player found, 8 in a damage routine, 0x20 its host's part tilted
    int m_timer = 0, m_timer2 = 0;
    std::uint32_t m_biteSound = 0;   // TmpU32
    int m_aliveTimer = 0, m_attackWait = 0, m_breathWait = 0, m_effectWait = 0;
    bool m_attackHit = false, m_attackEnable = false, m_dead = false;   // Atk_ck, Atk_enable, Die_ck
    int m_hpMax = 1000;              // hp_max (not read from RE4's placement: its host gives it 1000 as it leaves)
    float m_toPlayer2 = 0, m_goAngle = 0;   // l_pl, Go_rot
    Vec3 m_partOld{};                // its attacking part's place last frame (world_old)
};
}  // namespace re4
