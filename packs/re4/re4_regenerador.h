// Resident Evil 4's em36, the Regenerador (types 0 and 1) and the Iron Maiden (types 2 and 3), as RE4 plays them: its routines and the rules between them, read from the
// decomp's em36.cpp (reference only; this is our own code) and kept to its numbers. It walks and runs at the player, swings an arm
// at him (Atk), grabs and bites him (Catch, CatchHit) or stretches its arm to pull him in from range (LongCatch, LongCatchHit);
// without arms it lunges to bite (LostCatch). A heavy hit tears off the limb it lands on (em36LostParts: torso, head, either arm,
// either leg) and the stump grows back 450 frames later; without a leg it falls and crawls (D_Wait, D_Turn, D_Catch, D_CatchHit)
// until its legs grow back (RegeneFoot, Wakeup). It gains a point of life a frame. Its life is the sum of its Plagas (cObj00 weak
// points, em36WeakInit: three to five of 1000 each), and a rifle shot through the thermal scope on one kills that Plaga (1000);
// with none left the next such shot kills it.
//
// Its hits are resolved on its own parts: the game says which record was hit, and the shot's line (from the shooter, along his
// aim) is met with em36's hit capsules (YarareAdd's offsets, radii and lengths on its parts) to find the part, as RE4's hit code
// does with its own (DamageYarare).
//
// The Iron Maiden (types 2 and 3) has spines: it never runs; it stabs with them close up (SpineAtk, its 14 spine parts grown out
// three to eight times: em36SpineScaleMove) where the Regenerador grabs; its stretched grab reels the player onto them
// (SpineCatchHit: 1100 of his life); from the floor it crawls (D_Walk) and stabs (D_SpineAtk); its spines twitch out as it flinches.
//
// Not yet: the jump down from ledges and the climb over
// fences (em36JumpDownCk, em36FanceOverCk: Outbreak's rooms have no ledge or fence collision kinds); opening doors
// (em36DoorOpenCk); the partner as a target; the thermal scope's view of the weak points (the Plagas aren't drawn); its
// tentacles (cObj16) and effects on its own parts; the player's own em36 hold motions (he plays the Ganado's strangle).
#pragma once

#include "re4_enemy.h"

#include <array>

namespace re4
{
class Regenerador : public Enemy
{
public:
    Regenerador(int type, int hp) : Enemy(type, hp) {}
    void Step(World& world, Vec3& travel) override;
    // em36DmCk: a hit on it (its hit points already taken down by the game's weapon damage: em36SetDmVal's own value for a weak
    // point put in their place)
    void Hit(World& world, const re4::Hit& hit) override;
    bool IgnoresHits() const override { return m_ignoreHits > 0 || group == 3; }
    // its limb models (re4_as_enemy.py's REGEN_SETS: set 2n+1 limb n whole, 2n+2 its stump; limb 6 the body, its stump the death's)
    bool SetShown(int set) const override;
    bool Airborne() const override { return (m_flags & 0x100000) != 0; }   // sinking through the floor as it dies
    bool Hidden() const override { return m_gone; }
    Vec3 BoneScale(int bone) const override;            // its spines (em36SpineScaleMove)

    // The hit part a shot from `from` along `direction` (millimetres; a unit vector) meets first, by em36's hit capsules (the
    // nearest to the line when it meets none): its YARARE number (parts_no), or -1 for a weak point's (its index in `weak`)
    struct PartHit
    {
        int part = 0;
        int weak = -1;
    };
    PartHit PartOf(const Vec3& from, const Vec3& direction) const;
    // Which weak points it has (em36WeakInit), and each one's life
    std::array<int, 5> weakLife{};

private:
    void Set(int newRoutine, int newStep = 0, int newSub = 0) { SetIn(1, newRoutine, newStep, newSub); }
    void SetIn(int newGroup, int newRoutine, int newStep = 0, int newSub = 0)
    {
        group = newGroup;
        routine = newRoutine;
        step = newStep;
        sub = newSub;
    }
    void Init(World& world);                            // em36_R0_Init
    void WeakInit(World& world);                        // em36WeakInit
    void Route(World& world);                           // em36RouteCk
    bool Find(World& world);                            // em36FindCk
    bool AttackChoice(World& world);                    // em36AtkRtnCk
    bool RegrowCheck();                                 // em36RegeneCk
    void Regrow(World& world);                          // em36RegeneCk2
    bool LoseLimb(World& world, int part);              // em36LostParts
    void PartsSet(int limb, bool lost) { m_limbLost[limb] = lost; }   // em36PartsSet
    void Breath(World& world);                          // em36BreathSe
    void Voice(World& world, int number);               // em36VoiceSet
    bool AttackSweep(World& world, int bone);           // em36AtkCk / em36AtkCk2 (attack 0, the arm swing)
    bool CatchReach(World& world, float reach);         // em36CatchCk / em36BiteCk
    bool LongReach(World& world);                       // em36LongCatchCk
    void SetFindWait(World& world);                     // em36SetFindWait
    Vec3 PlayerAhead(World& world, float frames) const; // GetPlPos: where he will be in `frames` at his pace
    Vec3 PartWorld(int bone) const;                     // a bone's place in the room
    bool Moved();                                       // MotionMove: the end, or a loop gone round
    bool CanDash(World& world) const;                   // the dash's test after a routine (types 0/1, 5 to 10 m, voice out)
    void WalkTail(World& world);                        // em36WalkTail

    void Wait(World& world);
    void Walk(World& world);
    void Dash(World& world);
    void Turn(World& world);
    void Threat(World& world);
    void Attack(World& world);
    void Catch(World& world);
    void CatchHit(World& world);
    void LongCatch(World& world);
    void LongCatchHit(World& world);
    void LostCatch(World& world);
    void FloorWait(World& world);                       // D_Wait
    void FloorTurn(World& world);                       // D_Turn
    void FloorCatch(World& world);                      // D_Catch
    void FloorCatchHit(World& world);                   // D_CatchHit
    void Wakeup(World& world);
    void RegrowArm(World& world, bool lying);           // RegeneArm, RegeneArm2
    void RegrowFoot(World& world);                      // RegeneFoot
    void DamageNormal(World& world);                    // Dm_Normal
    void DamageBig(World& world);                       // Dm_Big
    void DamageWeak(World& world, bool lying);          // Dm_Weak, Dm_DownWeak
    void DamageDown(World& world);                      // Dm_Down
    void DamageDownJump(World& world);                  // Dm_DownJump
    void Die(World& world, int motionNumber, int sequenceNumber);   // em36DieCore
    // the Iron Maiden's
    bool Spined() const { return type >= 2; }
    void SpineAttack(World& world);                     // SpineAtk
    void SpineCatchHit(World& world);                   // SpineCatchHit
    void FloorWalk(World& world);                       // D_Walk
    void FloorSpineAttack(World& world);                // D_SpineAtk
    bool SpineSweep(World& world);                      // em36AtkCk of attack 1 (the spines: 1500 mm from its root)
    void SpineScale(World& world);                      // em36SpineScaleMove
    void Twitch(World& world, bool count);              // em36DmTwitch, em36DieTwitch
    void DamageVoice(World& world);                     // em36DmVoice

    std::uint32_t m_flags = 0;          // Em36Work::flags: 1 a way to the player, 8 in a damage routine, 0x10 a routine runs, 0x20
                                        // lying, 0x40 no damage reaction, 0x80 on the floor, 0x100 the low crawl lunge, 0x200
                                        // found the player, 0x800 nothing at its waist between it and him, 0x1000 a clear line
    std::uint32_t m_flags2 = 0;         // flags2: limbs lost (0x20 torso, 0x10 head, 1 / 2 arms, 4 / 8 legs)
    std::array<int, 7> m_limbTimer{};   // atkTimer: each limb's regrowth countdown (450)
    std::array<bool, 7> m_limbLost{};   // the models shown (em36PartsSet: the stump for a lost limb; limb 6 the death's body)
    int m_wait = 0, m_findWait = 0, m_breathWait = 0, m_voiceWait = 0, m_lostTimer = 0;
    int m_timer = 0, m_timer2 = 0, m_seTimer = 0;
    int m_dashWait = 0;                 // seWait: frames before its next dash (its voice)
    int m_hitPart = 0;                  // the part the last hit met (dmg.m_pDamageYarare's parts_no) and where it came from
    Vec3 m_hitFrom{};
    int m_ignoreHits = 0;               // dmg.m_Timer
    std::uint32_t m_voice = 0;          // sndId
    bool m_attackHit = false;           // atkHit
    bool m_started = false, m_gone = false;
    int m_hpMax = 0;
    float m_turn = 0;                   // turnAng
    Vec3 m_target{};                    // targetPos (the player: RE4's route, here straight at him)
    float m_targetAngle = 0, m_targetAngleAbs = 0;   // targetAng
    float m_toPlayer2 = 0;              // l_pl (squared, millimetres)
    Vec3 m_playerLast{}, m_playerPace{};
    Vec3 m_partOld{};                   // the swinging part's place last frame (world_old)
    std::array<float, 14> m_spine{};    // spine: each spine part's way out (0 in, 1 out)
    std::array<Vec3, 14> m_spineScale{};// their sizes this frame
    Vec3 m_rootOld{};                   // its root's place last frame (the spines' sweep)
};
}  // namespace re4
