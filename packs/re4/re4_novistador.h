// Resident Evil 4's Novistador (em2d), the camouflaged insect, as RE4 plays it on the floor: its routines and the rules that move it
// between them, read from the decomp's em2d.cpp (reference only; this is our own code) and kept to its numbers. It runs against
// the shared World (re4_world.h).
//
// Ported, on the floor (sets 0 and 3, and any other set taken as 0): waiting until it finds the player (em2dFindCk: him ahead
// within 10 m, a shot fired within 25 m, another Novistador that has found him within 10 m), walking at him or keeping its
// distance (walkMode), turning, the side step, the hop back, the slash (Atk: em2d_atk_info's 500 off his life, his head lost when
// it kills), the poison spat (AtkPoison: obj08's glob, re4_thrown's), the crouch and the head bite (JumpSign, CriticalAtk: his
// life 0 and his head off), the leap (JumpAtk) and what it catches him with (on his face: JumpAtkHit, 500 a bite while he mashes,
// thrown off at over 30 presses, else bitten again and killed at 1; or knocked down: JumpKickHit, 300), lying on its back and
// getting up; em2dDmCk's reactions by weapon (Dm_Normal, Dm_Blow, Dm_Down, Dm_Jump: dmgTotal over 199 for the light ones) and its
// deaths (Die_Normal, Die_Down, then Die_Lost: its item dropped, sinking, fading); its camouflage (em2dCamouflageMove): faded
// in while it walks the floor, gone but for a glimpse now and then (revealTimer's 20 frames), out of it while it attacks, is
// poisoned or once the player is dead.
// The camouflage drawn: Outbreak draws a character whole or not at all, so the body is hidden while RE4's model colour would be
// under a quarter (its 32 while stalking; a glimpse brings it toward 128), not as RE4's refracting shimmer.
// Stand-ins where the World has no answer yet: RE4's route finding (RouteCkToPos: straight at the player), the player aiming at
// it (em2dLockCk: never), on the screen (em2dScreenInCk: always), the head part hit (the zombie's head sphere: part 6).
// The flyer (type 4's winged body, placed with set 1): hovering, flying at him or off, up and down, turning, the slash from the
// air, the dive that lands on his face (A_CatchHit: JumpAtkHit's bite, flying off after) or knocks him down, taking off from and
// landing on the floor (ToAir, ToGround), shot down in one hit as RE4 has it (x18 or x25 in the air: Dm_Air, Die_Air); no
// camouflage. Its ceiling (Em2dGetCeiling) is 20 m up, RE4's answer with nothing over it.
// Walls and ceilings (World::SceneryHit: the walls file, the ground file and the room's ceilings, re4_ceilings): up a wall it
// meets (Walk, SideStep, em2dWallWalkCk), up to the ceiling (ToCeiling; DownJump from its back), over a low wall (WallOver),
// walking them with its body turned to the surface (em2dSetWallMatrix2: BodyTurn), the slash and the spit from them, turning
// round, dropping off (W_Fall) onto him (his face or knocked down), hanging from the ceiling (set 2: C_Wait, C_Fall), shot
// off them (Dm_Wall, Dm_Ceiling, Die_Wall, Die_Ceiling).
// Not yet: JumpDown (em2dJumpDownCk finds ledges by the collision's attribute bits, which Outbreak's files don't carry), the nest
// (set 4's R213NestWait), the kick that throws it off his face (em2dActEvtSetKick's action button and
// JumpAtkCounter: no action button in the World), the melted head (em2dPlHeadMelt's skull), its effects and eye glow, the catch
// cameras, the nest (R213NestWait), doors (em2dDoorOpenCk), fire's damage, the room's return points (EMI 0xC, 0x10).
#pragma once

#include "re4_enemy.h"
#include "re4_math.h"
#include "re4_world.h"

#include <cstdint>

namespace re4
{
class Novistador : public Enemy
{
public:
    // Its type (em2d's 0-3 walk, 4 flies), hit points, its set number (emset_no)
    Novistador(int type, int hp, std::uint32_t setNumber) : Enemy(type, hp), m_setNumber(setNumber) {}
    // A game frame (cEm2d::move): the waits counted down, its look at the player, the routine of the moment, its camouflage
    void Step(World& world, Vec3& travel) override;
    // A hit this frame (em2dDmCk): its damage (the head's x1.25, a rifle's head shot a kill), the reaction by weapon and where it is
    void Hit(World& world, const re4::Hit& hit) override;
    bool IgnoresHits() const override { return m_noHits || (group == 3 && routine == RLost); }
    // leaping, thrown off, falling, or sinking dead (the game would put it back on the floor)
    bool Airborne() const override { return m_airborne; }
    int HitSpheres() const override { return 2; }
    bool Hidden() const override { return m_alpha < VisibleAlpha || m_gone; }
    // on a wall or a ceiling: its body turned as its frame is
    bool BodyTurn(Mat4& turn) const override;
    // cEm2d::move's collision by mode: walking a wall or a ceiling (0x20) none (no scenario check), falling or hanging (0xC0) 210 mm
    float WallRadius() const override { return (m_flags & 0x20) ? 0.0f : (m_flags & 0xC0) ? 210.0f : -1.0f; }

    // em2d's routines (r_no_1 of group 1, its moves; of group 2 being hit; of group 3 dying)
    enum Routine
    {
        RWait = 1, RWalk = 2, RTurn = 3, RSideStep = 4, RBackJump = 5, RAttack = 6, RPoison = 7, RCritical = 8, RJumpSign = 9,
        RJumpAttack = 0xA, RJumpAttackHit = 0xB, RJumpKickHit = 0xC, RWakeupWait = 0xE, RWakeup = 0xF,
        RDownJump = 0x10, RToCeiling = 0x11, RWallOver = 0x13, RWWait = 0x14, RWWalk = 0x15, RWAttack = 0x16, RWPoison = 0x17,
        RWTurn = 0x18, RWFall = 0x19, RCWait = 0x27, RCFall = 0x28, RWWalkTest = 0x29,
        RToAir = 0x1A, RToGround = 0x1B, RAWait = 0x1C, RAWalk = 0x1D, RABack = 0x1E, RAStep = 0x1F, RAUp = 0x20, RADown = 0x21,
        RATurn = 0x22, RAAttack = 0x23, RACatch = 0x24, RACatchKick = 0x25, RACatchHit = 0x26,
        RNormal = 0, RBlow = 1, RDown = 2, RJump = 3, RWall = 4, RAir = 5, RCeiling = 6,       // group 2
        RLost = 0, RDieNormal = 1, RDieDown = 2, RDieWall = 3, RDieAir = 4, RDieCeiling = 5    // group 3
    };

private:
    static constexpr int VisibleAlpha = 64;  // its model colour's alpha (0-255) under which it isn't drawn
    void Set(int newRoutine, int newStep = 0, int newSub = 0) { SetIn(1, newRoutine, newStep, newSub); }
    void SetIn(int newGroup, int newRoutine, int newStep = 0, int newSub = 0)
    {
        group = newGroup;
        routine = newRoutine;
        step = newStep;
        sub = newSub;
    }
    void Start(World& world);                // em2d_R0_Init's em2dInitRtnSet
    Vec3 PartPlace(int bone) const;          // a bone's place in the room as last posed
    void Look(World& world);                 // em2dRouteCk
    bool Find(World& world);                 // em2dFindCk
    bool Seen(World& world) const;           // its root to his head clear (flag 1)
    bool Caught(World& world) const;         // em2dCatchCk
    void AttackCheck(World& world, int kind, int part);   // em2dAtkCk
    void Spit(World& world);                 // em2dSetPoison
    void TurnTo(const Vec3& to, float step); // em2dTurnTo
    void SetAttackWait(World& world, int a, int b, int c, int d, int e);   // em2dSetAtkWait
    void Camouflage(World& world);           // em2dCamouflageMove
    void Footsteps(World& world);            // em2dFootSeMove
    void Fall(World& world, int land, int landSequence, int next);   // EM2D_DM_FALL / EM2D_DIE_FALL
    void Landed(World& world);               // em2dSetdLandingEff's sound

    void Wait(World& world);
    void Walk(World& world);
    void Turn(World& world);
    void SideStep(World& world);
    void BackJump(World& world);
    void Attack(World& world);
    void Poison(World& world);
    void Critical(World& world);
    void JumpSign(World& world);
    void JumpAttack(World& world);
    void JumpAttackHit(World& world);
    void JumpKickHit(World& world);
    void WakeupWait(World& world);
    void Wakeup(World& world);
    void DmNormal(World& world);
    void DmBlow(World& world);
    void DmDown(World& world);
    void DmJump(World& world);
    void DieNormal(World& world);            // Die_Normal and Die_Down
    void Lost(World& world);                 // Die_Lost
    // the flyer's
    float Ceiling(World& world) const;       // Em2dGetCeiling
    bool ToAirCheck(World& world);           // em2dToAirCk
    bool ToGroundCheck(World& world);        // em2dToGround
    bool Stays(World& world) const;          // em2dStayCk
    bool AirCaught(World& world) const;      // em2dAirCatchCk
    void KeepOverFloor(World& world);
    std::uint16_t Fly(World& world, float speed, float turn);   // EM2D_AIR_MOVE
    void AirNext(World& world);              // em2dAirNextRtnSet
    void ToAir(World& world);
    void ToGround(World& world);
    void AWait(World& world);
    void AFly(World& world);                 // A_Walk, A_Back, A_Step
    void AUpDown(World& world);              // A_Up, A_Down
    void ATurn(World& world);
    void AAttack(World& world);
    void ACatch(World& world);
    void ACatchKick(World& world);
    void DmAir(World& world);
    void DieAir(World& world);
    // walls and ceilings
    struct Frame                             // its model's axes in the room (em->mat's turn)
    {
        Vec3 x{1.0f, 0.0f, 0.0f}, y{0.0f, 1.0f, 0.0f}, z{0.0f, 0.0f, 1.0f};
    };
    Vec3 Apply(const Vec3& v) const;         // a vector of its frame in the room's
    Vec3 Local(const Vec3& at) const;        // a place of the room in its frame (about its place)
    static float Dot(const Vec3& a, const Vec3& b);
    static Vec3 Normalized(const Vec3& v);
    void TurnFrameLocal(int axis, float angle);   // PSMTXConcat(mat, Rot(axis))
    void TiltTo(const Vec3& normal, float rate);
    void SetWallMatrix(World& world);        // em2dSetWallMatrix
    bool SetWallMatrix2(World& world, float rate);   // em2dSetWallMatrix2
    void SetFallMatrix();                    // em2dSetFallMatrix
    std::uint16_t SurfaceMove();             // MotionMove along its own frame
    float PlayerDir(const Vec3& at) const;   // em2dGetPlDir
    bool WallWalkCheck(World& world);        // em2dWallWalkCk
    bool WallFallCheck(World& world) const;  // em2dWallFallCk
    bool FallCheck(World& world);            // em2dFallCk
    bool ToCeilingCheck(World& world);       // em2dToCeilingCk
    bool DownJumpCheck(World& world);        // em2dDownJumpCk
    bool WallOverCheck(World& world);        // em2dWallOverCk
    bool FallCaught(World& world) const;     // em2dFallCatchCk
    void LeaveSurface();
    void UpOnto(World& world, int motionNumber, int sequence, bool flipX);   // DownJump, ToCeiling
    void WallOver(World& world);
    void WWait(World& world);
    void WWalk(World& world);
    void WAttack(World& world);
    void WPoison(World& world);
    void WTurn(World& world);
    void WallFall(World& world, int next);   // EM2D_WALL_FALL
    void WFall(World& world);
    void CWait(World& world);
    void CFall(World& world);
    void WWalkTest(World& world);
    void DownFall(World& world, int next);   // EM2D_DM_FALL / EM2D_DIE_FALL off a surface
    void DmWall(World& world);               // Dm_Wall and Die_Wall
    void DmCeiling(World& world);
    void DieCeiling(World& world);

    std::uint32_t m_setNumber = 0;
    std::uint32_t m_frames = 0;              // its frames (as pG->Frame_cnt for the look once in 4)
    bool m_started = false;
    int m_life = 0;                          // its own life as its last frame left it (em2dDmCk's damage, not the game's)
    bool m_noHits = false;                   // dmg.m_Timer held (on his face, caught)
    bool m_airborne = false;
    bool m_gone = false;                     // Die_Lost faded out (invisible_factor 0)
    float m_visible = 1.0f;                  // invisible_factor
    // its work (Em2dWork)
    std::uint32_t m_flags = 0;               // 1 he's in sight, 8 hit or dying, 0x10 leaping, 0x100 a floor routine (camouflaged),
                                             // 0x200 he's found, 0x400 down (the motion's key 0x80), 0x2000 walked 450 frames,
                                             // 0x4000 on its back, 0x8000 going home, 0x10000 attacking, 0x20000 lying,
                                             // 0x200000 over the floor
    int m_timer = 0, m_timer8 = 0;
    int m_walkMode = 0;                      // walkMode: 0 at him, 1 / 2 keeping its distance (poison / the head bite)
    float m_turnAngle = 0;                   // turnAng (Die_Normal's fall speed too)
    float m_routeAngle = 0, m_routeAngleAbs = 0;   // routeAng
    float m_targetAngle = 0, m_targetAngleAbs = 0; // targetAng
    float m_toPlayer2 = 0;                   // l_pl: the square of the distance to him
    float m_homeDistance = 0;                // homeDist
    Vec3 m_routePlace{}, m_targetPlace{}, m_home{};
    Vec3 m_speed{};                          // spd
    int m_revealTimer = 0, m_humTimer = 0;   // revealTimer, humTimer (the glimpse's wait)
    int m_poisonTimer = 0;                   // poisonTimer: frames out of its camouflage (poisoned, flinching)
    int m_attackWait = 0, m_jumpWait = 0, m_poisonWait = 0, m_attackCount = 0, m_wakeWait = 0;
    int m_damageTotal = 0;                   // dmgTotal
    bool m_attackHit = false;                // atkHit
    std::uint32_t m_poisonSound = 0;         // sndId
    int m_blend = 0, m_refract = 0xFF, m_alpha = 0xFF;   // blendRatio, Refract_ratio, the model colour's alpha
    Vec3 m_parts[0x10]{}, m_partsLast[0x10]{};   // its parts' places (world, world_old) for its attacks
    bool m_partsKnown = false;
    int m_humWait = 0;                       // humSeWait
    int m_stuck = 0;                         // stuckCnt: frames it moved under half of what it meant to
    Vec3 m_placeLast{}, m_travelLast{};
    Vec3 m_playerPast[2]{};                  // his place the last two frames (GetPlPos's world_old2)
    float m_jumpAngle = 0;                   // jumpAng: the flight's turn off its facing
    float m_hoverPhase[3]{}, m_hoverSpeed[3]{};   // hoverPhase, hoverSpd: A_Wait's sway
    Frame m_frame;                           // em->mat's turn
    bool m_surface = false, m_surfaceLast = false;  // a routine kept its matrix this frame, the frame before
    Vec3 m_wallNormal{0.0f, 1.0f, 0.0f};     // wallNrm: the surface it stands on
    Vec3 m_wallTarget{};                     // wallTarget: where it climbed (W_Walk turns to it)
    float m_plDir = 0;                       // plDir: the way to his head about its own up
    re4::Hit m_hit;                          // the hit being reacted to
    bool m_near = false;                     // that hit from within 6 m
};
}  // namespace re4
