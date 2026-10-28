// Resident Evil 4's Novistador (re4_novistador.h)
#include "re4_novistador.h"

#include "re4_thrown.h"

#include <algorithm>
#include <cmath>

namespace re4
{
namespace
{
// em2d's archive (the decomp's arc/em2d.h numbers, as the pack's motions are named)
constexpr int MotionWait = 0x0F, MotionWalk = 0x12, MotionWalkFast = 0x14, MotionSideStep = 0x16, MotionBackJump = 0x18,
              MotionTurn = 0x1A, MotionCritical = 0x1E, MotionPoison = 0x20, MotionAttack = 0x22, MotionBlowFront = 0x24,
              MotionBlowBack = 0x26, MotionDmFront = 0x28, MotionDmBack = 0x2A, MotionWakeBack = 0x2C, MotionDieDownBack = 0x2E,
              MotionDmDownBack = 0x30, MotionDieNormal = 0x32, MotionJumpSign = 0x34, MotionLeap = 0x36, MotionFaceGrab = 0x3B,
              MotionFaceBite = 0x3D, MotionThrownOff = 0x3F, MotionWake = 0x42, MotionCrouch = 0x46, MotionLand = 0x4F,
              MotionDmSide = 0x51, MotionFallBack = 0x53, MotionLandBack = 0x55, MotionDmDown = 0x57,
              MotionDieDown = 0x59, MotionHover = 0x5D, MotionClimb = 0x48, MotionWallAttackHigh = 0x1C,
              MotionWallAttackLow = 0x78, MotionWallFall = 0x4B, MotionWallFallLoop = 0x50, MotionWallFallLoop2 = 0x4E, MotionHang = 0x47,
              MotionCeilingFall = 0x4D, MotionDmCeiling = 0x52, MotionFallBack2 = 0x54, MotionToCeiling = 0x6F, MotionDownJump = 0x5B, MotionKnock = 0x65, MotionFly = 0x67, MotionABack = 0x68,
              MotionAStep = 0x69, MotionAUp = 0x6A, MotionADown = 0x6B, MotionATurn = 0x6C,
              MotionDmAirFront = 0x72, MotionDmAirBack = 0x73, MotionAAttack = 0x76;
constexpr int SeqWait = 0x10, SeqWalk = 0x13, SeqWalkFast = 0x15, SeqSideStep = 0x17, SeqBackJump = 0x19, SeqTurn = 0x1B,
              SeqCritical = 0x1F, SeqPoison = 0x21, SeqAttack = 0x23, SeqBlowFront = 0x25, SeqBlowBack = 0x27, SeqDmFront = 0x29,
              SeqDmBack = 0x2B, SeqWakeBack = 0x2D, SeqDieDownBack = 0x2F, SeqDmDownBack = 0x31, SeqDieNormal = 0x33,
              SeqJumpSign = 0x35, SeqLeap = 0x37, SeqFaceGrab = 0x3C, SeqFaceBite = 0x3E, SeqWake = 0x43, SeqLandBack = 0x56,
              SeqDmDown = 0x58, SeqDieDown = 0x5A, SeqClimb = 0x49, SeqWallAttackHigh = 0x1D, SeqWallAttackLow = 0x79,
              SeqWallFall = 0x4C, SeqToCeiling = 0x70, SeqDownJump = 0x5C, SeqDropDown = 0x39, SeqLanding = 0x3A,
              SeqAAttack = 0x77;
// its sounds (block 8, em2d.snd): its steps, the landing, falling on its back, a hit, a jump, its death, a blow landing, the
// flinch, the poison drawn up and spat, the grab, the corpse
constexpr int SoundStep[2] = {2, 3};
constexpr int SoundLand = 4, SoundHit = 6, SoundDie = 9, SoundBite = 0xD, SoundGone = 0xE, SoundFlinch = 0xF, SoundPoison = 0x16,
              SoundSpit = 0x17, SoundGrab = 0x1C, SoundDive = 0x23, SoundHum = 0x32;
// em2d_atk_info: the slash's sphere and power (kind 0), the head bite's (kind 2)
constexpr float AttackRadius = 500.0f;
constexpr int AttackPower = 500, CriticalPower = 9999;
constexpr int Head = 6;                  // the head's part (YarareInit's 6)
constexpr int Mouth = 5, Root = 0;       // getPartsPtr(5): the poison's; getPartsPtr(0)
constexpr int SixMetres2 = 36000000;
// Guard_r: the placement list's guard radius, RE4's list editor's default 10 (x 1000)
constexpr float GuardRadius = 10000.0f;
constexpr float Deg60 = 1.04719758f, Deg120 = 2.09439516f, Deg45 = 0.785398185f, Deg110 = 1.91986215f;
}  // namespace

Vec3 Novistador::PartPlace(int bone) const
{
    if (pose.size() <= static_cast<size_t>(bone))
        return place;
    const Mat4& m = pose[static_cast<size_t>(bone)];
    return Plus(place, Apply({m[0][3], m[1][3], m[2][3]}));
}

bool Novistador::Seen(World& world) const
{
    // em2dRouteCk: nothing between its root and his head (EatMgr from part 0 to 1500 mm over his feet)
    Vec3 b = world.PlayerPlace();
    b[1] += 1500.0f;
    return world.LineClear(PartPlace(Root), b);
}

void Novistador::TurnTo(const Vec3& to, float step)
{
    facing = Limit(facing + Muku(to, facing, step));
}

void Novistador::SetAttackWait(World& world, int a, int b, int c, int d, int e)
{
    int level = world.GameLevel();
    m_attackWait = level == 10 ? e : level > 6 ? d : level > 3 ? c : level > 1 ? b : a;
}

void Novistador::Start(World& world)
{
    // em2dInitRtnSet: its waits, the glimpse's first wait, home where it starts; set 3 walking at him already, any other on the
    // floor waiting (set 0's, crouched: r_no_3 1)
    m_started = true;
    m_life = hp;
    m_humTimer = static_cast<int>(Rnd(world.Random()) % 90) + 90;
    m_home = place;
    m_routePlace = m_targetPlace = world.PlayerPlace();
    m_playerPast[0] = m_playerPast[1] = world.PlayerPlace();
    if (set == 1)
    {
        // the flyer's start (its wings: type 4): hovering
        m_flags |= 0x840;
        m_speed = {};
        Set(RAWait);
        SetMotion(world, MotionHover, NoSequence, 0, Looping);
        return;
    }
    if (set == 2)
    {
        // hanging from the ceiling found over it (500 mm under its place to 2 m over); home on the floor under it
        m_flags |= 0x80;
        Vec3 at, normal;
        if (world.SceneryHit(Minus(place, {0.0f, 500.0f, 0.0f}), Plus(place, {0.0f, 2000.0f, 0.0f}), at, normal))
            m_travel[1] = at[1] - place[1];
        float floor;
        if (world.FloorHeight(place, floor))
            m_home[1] = floor;
        Set(RCWait);
        SetMotion(world, MotionHang, NoSequence, 0, Looping);
        return;
    }
    if (set == 3)
    {
        m_flags |= 0x200;
        Set(RWalk);
    }
    else if (set == 5)
    {
        // RE4's wall walk test: on along whatever surface it meets, for good
        m_wallNormal = {0.0f, 1.0f, 0.0f};
        Set(RWWalkTest);
        SetMotion(world, MotionClimb, SeqClimb, 0, Looping);
        return;
    }
    else
        Set(RWait, 0, 1);
    SetMotion(world, MotionCrouch, NoSequence, 0, Looping);
    Move();
}

void Novistador::Look(World& world)
{
    // em2dRouteCk, once in 4 frames (its set number's): the way to him (straight: RE4's route finding isn't here), him in sight,
    // his distance; the target him, or home while it goes back (over the guard radius + 10 m from home, until within it)
    if (hp <= 0 || (set == 1 ? m_frames % 10 != m_setNumber % 10 : (m_frames & 3) != (m_setNumber & 3)))
        return;
    Vec3 player = world.PlayerPlace();
    m_routePlace = player;
    if (m_flags & 0x800)
    {
        // GetPlPos(10): where he'll be, his last two frames' way ten times on
        for (int k : {0, 2})
            m_routePlace[k] += (player[k] - m_playerPast[1][k]) * 10.0f;
    }
    m_routeAngle = Muku(m_routePlace, facing, Pi);
    m_plDir = PlayerDir(Plus(player, {0.0f, 1800.0f, 0.0f}));
    m_routeAngleAbs = std::fabs(m_routeAngle);
    m_flags &= ~1u;
    if (Seen(world))
        m_flags |= 1;
    float hx = m_home[0] - player[0], hz = m_home[2] - player[2];
    m_homeDistance = std::sqrt(hx * hx + hz * hz);
    m_targetPlace = m_routePlace;
    m_targetAngle = m_routeAngle;
    m_targetAngleAbs = m_routeAngleAbs;
    if (m_flags & 0x8000)
    {
        if (m_homeDistance < GuardRadius)
            m_flags &= ~0x8000u;
    }
    else if (m_homeDistance > GuardRadius + 10000.0f)
        m_flags |= 0x8000;
    if (m_flags & 0x8000)
    {
        m_targetPlace = m_home;
        m_targetAngle = Muku(m_home, facing, Pi);
        m_targetAngleAbs = std::fabs(m_targetAngle);
    }
}

bool Novistador::Find(World& world)
{
    // em2dFindCk: him ahead (60 degrees) within 10 m, or within 3 m, or a shot of his within 25 m, or it hit, or another
    // Novistador that has found him within 10 m (em2dSomebodyFindCk)
    if (m_flags & 0x200)
        return false;
    bool found = (m_routeAngleAbs < Deg60 && m_toPlayer2 < 100000000.0f) || m_toPlayer2 < 9000000.0f ||
                 (world.PlayerFired() && m_toPlayer2 < 25000.0f * 25000.0f);
    if (!found)
    {
        const Enemy* kin[16];
        int n = world.Kin(*this, kin, 16);
        for (int i = 0; i < n && !found; i++)
        {
            const auto* other = dynamic_cast<const Novistador*>(kin[i]);
            found = other && other->hp > 0 && (other->m_flags & 0x200) &&
                    Length2(Minus(other->place, place)) <= ((m_flags & 0x800) ? 900000000.0f : 100000000.0f);
        }
    }
    if (found)
        m_flags |= 0x200;
    return found;
}

bool Novistador::Caught(World& world) const
{
    // em2dCatchCk: him alive, not hurt, not held, in sight, inside its box (600 mm either side, 0-1500 mm ahead, 500 up or down)
    if (world.PlayerHurtNow() || world.PlayerLife() <= 0 || !(motion.keyOld.free & 2) || !(m_flags & 1) || world.PlayerHeld())
        return false;
    Vec3 v = Turned(Minus(world.PlayerPlace(), Plus(place, m_travel)), -facing);
    return v[1] >= -500.0f && v[1] <= 500.0f && v[2] >= 0.0f && v[2] <= 1500.0f && v[0] > -600.0f && v[0] < 600.0f;
}

void Novistador::AttackCheck(World& world, int kind, int part)
{
    // em2dAtkCk (EmAtkHitCk): the part's way since last frame against him, once an attack; the slash 500 off his life (his head
    // off when it kills), the head bite his life 0 and his head off (plem2d_CriticalHit: the player's own death motion)
    if (m_attackHit || !m_partsKnown || world.PlayerLife() <= 0 || world.PlayerHurtNow())
        return;
    if (!PlayerInSweep(m_partsLast[part], m_parts[part], AttackRadius, world.PlayerPlace()))
        return;
    m_attackHit = true;
    if (kind == 2)
    {
        LifeDown(world, CriticalPower, false);
        world.SetPlayerLife(0);
        world.HoldPlayer(World::HeldMotion::SawDeath);
        world.PlayerHeadLost();
    }
    else
    {
        LifeDown(world, AttackPower, false);
        if (world.PlayerLife() <= 0)
            world.PlayerHeadLost();
    }
    world.Sound(8, SoundBite, &place);
}

void Novistador::Spit(World& world)
{
    // em2dSetPoison (from the floor: type 0): the drawing-up sound stopped, the spit's, the glob from its mouth (part 5) at
    // (0, 100, 220) a frame in its facing, 10 of gravity, 30 frames
    world.StopSound(m_poisonSound);
    Vec3 root = PartPlace(Root);
    world.Sound(8, SoundSpit, &root);
    world.Release(SpitOf(PartPlace(Mouth), Turned({0.0f, 100.0f, 220.0f}, facing), 0x2D));
}

void Novistador::Landed(World& world)
{
    world.Sound(8, SoundLand, &place);
}

void Novistador::Step(World& world, Vec3& travel)
{
    m_frames++;
    if (!m_started)
        Start(world);
    else
        hp = m_life;
    m_travel = {};
    m_noHits = false;
    m_surface = false;     // (Mot_flag 0x40000000: a routine sets its matrix itself this frame)
    // its parts as last posed (world, and the frame before's world_old) for its attacks
    for (int i = 0; i < 0x10; i++)
    {
        m_partsLast[i] = m_partsKnown ? m_parts[i] : PartPlace(i);
        m_parts[i] = PartPlace(i);
    }
    m_partsKnown = pose.size() >= 0x10;
    // cEm2d::move: the frame's flags cleared, the waits counted down (an attack waits 10 frames while he is hurt)
    m_flags &= ~0x002F19FEu;
    if (m_attackWait)
        m_attackWait--;
    if (m_jumpWait)
        m_jumpWait--;
    if (m_poisonWait)
        m_poisonWait--;
    if (m_attackWait == 0 && world.PlayerHurtNow() && world.GameLevel() <= 9)
        m_attackWait = 10;
    if (m_attackCount > 450)
        m_flags |= 0x2000;
    Vec3 player = world.PlayerPlace();
    float dx = player[0] - place[0], dz = player[2] - place[2];
    m_toPlayer2 = dx * dx + dz * dz;
    m_playerPast[1] = m_playerPast[0];
    m_playerPast[0] = player;
    // stuckCnt: it moved under half of what it meant to last frame
    float wanted = std::hypot(m_travelLast[0], m_travelLast[2]);
    float moved = std::hypot(place[0] - m_placeLast[0], place[2] - m_placeLast[2]);
    m_stuck = wanted > 0.0f && moved < wanted * 0.5f ? m_stuck + 1 : 0;
    m_placeLast = place;
    Look(world);
    m_airborne = false;
    if (group == 1)
    {
        // br_JumpAtk on the leap's catch key: caught on his face (he's down to 300, half the time), else knocked down
        if (routine == RJumpAttack && hp > 0 && Caught(world))
        {
            m_noHits = true;
            Set((Rnd(world.Random()) & 1) || world.PlayerLife() > 300 ? RJumpKickHit : RJumpAttackHit);
        }
        // br_A_Catch: the dive caught him, half the time knocked down, half on his face
        if (routine == RACatch && hp > 0 && AirCaught(world))
        {
            m_noHits = true;
            Set((Rnd(world.Random()) & 1) ? RACatchKick : RACatchHit);
        }
        switch (routine)
        {
        case RWait: Wait(world); break;
        case RWalk: Walk(world); break;
        case RTurn: Turn(world); break;
        case RSideStep: SideStep(world); break;
        case RBackJump: BackJump(world); break;
        case RAttack: Attack(world); break;
        case RPoison: Poison(world); break;
        case RCritical: Critical(world); break;
        case RJumpSign: JumpSign(world); break;
        case RJumpAttack: JumpAttack(world); break;
        case RJumpAttackHit: JumpAttackHit(world); break;
        case RJumpKickHit: JumpKickHit(world); break;
        case RWakeupWait: WakeupWait(world); break;
        case RWakeup: Wakeup(world); break;
        case RDownJump: UpOnto(world, MotionDownJump, SeqDownJump, true); break;
        case RToCeiling: UpOnto(world, MotionToCeiling, SeqToCeiling, false); break;
        case RWallOver: WallOver(world); break;
        case RWWait: WWait(world); break;
        case RWWalk: WWalk(world); break;
        case RWAttack: WAttack(world); break;
        case RWPoison: WPoison(world); break;
        case RWTurn: WTurn(world); break;
        case RWFall: WFall(world); break;
        case RCWait: CWait(world); break;
        case RWWalkTest: WWalkTest(world); break;
        case RCFall: CFall(world); break;
        case RToAir: ToAir(world); break;
        case RToGround: ToGround(world); break;
        case RAWait: AWait(world); break;
        case RAWalk:
        case RABack:
        case RAStep: AFly(world); break;
        case RAUp:
        case RADown: AUpDown(world); break;
        case RATurn: ATurn(world); break;
        case RAAttack: AAttack(world); break;
        case RACatch: ACatch(world); break;
        case RACatchKick: ACatchKick(world); break;
        case RACatchHit: JumpAttackHit(world); break;
        default: Set(RWait); break;
        }
    }
    else if (group == 2)
    {
        m_flags |= 8;
        switch (routine)
        {
        case RNormal: DmNormal(world); break;
        case RBlow: DmBlow(world); break;
        case RDown: DmDown(world); break;
        case RAir: DmAir(world); break;
        case RWall: DmWall(world); break;
        case RCeiling: DmCeiling(world); break;
        default: DmJump(world); break;
        }
    }
    else if (group == 3)
    {
        m_flags |= 8;
        if (routine == RLost)
            Lost(world);
        else if (routine == RDieAir)
            DieAir(world);
        else if (routine == RDieWall)
            DmWall(world);
        else if (routine == RDieCeiling)
            DieCeiling(world);
        else
            DieNormal(world);
    }
    m_flags &= ~0x400u;
    if (motion.keyOld.free & 0x80)
        m_flags |= 0x400;
    Vec3 at = Plus(place, m_travel);
    float floor;
    if (world.FloorHeight(at, floor) && floor < at[1] - 100.0f)
        m_flags |= 0x200000;
    if (m_flags & 0x8E0)
        m_airborne = true;
    // its matrix: the facing's again unless a routine kept it (on a surface); kept, its facing the frame's way ahead
    if (m_surface)
    {
        m_airborne = true;
        if (std::fabs(m_frame.z[0]) + std::fabs(m_frame.z[2]) > 0.01f)
            facing = std::atan2(m_frame.z[0], m_frame.z[2]);
    }
    else
        m_frame = {Turned({1.0f, 0.0f, 0.0f}, facing), {0.0f, 1.0f, 0.0f}, Turned({0.0f, 0.0f, 1.0f}, facing)};
    m_surfaceLast = m_surface;
    // em2dHumSeMove: its wings' hum every 30 frames while it flies (RE4 lets the three nearest the camera hum: here every one)
    if (m_humWait)
        m_humWait--;
    else if (m_flags & 0x40000)
    {
        m_humWait = 29;
        world.Sound(8, SoundHum, &place);
    }
    Camouflage(world);
    Footsteps(world);
    m_life = hp;
    travel = m_travelLast = m_travel;
}

void Novistador::Camouflage(World& world)
{
    // em2dCamouflageMove: out of it while poisoned (or flinching), once he's dead, or dead itself; faded in (blendRatio up 12 a
    // frame) on a floor routine, out (down 16) else; fully in, its refraction comes in (Refract_ratio down 16 to 0) and its colour
    // falls toward 32 (x0.9 + 3.2 a frame), toward 128 during a glimpse (20 frames each 150-299 while refracting: revealTimer);
    // out of it, refraction off (up 32) and colour up 24 a frame
    if (type == 4)
        return;
    if (m_poisonTimer)
    {
        m_poisonTimer--;
        m_flags &= ~0x100u;
    }
    if (world.PlayerLife() <= 0)
        m_flags &= ~0x100u;
    if (hp <= 0)
        m_blend = std::max(m_blend - 0x18, 0);
    else if (m_flags & 0x100)
        m_blend = m_blend <= 0xF2 ? m_blend + 0xC : 0xFF;
    else
        m_blend = std::max(m_blend - 0x10, 0);
    if (m_blend == 0xFF)
        m_refract = std::max(m_refract - 0x10, 0);
    else
        m_refract = std::min(m_refract + 0x20, 0xFF);
    if (m_refract == 0)
    {
        if (m_humTimer)
            m_humTimer--;
        else
        {
            m_humTimer = static_cast<int>(Rnd(world.Random()) % 150) + 150;
            m_revealTimer = 20;
        }
    }
    else
        m_revealTimer = 0;
    if (m_revealTimer)
        m_revealTimer--;
    if (m_blend == 0xFF)
        m_alpha = static_cast<int>(static_cast<float>(m_alpha) * 0.9f + (m_revealTimer ? 12.8f : 3.2f));
    else
        m_alpha = std::min(m_alpha + 0x18, 0xFF);
}

void Novistador::Footsteps(World& world)
{
    // em2dFootSeMove: a step's sound on the sequence's sound key 1 or 2 (on the floor; the water's splashes not here), the landing's
    // on 5
    std::uint8_t se = motion.keyOld.sound;
    if (se == 1 || se == 2)
    {
        Vec3 root = PartPlace(Root);
        world.Sound(8, SoundStep[se - 1], &root);
    }
    else if (se == 5)
        Landed(world);
}

void Novistador::Hit(World& world, const re4::Hit& hit)
{
    // em2dDmCk: its damage (em2dSetDmVal: the weapon's, the game's here; x1.25 on the head, a rifle's head shot 9999), it finds the
    // player and flinches out of its camouflage; a poisoning weapon (0x17, 0x2A) keeps it out for 450-899 frames
    if (!m_started || m_noHits || m_life <= 0)
    {
        hp = m_life;
        return;
    }
    int damage = std::max(m_life - hp, 0);
    if (hit.part == Head)
        damage = (hit.weapon == 9 || hit.weapon == 0xA) ? 9999 : static_cast<int>(static_cast<float>(damage) * 1.25f);
    if (type == 4 && (m_flags & 0x800))
        damage *= (Rnd(world.Random()) & 1) ? 18 : 25;   // a flyer in the air comes down at a shot
    hp = m_life - damage;
    m_life = hp;
    m_damageTotal += damage;
    m_wakeWait = 0;
    m_flags |= 0x200;
    m_hit = hit;
    m_near = hit.distance2 < static_cast<float>(SixMetres2);
    if (hit.weapon == 0x17 || hit.weapon == 0x2A)
        m_poisonTimer = static_cast<int>(Rnd(world.Random()) % 450) + 450;
    world.Sound(8, SoundHit, &place);
    const int w = hit.weapon;
    const bool light = w <= 4 || w == 0xB || w == 0xC || w == 0x10 || w == 0x11 || w == 0x1B || w == 0x1D || w == 0x26 || w == 0x27 ||
                       w == 0x2B;
    const bool shotgun = w == 7 || w == 8 || w == 0x21;
    // the blasts and the heavy guns (em2dDmCk's third list) blow it over dying; the rest (and any other weapon) let it die where it is
    const bool heavy = w == 5 || w == 6 || w == 9 || w == 0xA || w == 0xD || w == 0xF || w == 0x12 || w == 0x13 || w == 0x14 ||
                       w == 0x15 || w == 0x18 || w == 0x28 || w == 0x29 || w == 0x2C || w == 0x2D;
    if (hp <= 0)
    {
        if (m_flags & 0x20)
            SetIn(3, RDieWall);
        else if (m_flags & 0x80)
            SetIn(3, RDieCeiling);
        else if (m_flags & 0x800)
            SetIn(3, RDieAir);
        else if (m_flags & 0x10)
            SetIn(2, RJump);
        else if (m_flags & 0x400)
            SetIn(3, RDieDown);
        else if (heavy || (shotgun && m_near))
            SetIn(2, RBlow);
        else
            SetIn(3, RDieNormal);
        return;
    }
    if ((m_flags & 0x20) && m_wallNormal[1] < 0.5f)
    {
        // on a wall or a ceiling: off it once 200 have been taken
        if (m_damageTotal > 199)
        {
            m_damageTotal = 0;
            SetIn(2, RWall);
        }
        return;
    }
    if (m_flags & 0x80)
    {
        SetIn(2, RCeiling);
        return;
    }
    if (m_flags & 0x800)
    {
        SetIn(2, RAir);
        return;
    }
    if (m_flags & 0x10)
    {
        SetIn(2, RJump);
        return;
    }
    if (m_flags & 0x400)
    {
        bool down = shotgun ? m_near
                    : (w == 0xD || w == 0xE || w == 0xF || w == 0x12 || w == 0x13 || w == 0x2D) ? true
                                                                                                : (Rnd(world.Random()) & 3) == 0;
        if (down)
            SetIn(2, RDown);
        return;
    }
    if (m_flags & 8)
        return;
    if (light)
    {
        if (m_damageTotal <= 199)
            return;
        m_damageTotal = 0;
        SetIn(2, (Rnd(world.Random()) & 3) ? RNormal : RBlow);
    }
    else if (shotgun)
    {
        if (!m_near && m_damageTotal <= 199)
            return;
        m_damageTotal = 0;
        SetIn(2, (Rnd(world.Random()) & 3) ? RBlow : RNormal);
    }
    else if (w == 0xE || w == 0x17 || w == 0x2A)
        SetIn(2, RNormal);
    else
    {
        m_damageTotal = 0;
        SetIn(2, RBlow);
    }
}

void Novistador::Wait(World& world)
{
    // Wait: crouched (r_no_3) or its idle; once it has found him, at him (Turn when he's behind it, else Walk) when its attack
    // wait is out and it isn't going home, unless it goes up to the ceiling, takes off (a flyer) or climbs a wall in front first;
    // the floor dropping away under it, off it (W_Fall)
    m_flags |= 0x100;
    switch (step)
    {
    case 0:
        if (sub)
            SetMotion(world, MotionCrouch, NoSequence, 10, Looping);
        else
            SetMotion(world, MotionWait, SeqWait, 10, Looping);
        m_speed = {};
        step++;
        [[fallthrough]];
    case 1:
        Move();
        if (world.PlayerLife() > 0)
        {
            Find(world);
            if ((m_flags & 0x200) && !(m_flags & 0x8000) && m_attackWait == 0 && !ToCeilingCheck(world) && !ToAirCheck(world) &&
                !WallWalkCheck(world))
                Set(m_targetAngleAbs > Deg120 ? RTurn : RWalk);
        }
        break;
    }
    FallCheck(world);
}

void Novistador::Walk(World& world)
{
    // Walk: at him, choosing how (walkMode: 0 at him, 1 keeping off to spit, 2 keeping off to bite his head when he's down to 699,
    // one time in three); its attacks by distance once its waits are out and he's in sight and level with it (the slash within
    // 2 m, the leap at 2.5-3.5 m, the spit or the head bite at 3-4 m, each within 45 degrees in front); a hop back when its attack
    // wait runs within 1.5 m in front, or when he's off to its side within 1.2 m; home when it goes back
    m_flags |= 0x100;
    switch (step)
    {
    case 0:
        if ((Rnd(world.Random()) & 3) == 0 || sub)
            SetMotion(world, MotionWalkFast, SeqWalkFast, 5, Looping);
        else
            SetMotion(world, MotionWalk, SeqWalk, 10, Looping);
        m_walkMode = static_cast<int>(Rnd(world.Random()) & 1);
        if (m_poisonWait)
            m_walkMode = 0;
        if (world.PlayerLife() <= 699 && Rnd(world.Random()) % 3 == 0)
            m_walkMode = 2;
        m_speed = {};
        step++;
        [[fallthrough]];
    case 1:
        TurnTo((m_flags & 0x8000) ? m_targetPlace : m_routePlace, 0.0981747732f);
        Move();
        break;
    }
    if (WallOverCheck(world))
        return;
    if (m_flags & 0x8000)
    {
        float hx = place[0] - m_home[0], hz = place[2] - m_home[2];
        if (hx * hx + hz * hz < 4000000.0f)
            Set(RWait);
        return;
    }
    if (m_attackWait)
    {
        Set(m_toPlayer2 < 2250000.0f && m_routeAngleAbs < Deg45 ? RBackJump : RWait);
        return;
    }
    const Vec3 player = world.PlayerPlace();
    if ((m_flags & 1) && std::fabs(place[1] - player[1]) < 500.0f)
    {
        bool skip = false;
        if (m_toPlayer2 < 4000000.0f && m_routeAngleAbs < Deg45)
        {
            if (world.GameLevel() <= 1 && Rnd(world.Random()) % 10 > 4)
            {
                m_attackWait = 30;
                Set(RWait);
                return;
            }
            if (!(m_flags & 0x200000))
            {
                Set(RAttack);
                return;
            }
        }
        if (world.GameLevel() <= 1)
        {
            if (m_jumpWait)
                skip = true;
            else if (Rnd(world.Random()) % 10 > 4)
                m_jumpWait = 150;
        }
        if (!skip && m_jumpWait == 0 && m_routeAngleAbs < Deg45 && !(m_flags & 0x200000))
        {
            if (m_walkMode == 0 && m_toPlayer2 > 6250000.0f && m_toPlayer2 < 12250000.0f)
            {
                Set(RJumpAttack);
                return;
            }
            if (m_walkMode != 0 && m_toPlayer2 > 9000000.0f && m_toPlayer2 < 16000000.0f)
            {
                Set(m_walkMode == 1 ? RPoison : RJumpSign);
                return;
            }
        }
    }
    // a wall a metre ahead (500 mm up), once in 4 frames but its own, unless it has walked long (0x2000) or flies: up it (W_Walk)
    if (!(m_flags & 0x2000) && type != 4 && (m_frames & 3) != (m_setNumber & 3))
    {
        Vec3 a = Plus(place, Apply({0.0f, 500.0f, 0.0f})), b = Plus(place, Apply({0.0f, 500.0f, 1000.0f})), at, normal;
        if (world.SceneryHit(a, b, at, normal))
        {
            m_wallNormal = {0.0f, 1.0f, 0.0f};
            Set(RWWalk);
            return;
        }
    }
    if (m_toPlayer2 < 1440000.0f && std::fabs(place[1] - player[1]) < 500.0f && m_routeAngleAbs > Deg60 && m_routeAngleAbs < Deg110)
    {
        Set(RBackJump);
        return;
    }
    m_attackCount++;
    if (FallCheck(world))
        return;
    if (m_stuck % 10 == 9)
        ToAirCheck(world);
}

void Novistador::Turn(World& world)
{
    // Turn180: the turn (mirrored toward him on the right), turning more onto the target on its turning keys, then again or Walk
    m_flags |= 0x100;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionTurn, SeqTurn, 5, m_targetAngle < 0.0f ? Plain : MirroredPlain);
        m_turnAngle = Limit(facing + Pi);
        step++;
        [[fallthrough]];
    case 1:
        if (motion.keyOld.free & 0x10)
        {
            float a = Muku(m_targetPlace, m_turnAngle, 0.0981747732f);
            m_turnAngle = Limit(m_turnAngle + a);
            facing = Limit(facing + a);
        }
        if (Move())
            Set(m_targetAngleAbs > Deg120 ? RTurn : RWalk);
        break;
    }
}

void Novistador::SideStep(World& world)
{
    // SideStep: to a side with room (2 m clear 500 mm up), then Turn or Walk; a wall met within 900 mm to that side on its key 1
    // (not a flyer): onto it, and up it (W_Walk)
    m_flags |= 0x100;
    switch (step)
    {
    case 0:
    {
        bool side = Rnd(world.Random()) & 1;
        Vec3 at, normal;
        if (world.SceneryHit(Plus(place, Apply({0.0f, 500.0f, 0.0f})), Plus(place, Apply({2000.0f, 500.0f, 0.0f})), at, normal))
            side = false;
        if (world.SceneryHit(Plus(place, Apply({0.0f, 500.0f, 0.0f})), Plus(place, Apply({-2000.0f, 500.0f, 0.0f})), at, normal))
            side = true;
        SetMotion(world, MotionSideStep, SeqSideStep, 5, side ? MirroredPlain : Plain);
        step++;
        [[fallthrough]];
    }
    case 1:
        if (Move())
        {
            Set(m_targetAngleAbs > Deg120 ? RTurn : RWalk);
            break;
        }
        if ((motion.keyOld.free & 1) && type != 4)
        {
            // from its root, 900 mm to the side it steps (the mirrored step goes the other way)
            Vec3 root = PartPlace(Root), at, normal;
            Vec3 to = Plus(root, Turned({(motion.flags & Mirrored) ? -900.0f : 900.0f, 0.0f, 0.0f}, facing));
            if (world.SceneryHit(root, to, at, normal))
            {
                m_wallNormal = normal;
                m_travel = Minus(at, place);
                step = 2;
            }
        }
        break;
    case 2:
        SetMotion(world, MotionLand, NoSequence, 5, Plain);
        world.Sound(8, SoundLand, &place);
        step++;
        [[fallthrough]];
    case 3:
        m_flags |= 0x20;
        SetWallMatrix(world);
        if (SurfaceMove())
            Set(RWWalk);
        break;
    }
}

void Novistador::BackJump(World& world)
{
    // BackJump: the hop back (camouflaged unless it follows a slash that hit: r_no_3), then Wait
    if (sub == 0)
        m_flags |= 0x100;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionBackJump, SeqBackJump, 5, Plain);
        step++;
        [[fallthrough]];
    case 1:
        if (Move())
        {
            SetAttackWait(world, 100, 75, 60, 30, 0);
            Set(RWait);
        }
        break;
    }
}

void Novistador::Attack(World& world)
{
    // Atk: the slash (mirrored toward him on the right), turning onto him 15 frames, its claws' parts (7-9, mirrored 0xB-0xD) on
    // the hit keys; then the hop back when it hit, else Wait
    m_flags |= 0x10000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionAttack, SeqAttack, 10, m_routeAngle < 0.0f ? Plain : MirroredPlain);
        m_damageTotal = (Rnd(world.Random()) & 1) ? 200 : 0;
        m_timer = 15;
        m_attackCount = 0;
        m_attackHit = false;
        step++;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            TurnTo(world.PlayerPlace(), 0.157079637f);
        }
        if (Move())
        {
            SetAttackWait(world, 100, 75, 60, 45, 30);
            m_damageTotal = 0;
            if (m_attackHit)
                Set(RBackJump, 0, 1);
            else
                Set(RWait);
            break;
        }
        if (motion.keyOld.free & 1)
        {
            int first = (motion.flags & Mirrored) ? 0xB : 7;
            for (int part = first; part < first + 3; part++)
                AttackCheck(world, 0, part);
        }
        break;
    }
}

void Novistador::Poison(World& world)
{
    // AtkPoison: the poison drawn up (its sound), turning onto him 10 frames, spat on the key; its next spit 300-449 frames on
    m_flags |= 0x10000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionPoison, SeqPoison, 10, Plain);
        m_attackCount = 0;
        m_timer = 10;
        m_damageTotal = (Rnd(world.Random()) & 1) ? 200 : 0;
        m_poisonWait = static_cast<int>(Rnd(world.Random()) % 150) + 300;
        m_poisonSound = world.Sound(8, SoundPoison, &place);
        step++;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            TurnTo(world.PlayerPlace(), 0.0981747732f);
        }
        if (Move())
        {
            SetAttackWait(world, 100, 75, 60, 45, 30);
            m_damageTotal = 0;
            Set(RWait);
            break;
        }
        if (motion.keyOld.free & 1)
            Spit(world);
        break;
    }
}

void Novistador::Critical(World& world)
{
    // CriticalAtk: the head bite (mirrored toward him on the right), turning onto him 5 frames; its claws' parts on the hit keys
    m_flags |= 0x10000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionCritical, SeqCritical, 10, m_routeAngle < 0.0f ? Plain : MirroredPlain);
        m_damageTotal = (Rnd(world.Random()) & 1) ? 200 : 0;
        m_timer = 5;
        m_attackCount = 0;
        m_attackHit = false;
        step++;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            TurnTo(world.PlayerPlace(), 0.196349546f);
        }
        if (Move())
        {
            SetAttackWait(world, 100, 75, 60, 45, 30);
            m_damageTotal = 0;
            Set(RWait);
            break;
        }
        if ((motion.keyOld.free & 1) && !m_attackHit)
        {
            int first = (motion.flags & Mirrored) ? 0xB : 7;
            for (int part = first; part < first + 3; part++)
                AttackCheck(world, 2, part);
        }
        break;
    }
}

void Novistador::JumpSign(World& world)
{
    // JumpSign: the crouch, then the head bite (CriticalAtk) at its end or its key 4
    m_flags |= 0x10000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionJumpSign, SeqJumpSign, 5, Plain);
        m_timer = 20;
        step++;
        [[fallthrough]];
    case 1:
        if (Move() || (motion.keyOld.free & 4))
            Set(RCritical);
        break;
    }
}

void Novistador::JumpAttack(World& world)
{
    // JumpAtk: the leap at him, turning onto him 30 frames; in the air from its key 8; missed, its next leap 150-299 frames on
    m_flags |= 0x10000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionLeap, SeqLeap, 5, Plain);
        m_attackHit = false;
        m_attackCount = 0;
        m_timer = 30;
        m_damageTotal = (Rnd(world.Random()) & 1) ? 200 : 0;
        step++;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            TurnTo(world.PlayerPlace(), 0.261799395f);
        }
        if (motion.keyOld.free & 8)
            m_flags |= 0x10;
        if (Move())
        {
            m_damageTotal = 0;
            m_jumpWait = static_cast<int>(Rnd(world.Random()) % 150) + 150;
            SetAttackWait(world, 100, 75, 60, 45, 30);
            Set(RWait);
        }
        break;
    }
    m_airborne = (m_flags & 0x10) != 0;
}

void Novistador::JumpAttackHit(World& world)
{
    // JumpAtkHit: on his face (held: EmCatchPLSet at (-48.15, 921.19) in his frame), 500 off his life a bite (never the last),
    // while he mashes; at over 30 presses with life left he tears it off (it flies off, its travel doubled after 10 frames, lands),
    // else it bites again: at 1 or less that kills him, else he tears it off after the bite; then its waits and Wait.
    // A_CatchHit, the flyer's (its dive onto his face), is the same at his height, held close all through, flying off (A_Back)
    const bool air = routine == RACatchHit;
    m_noHits = true;
    m_airborne = true;
    m_flags |= 0x10000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionFaceGrab, SeqFaceGrab, 5, Plain);
        if (air)
            m_travel[1] += world.PlayerPlace()[1] - place[1];
        HoldPlayer(world, 0.0f, -48.15f, 921.19f, World::HeldMotion::NoviGrabbed);
        world.Sound(8, SoundGrab, &place);
        m_timer = 10;
        step++;
        [[fallthrough]];
    case 1:
    {
        if (motion.keyOld.free & 1)
            LifeDown(world, AttackPower, true);
        std::uint16_t ended;
        if (m_timer || air)
        {
            if (m_timer)
                m_timer--;
            ended = CatchMove(world);
        }
        else
            ended = Move();
        if (ended)
            step = world.MashCount() > 30 && world.PlayerLife() > 1 ? 2 : 6;
        break;
    }
    case 2:
        SetMotion(world, MotionThrownOff, NoSequence, 5, Plain);
        world.HoldPlayer(World::HeldMotion::NoviThrownOff);
        world.ReleasePlayer();
        m_timer8 = 10;
        step++;
        [[fallthrough]];
    case 3:
    case 9:
        m_travelScale = m_timer8 ? 1.0f : 2.0f;
        if (m_timer8)
            m_timer8--;
        if (Move())
        {
            if (air)
                Set(RABack);
            else
                step = 4;
        }
        m_travelScale = 1.0f;
        break;
    case 4:
        Landed(world);
        SetMotion(world, MotionLand, NoSequence, 5, Plain);
        step++;
        [[fallthrough]];
    case 5:
        m_airborne = false;
        m_noHits = false;
        if (Move())
        {
            m_jumpWait = static_cast<int>(Rnd(world.Random()) % 150) + 150;
            SetAttackWait(world, 100, 75, 60, 45, 30);
            Set(RWait);
        }
        break;
    case 6:
        SetMotion(world, MotionFaceBite, SeqFaceBite, 5, Plain);
        world.HoldPlayer(World::HeldMotion::NoviBitten);
        m_timer8 = 45;
        step++;
        [[fallthrough]];
    case 7:
    {
        m_travelScale = m_timer8 ? 1.0f : 2.0f;
        if (m_timer8)
            m_timer8--;
        if (motion.keyOld.free & 1)
            LifeDown(world, AttackPower, true);
        std::uint16_t ended = Move();
        m_travelScale = 1.0f;
        if (ended)
            step = 8;
        else if (motion.keyOld.free & 4)
        {
            if (world.PlayerLife() <= 1)
            {
                world.SetPlayerLife(0);
                world.HoldPlayer(World::HeldMotion::NoviDeath);
                step = 10;
            }
            else
                step = 8;
        }
        break;
    }
    case 8:
    case 10:
    case 11:
        // torn off after the bite (step 8), or him dead (10): off his face as from step 3
        if (step == 8)
        {
            world.HoldPlayer(World::HeldMotion::NoviBittenOff);
            world.ReleasePlayer();
            step = 9;
        }
        else
            step = 11;
        m_travelScale = m_timer8 ? 1.0f : 2.0f;
        if (m_timer8)
            m_timer8--;
        if (Move())
        {
            if (air)
                Set(RABack);
            else
                step = 4;
        }
        m_travelScale = 1.0f;
        break;
    }
}

void Novistador::JumpKickHit(World& world)
{
    // JumpKickHit: the leap knocks him down (300 off his life; held 7 frames, then his own knock-down plays out), it lands beyond
    // him (falling to the floor when it ends high), then its waits and Wait
    m_noHits = true;
    m_airborne = true;
    m_flags |= 0x10000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionKnock, NoSequence, 5, Plain);
        HoldPlayer(world, 0.0f, 0.0f, 1500.0f, World::HeldMotion::NoviKnocked);
        world.Sound(8, SoundGrab, &place);
        LifeDown(world, 300, false);
        m_timer = 7;
        step++;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            CatchMove(world);
            if (m_timer == 0)
                world.ReleasePlayer();
        }
        else if (Move())
        {
            float floor;
            Vec3 at = Plus(place, m_travel);
            if (!world.FloorHeight(at, floor) || at[1] < floor + 500.0f)
                step = 4;
            else
            {
                m_speed = {0.0f, -500.0f, 0.0f};
                step = 2;
            }
        }
        break;
    case 2:
    case 3:
    {
        step = 3;
        m_speed[1] -= 20.0f;
        m_travel = Plus(m_travel, m_speed);
        float floor;
        Vec3 at = Plus(place, m_travel);
        if (!world.FloorHeight(at, floor) || at[1] < floor)
            step = 4;
        break;
    }
    case 4:
        Landed(world);
        SetMotion(world, MotionLand, NoSequence, 5, Plain);
        step++;
        [[fallthrough]];
    case 5:
        m_airborne = false;
        m_noHits = false;
        if (Move())
        {
            m_jumpWait = static_cast<int>(Rnd(world.Random()) % 150) + 150;
            SetAttackWait(world, 100, 75, 60, 45, 30);
            Set(RWait);
        }
        break;
    }
}

void Novistador::WakeupWait(World& world)
{
    // WakeupWait: on its back 30-59 frames, then Wakeup (a leap up onto the ceiling over it first: not here)
    m_flags |= 0x20000;
    switch (step)
    {
    case 0:
        m_wakeWait = static_cast<int>(Rnd(world.Random()) % 30) + 30;
        step++;
        [[fallthrough]];
    case 1:
        Move();
        if (m_wakeWait)
            m_wakeWait--;
        else if (!DownJumpCheck(world))
            Set(RWakeup);
        break;
    }
}

void Novistador::Wakeup(World& world)
{
    // Wakeup: righting itself (from its back, or its belly), then Turn or Walk
    m_flags |= 0x100;
    switch (step)
    {
    case 0:
        if (m_flags & 0x4000)
            SetMotion(world, MotionWakeBack, SeqWakeBack, 5, Plain);
        else
            SetMotion(world, MotionWake, SeqWake, 5, Plain);
        step++;
        [[fallthrough]];
    case 1:
        if (Move())
        {
            m_damageTotal = 0;
            Set(m_targetAngleAbs > Deg120 ? RTurn : RWalk);
        }
        break;
    }
}

void Novistador::DmNormal(World& world)
{
    // Dm_Normal: the flinch from the front or the back (or the side, half the time), out of its camouflage 10 frames; then Turn
    // or Walk (fast)
    m_flags |= 0x100;
    switch (step)
    {
    case 0:
    {
        int side = std::fabs(Muku(m_hit.from, facing, Pi)) < HalfPi ? 0 : 1;
        if (Rnd(world.Random()) & 1)
            side = 2;
        if (side == 0)
            SetMotion(world, MotionDmFront, SeqDmFront, 5, Plain);
        else if (side == 1)
            SetMotion(world, MotionDmBack, SeqDmBack, 5, Plain);
        else
            SetMotion(world, MotionDmSide, NoSequence, 5, Plain);
        world.Sound(8, SoundFlinch, &place);
        m_poisonTimer = std::max(m_poisonTimer, 10);
        step++;
        [[fallthrough]];
    }
    case 1:
        if (Move())
        {
            m_damageTotal = 0;
            if ((Rnd(world.Random()) & 3) == 0 && ToAirCheck(world))
                break;
            if (m_targetAngleAbs > Deg120)
                Set(RTurn);
            else
                Set(RWalk, 0, 1);
        }
        break;
    }
}

void Novistador::DmBlow(World& world)
{
    // Dm_Blow: knocked over (turned to the hit, from its front or its back) onto its back; then Die_Down dead, else WakeupWait
    switch (step)
    {
    case 0:
        if (std::fabs(Muku(m_hit.from, facing, Pi)) < HalfPi)
        {
            facing = Limit(facing + Muku(m_hit.from, facing, Pi));
            SetMotion(world, MotionBlowFront, SeqBlowFront, 5, Plain);
        }
        else
        {
            facing = Limit(std::atan2(place[0] - m_hit.from[0], place[2] - m_hit.from[2]));
            SetMotion(world, MotionBlowBack, SeqBlowBack, 5, Plain);
        }
        world.Sound(8, hp <= 0 ? SoundDie : SoundFlinch, &place);
        m_flags |= 0x4000;
        step++;
        [[fallthrough]];
    case 1:
        if (Move())
        {
            if (hp <= 0)
                SetIn(3, RDieDown);
            else
                Set(RWakeupWait);
        }
        break;
    }
}

void Novistador::DmDown(World& world)
{
    // Dm_Down: hit while down, on its back or its belly; then Wakeup
    switch (step)
    {
    case 0:
        if (m_flags & 0x4000)
            SetMotion(world, MotionDmDownBack, SeqDmDownBack, 5, Plain);
        else
            SetMotion(world, MotionDmDown, SeqDmDown, 5, Plain);
        world.Sound(8, SoundFlinch, &place);
        step++;
        [[fallthrough]];
    case 1:
        if (Move() && !DownJumpCheck(world))
            Set(RWakeup);
        break;
    }
}

void Novistador::Fall(World& world, int land, int landSequence, int next)
{
    // EM2D_DM_FALL / EM2D_DIE_FALL: its speed (20 a frame of gravity) until the floor, then the landing motion
    m_speed[1] -= 20.0f;
    m_travel = Plus(m_travel, m_speed);
    m_airborne = true;
    float floor;
    Vec3 at = Plus(place, m_travel);
    if (world.FloorHeight(at, floor) && at[1] < floor)
    {
        m_travel[1] = floor - place[1];
        SetMotion(world, land, landSequence, 5, Plain);
        Move();
        world.Sound(8, 5, &place);    // em2dSetDownEff's
        step = next;
    }
    else
        Move();
}

void Novistador::DmJump(World& world)
{
    // Dm_Jump: shot out of its leap: it falls back from the shot (100 a frame), lands on its back; then WakeupWait, or Die_Down dead
    switch (step)
    {
    case 0:
        facing = Limit(std::atan2(m_hit.from[0] - place[0], m_hit.from[2] - place[2]));
        m_speed = Turned({0.0f, 0.0f, -100.0f}, facing);
        SetMotion(world, MotionFallBack, NoSequence, 0, Looping);
        world.Sound(8, SoundFlinch, &place);
        m_flags |= 0x4000;
        step++;
        [[fallthrough]];
    case 1:
        m_flags |= 0x40;
        Fall(world, MotionLandBack, SeqLandBack, 4);
        break;
    case 4:
    case 5:
        step = 5;
        if (Move())
        {
            if (hp > 0)
                Set(RWakeupWait);
            else
                SetIn(3, RDieDown);
        }
        break;
    default: break;
    }
}

void Novistador::DieNormal(World& world)
{
    // Die_Normal and Die_Down: the death standing (or on its back, or its belly), held to the floor; then Die_Lost
    switch (step)
    {
    case 0:
        if (routine == RDieNormal)
            SetMotion(world, MotionDieNormal, SeqDieNormal, 5, Plain);
        else if (m_flags & 0x4000)
            SetMotion(world, MotionDieDownBack, SeqDieDownBack, 5, Plain);
        else
            SetMotion(world, MotionDieDown, SeqDieDown, 5, Plain);
        world.Sound(8, SoundDie, &place);
        step++;
        [[fallthrough]];
    case 1:
        if (Move())
            SetIn(3, RLost);
        break;
    }
}

void Novistador::Lost(World& world)
{
    // Die_Lost: the corpse's sound, then after 30 frames sinking 3 mm a frame, after 150 fading away (invisible_factor down 0.1 a
    // frame) for good
    switch (step)
    {
    case 0:
        hp = std::min(hp, 0);
        if (item >= 0)                        // EmSetDropItem
            world.DropItem(item, std::max(itemCount, 1), place);
        world.Sound(8, SoundGone, &place);
        m_timer = 30;
        m_timer8 = 150;
        step++;
        [[fallthrough]];
    case 1:
        m_airborne = true;
        if (m_timer)
            m_timer--;
        else
            m_travel[1] -= 3.0f;
        if (m_timer8)
            m_timer8--;
        else
        {
            m_visible -= 0.1f;
            if (m_visible <= 0.0f)
            {
                m_visible = 0.0f;
                m_gone = true;
                step++;
            }
        }
        break;
    default:
        m_airborne = true;
        break;
    }
}

// ---- the flyer (type 4, set 1): the A_ routines ----

float Novistador::Ceiling(World& world) const
{
    // Em2dGetCeiling: the room over it within 20 m, else 20 m up
    Vec3 at, normal;
    return world.SceneryHit(place, Plus(place, {0.0f, 20000.0f, 0.0f}), at, normal) ? at[1] : place[1] + 20000.0f;
}

bool Novistador::ToAirCheck(World& world)
{
    // em2dToAirCk: a flyer (set 1) on the floor takes off one time in four
    if ((Rnd(world.Random()) & 3) || set != 1)
        return false;
    Set(RToAir);
    return true;
}

bool Novistador::ToGroundCheck(World& world)
{
    // em2dToGround: one time in four, over 8 m from him and within 2 m of the floor, a flyer lands
    if ((Rnd(world.Random()) & 3) || set != 1 || m_toPlayer2 < 64000000.0f)
        return false;
    float floor;
    if (world.FloorHeight(place, floor) && place[1] > floor + 2000.0f)
        return false;
    Set(RToGround);
    return true;
}

bool Novistador::Stays(World& world) const
{
    // em2dStayCk: with more than two others nearer him that have found him, it hangs back unless he's 8 m off
    const Enemy* kin[16];
    int n = world.Kin(*this, kin, 16), nearer = 0;
    const Vec3 player = world.PlayerPlace();
    for (int i = 0; i < n; i++)
    {
        const auto* other = dynamic_cast<const Novistador*>(kin[i]);
        if (other && other->hp > 0 && (other->m_flags & 0x200))
        {
            float dx = other->place[0] - player[0], dz = other->place[2] - player[2];
            nearer += dx * dx + dz * dz < m_toPlayer2;
        }
    }
    return nearer > 2 ? m_toPlayer2 > 64000000.0f : true;
}

void Novistador::KeepOverFloor(World& world)
{
    // its height kept off the floor under it
    Vec3 at = Plus(place, m_travel);
    float floor;
    if (world.FloorHeight(at, floor) && at[1] < floor)
        m_travel[1] = floor - place[1];
}

std::uint16_t Novistador::Fly(World& world, float speed, float turn)
{
    // EM2D_AIR_MOVE: the motion's travel times `speed`, turned by `turn`, toward the target, kept off the floor
    Vec3 before = m_travel;
    m_travelScale = speed;
    std::uint16_t ended = Move();
    m_travelScale = 1.0f;
    m_travel = Plus(before, Turned(Minus(m_travel, before), turn));
    TurnTo(m_targetPlace, 0.0981747732f);
    KeepOverFloor(world);
    return ended;
}

void Novistador::AirNext(World& world)
{
    // em2dAirNextRtnSet: home when it goes back; at him within 3 m in front and level (-0.2 to 1 m over him): the spit from over
    // 3.5 m half the time, else the dive; hanging back: away when within 4 m, else hovering 30 frames; turned to him, down
    // when high, up when low (room over it), landing, flying on, a dodge or back
    const Vec3 player = world.PlayerPlace();
    if (m_flags & 0x8000)
        return Set(RAWalk);
    if (m_attackWait == 0 && m_toPlayer2 < 9000000.0f && m_routeAngleAbs < Deg45)
    {
        float dy = place[1] - player[1];
        if (dy < 1000.0f && dy > -200.0f)
            return Set((Rnd(world.Random()) & 1) && m_toPlayer2 > 12250000.0f ? RAAttack : RACatch);
    }
    if (!(m_attackWait == 0 && Stays(world) && (m_flags & 0x200)))
    {
        if (m_toPlayer2 < 16000000.0f)
            return Set(RABack);
        m_attackWait = 30;
        return Set(RAWait);
    }
    if (m_targetAngleAbs > HalfPi)
        return Set(RATurn);
    float floor = place[1] - 1.0f;
    world.FloorHeight(place, floor);
    if (place[1] > floor + 2000.0f && place[1] > player[1] + 1000.0f && ((Rnd(world.Random()) & 1) || m_toPlayer2 < 9000000.0f))
        return Set(RADown);
    if (place[1] < player[1] + 1000.0f && m_toPlayer2 > 9000000.0f && (Rnd(world.Random()) & 3) == 0 &&
        Ceiling(world) > place[1] + 4000.0f)
        return Set(RAUp);
    if (ToGroundCheck(world))
        return;
    if ((Rnd(world.Random()) & 3) && m_toPlayer2 > 16000000.0f)
        return Set(RAWalk);
    Set((Rnd(world.Random()) & 3) ? RAStep : RABack);
}

void Novistador::ToAir(World& world)
{
    // ToAir: the leap up into flight; off on its key 1 (A_Walk from frame 10)
    switch (step)
    {
    case 0:
        SetMotion(world, MotionLeap, SeqLeap, 5, Plain);
        m_turnAngle = 0.0f;
        step++;
        [[fallthrough]];
    case 1:
        if (motion.keyOld.free & 8)
            m_flags |= 0x10;
        Move();
        if (motion.keyOld.free & 1)
        {
            m_flags |= 0x840;
            Set(RAWalk, 0, 10);
        }
        break;
    }
    m_airborne = (m_flags & 0x10) != 0;
}

void Novistador::ToGround(World& world)
{
    // ToGround: dropping (100 a frame, 20 more each) onto the floor, the landing; then Turn or Walk on the ground
    switch (step)
    {
    case 0:
        SetMotion(world, MotionLeap, SeqDropDown, 5, Looping);
        m_speed = {0.0f, -100.0f, 0.0f};
        step++;
        [[fallthrough]];
    case 1:
    {
        m_flags |= 0x840;
        m_travel = Plus(m_travel, m_speed);
        m_speed[1] -= 20.0f;
        float floor;
        Vec3 at = Plus(place, m_travel);
        if (!world.FloorHeight(at, floor) || at[1] < floor)
        {
            if (world.FloorHeight(at, floor))
                m_travel[1] = floor - place[1];
            step++;
        }
        Move();
        break;
    }
    case 2:
        SetMotion(world, MotionLeap, SeqLanding, 5, Plain);
        Landed(world);
        step++;
        [[fallthrough]];
    case 3:
        if (Move())
            Set(m_targetAngleAbs > Deg120 ? RTurn : RWalk);
        break;
    }
}

void Novistador::AWait(World& world)
{
    // A_Wait: hovering (a sine sway in each axis, its amplitude easing in), turned to him once found; after each loop, one time
    // in four, up (he's above, over 3 m off, room over it), down (it's 3 m over him) or a dodge; found and its wait out, the next
    // air routine (hanging back while others are nearer); within 4 m, ahead (20 degrees) and level, the spit or the dive
    m_flags |= 0x840 | 0x40000;
    const Vec3 player = world.PlayerPlace();
    switch (step)
    {
    case 0:
        SetMotion(world, MotionHover, NoSequence, 5, Looping);
        for (int k = 0; k < 3; k++)
            m_hoverPhase[k] = Rand11(world.Random()) * Pi;
        m_hoverSpeed[0] = Rand01(world.Random()) * 0.17453292f + 0.0872664601f;
        m_hoverSpeed[1] = Rand01(world.Random()) * 0.052359879f + 0.0698131695f;
        m_hoverSpeed[2] = Rand01(world.Random()) * 0.052359879f + 0.122173049f;
        m_turnAngle = 0.0f;
        step++;
        [[fallthrough]];
    case 1:
    {
        if (m_flags & 0x200)
            TurnTo(player, 0.0981747732f);
        // em2dHoverMove
        for (int k = 0; k < 3; k++)
        {
            m_speed[k] *= 0.8f;
            m_hoverPhase[k] += m_hoverSpeed[k];
            m_travel[k] += m_speed[k] + std::sin(m_hoverPhase[k]) * 50.0f * m_turnAngle;
        }
        m_turnAngle = m_turnAngle * 0.95f + 0.05f;
        KeepOverFloor(world);
        if (Move() || m_looped)
        {
            if ((Rnd(world.Random()) & 3) == 0)
            {
                if (m_flags & 0x200)
                {
                    if (place[1] < player[1] && m_toPlayer2 > 9000000.0f && (Rnd(world.Random()) & 3) == 0 &&
                        Ceiling(world) > place[1] + 4000.0f)
                        return Set(RAUp);
                    if (place[1] > player[1] + 3000.0f && m_toPlayer2 > 9000000.0f && (Rnd(world.Random()) & 3) == 0)
                        return Set(RADown);
                }
                return Set(RAStep);
            }
        }
        Find(world);
        if ((m_flags & 0x200) && m_attackWait == 0 && Stays(world))
        {
            if (world.GameLevel() <= 1 && Rnd(world.Random()) % 10 > 4)
                m_attackWait = 30;
            if (m_attackWait == 0)
                return AirNext(world);
        }
        break;
    }
    }
    if (m_toPlayer2 < 16000000.0f && m_routeAngleAbs < 0.34906584f && place[1] - player[1] < 1000.0f)
        Set((Rnd(world.Random()) & 1) && m_toPlayer2 > 12250000.0f ? RAAttack : RACatch);
}

void Novistador::AFly(World& world)
{
    // A_Walk (at its target, 1.5-3x its motion's speed from over 10 m, else 0.5-1.5x, turned off its way up to 30 degrees from over
    // 6 m), A_Back (away, 0.5-1.5x, turned up to 30) and A_Step (a dodge to a side, the same); then the next air routine
    m_flags |= 0x840 | 0x40000;
    switch (step)
    {
    case 0:
        if (routine == RAWalk)
        {
            SetMotion(world, MotionFly, NoSequence, 5, Plain, sub);
            m_turnAngle = m_toPlayer2 > 100000000.0f ? Rand01(world.Random()) * 1.5f + 1.5f : Rand01(world.Random()) + 0.5f;
            m_jumpAngle = m_toPlayer2 > 36000000.0f ? Rand11(world.Random()) * 0.52359879f : 0.0f;
        }
        else
        {
            SetMotion(world, routine == RABack ? MotionABack : MotionAStep, NoSequence, 5,
                      routine == RAStep && (Rnd(world.Random()) & 1) ? MirroredPlain : Plain);
            m_turnAngle = Rand01(world.Random()) + 0.5f;
            m_jumpAngle = Rand11(world.Random()) * 0.52359879f;
        }
        m_speed = {};
        step++;
        [[fallthrough]];
    case 1:
        if (Fly(world, m_turnAngle, m_jumpAngle))
            AirNext(world);
        break;
    }
}

void Novistador::AUpDown(World& world)
{
    // A_Up (no higher than 2.5 m under the room over it) and A_Down: the motion's travel times 0.5-1x (A_Down's added to its own
    // root travel, as RE4 moves it both ways), toward the target; then the next air routine
    m_flags |= 0x840 | 0x40000;
    switch (step)
    {
    case 0:
        SetMotion(world, routine == RAUp ? MotionAUp : MotionADown, NoSequence, 5, Plain);
        m_turnAngle = Rand01(world.Random()) * 0.5f + 0.5f;
        step++;
        [[fallthrough]];
    case 1:
    {
        std::uint16_t ended = Fly(world, routine == RADown ? 1.0f + m_turnAngle : m_turnAngle, 0.0f);
        if (routine == RAUp)
        {
            float top = Ceiling(world) - 2500.0f;
            if (place[1] + m_travel[1] > top)
                m_travel[1] = top - place[1];
        }
        if (ended)
            AirNext(world);
        break;
    }
    }
}

void Novistador::ATurn(World& world)
{
    // A_Turn180: turning round in the air onto its target; then the next air routine
    m_flags |= 0x840 | 0x40000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionATurn, NoSequence, 5, (Rnd(world.Random()) & 1) ? Plain : MirroredPlain);
        m_turnAngle = Limit(facing + Pi);
        step++;
        [[fallthrough]];
    case 1:
    {
        float a = Muku(m_targetPlace, m_turnAngle, 0.0981747732f);
        m_turnAngle = Limit(m_turnAngle + a);
        facing = Limit(facing + a);
        KeepOverFloor(world);
        if (Move())
            AirNext(world);
        break;
    }
    }
}

void Novistador::AAttack(World& world)
{
    // A_Atk: the slash from the air (mirrored half the time), turned onto him 15 frames, its claws on the hit keys; its wait 30
    m_flags |= 0x840 | 0x40000 | 0x10000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionAAttack, SeqAAttack, 5, (Rnd(world.Random()) & 1) ? MirroredPlain : Plain);
        m_timer = 15;
        m_attackHit = false;
        world.Sound(8, SoundDive, &place);
        step++;
        [[fallthrough]];
    case 1:
    {
        if (m_timer)
        {
            m_timer--;
            TurnTo(world.PlayerPlace(), 0.0981747732f);
        }
        KeepOverFloor(world);
        if (motion.keyOld.free & 1)
        {
            int first = (motion.flags & Mirrored) ? 0xB : 7;
            for (int part = first; part < first + 3; part++)
                AttackCheck(world, 0, part);
        }
        if (Move())
        {
            m_attackWait = 30;
            AirNext(world);
        }
        break;
    }
    }
}

bool Novistador::AirCaught(World& world) const
{
    // em2dAirCatchCk: as em2dCatchCk, him from 1.5 m under it to 0.5 m over
    if (world.PlayerHurtNow() || world.PlayerLife() <= 0 || !(m_flags & 1) || world.PlayerHeld())
        return false;
    Vec3 v = Turned(Minus(world.PlayerPlace(), Plus(place, m_travel)), -facing);
    return v[1] >= -1500.0f && v[1] <= 500.0f && v[2] >= 0.0f && v[2] <= 1500.0f && v[0] > -600.0f && v[0] < 600.0f;
}

void Novistador::ACatch(World& world)
{
    // A_Catch: the dive at him (br_A_Catch: caught, half the time on his face, half knocked down); missed, its wait 30
    m_flags |= 0x840 | 0x10000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionFly, NoSequence, 5, Plain);
        world.Sound(8, SoundDive, &place);
        step++;
        [[fallthrough]];
    case 1:
        TurnTo(world.PlayerPlace(), 0.0981747732f);
        KeepOverFloor(world);
        if (Move())
        {
            m_attackWait = 30;
            AirNext(world);
        }
        break;
    }
}

void Novistador::ACatchKick(World& world)
{
    // A_CatchKick: the dive knocks him down (300; at his height, held 7 frames), then on into the air; its wait 30
    m_noHits = true;
    m_flags |= 0x840 | 0x10000;
    switch (step)
    {
    case 0:
        m_travel[1] += world.PlayerPlace()[1] - place[1];
        SetMotion(world, MotionKnock, NoSequence, 5, Plain);
        HoldPlayer(world, 0.0f, 0.0f, 1500.0f, World::HeldMotion::NoviKnocked);
        world.Sound(8, SoundGrab, &place);
        LifeDown(world, 300, false);
        m_timer = 7;
        step++;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            CatchMove(world);
            if (m_timer == 0)
                world.ReleasePlayer();
        }
        else if (Move())
        {
            m_attackWait = 30;
            AirNext(world);
        }
        break;
    }
}

void Novistador::DmAir(World& world)
{
    // Dm_Air: hit in the air, turned to the shot (from its front or back), the flinch; then a dodge
    m_flags |= 0x840 | 0x40000;
    switch (step)
    {
    case 0:
    {
        const std::uint32_t mirror = (Rnd(world.Random()) & 1) ? Plain : MirroredPlain;
        if (std::fabs(Muku(m_hit.from, facing, Pi)) < HalfPi)
        {
            facing = Limit(facing + Muku(m_hit.from, facing, Pi));
            SetMotion(world, MotionDmAirFront, NoSequence, 5, mirror);
        }
        else
        {
            facing = Limit(std::atan2(place[0] - m_hit.from[0], place[2] - m_hit.from[2]));
            SetMotion(world, MotionDmAirBack, NoSequence, 5, mirror);
        }
        world.Sound(8, SoundFlinch, &place);
        step++;
        [[fallthrough]];
    }
    case 1:
        KeepOverFloor(world);
        if (Move())
            Set(RAStep);
        break;
    }
}

void Novistador::DieAir(World& world)
{
    // Die_Air: shot down: turned to the shot, falling back from it (100 a frame) onto its back; then Die_Down
    m_flags |= 0x840;
    switch (step)
    {
    case 0:
        facing = Limit(std::atan2(m_hit.from[0] - place[0], m_hit.from[2] - place[2]));
        m_speed = Turned({0.0f, 0.0f, -100.0f}, facing);
        SetMotion(world, MotionFallBack, NoSequence, 0, Looping);
        world.Sound(8, SoundFlinch, &place);
        m_flags |= 0x4000;
        step++;
        [[fallthrough]];
    case 1:
        Fall(world, MotionLandBack, SeqLandBack, 4);
        break;
    case 4:
    case 5:
        step = 5;
        m_flags &= ~0x840u;
        if (Move())
            SetIn(3, RDieDown);
        break;
    default: break;
    }
}

// ---- walls and ceilings: its model's own frame (em->mat), set by the surface it walks ----

Vec3 Novistador::Apply(const Vec3& v) const
{
    return {m_frame.x[0] * v[0] + m_frame.y[0] * v[1] + m_frame.z[0] * v[2], m_frame.x[1] * v[0] + m_frame.y[1] * v[1] + m_frame.z[1] * v[2],
            m_frame.x[2] * v[0] + m_frame.y[2] * v[1] + m_frame.z[2] * v[2]};
}

Vec3 Novistador::Local(const Vec3& at) const
{
    Vec3 d = Minus(at, place);
    return {Dot(m_frame.x, d), Dot(m_frame.y, d), Dot(m_frame.z, d)};
}

float Novistador::Dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

Vec3 Novistador::Normalized(const Vec3& v)
{
    float l = std::sqrt(Length2(v));
    return l > 1e-6f ? Vec3{v[0] / l, v[1] / l, v[2] / l} : Vec3{0.0f, 1.0f, 0.0f};
}

// v turned about the unit `axis` by `angle` (PSMTXRotAxisRad)
static Vec3 TurnedAbout(const Vec3& v, const Vec3& axis, float angle)
{
    float c = std::cos(angle), s = std::sin(angle), d = axis[0] * v[0] + axis[1] * v[1] + axis[2] * v[2];
    Vec3 cross = {axis[1] * v[2] - axis[2] * v[1], axis[2] * v[0] - axis[0] * v[2], axis[0] * v[1] - axis[1] * v[0]};
    return {v[0] * c + cross[0] * s + axis[0] * d * (1 - c), v[1] * c + cross[1] * s + axis[1] * d * (1 - c),
            v[2] * c + cross[2] * s + axis[2] * d * (1 - c)};
}

void Novistador::TurnFrameLocal(int axis, float angle)
{
    // PSMTXConcat(mat, Rot(axis, angle)): turned about its own axis
    const Vec3 about = axis == 0 ? m_frame.x : axis == 1 ? m_frame.y : m_frame.z;
    m_frame.x = TurnedAbout(m_frame.x, about, angle);
    m_frame.y = TurnedAbout(m_frame.y, about, angle);
    m_frame.z = TurnedAbout(m_frame.z, about, angle);
}

void Novistador::TiltTo(const Vec3& normal, float rate)
{
    // its up axis turned toward `normal` by `rate` of the angle between (the axis their cross product), about the room's frame
    m_surface = true;
    Vec3 up = Normalized(m_frame.y);
    Vec3 axis = {up[1] * normal[2] - up[2] * normal[1], up[2] * normal[0] - up[0] * normal[2], up[0] * normal[1] - up[1] * normal[0]};
    float angle = std::acos(std::clamp(Dot(up, normal), -1.0f, 1.0f));
    if (angle > 0.001f && Length2(axis) > 1e-12f)
    {
        axis = Normalized(axis);
        m_frame.x = TurnedAbout(m_frame.x, axis, angle * rate);
        m_frame.y = TurnedAbout(m_frame.y, axis, angle * rate);
        m_frame.z = TurnedAbout(m_frame.z, axis, angle * rate);
    }
}

void Novistador::SetWallMatrix(World& world)
{
    // em2dSetWallMatrix: onto the surface along its normal (500 mm out to 2 m in), its up turned 0.3 of the way to it
    Vec3 now = Plus(place, m_travel), at, normal;
    Vec3 a = Plus(now, {m_wallNormal[0] * 500.0f, m_wallNormal[1] * 500.0f, m_wallNormal[2] * 500.0f});
    Vec3 b = Plus(now, {m_wallNormal[0] * -2000.0f, m_wallNormal[1] * -2000.0f, m_wallNormal[2] * -2000.0f});
    if (world.SceneryHit(a, b, at, normal))
    {
        m_travel = Minus(at, place);
        m_wallNormal = normal;
    }
    TiltTo(m_wallNormal, 0.3f);
}

bool Novistador::SetWallMatrix2(World& world, float rate)
{
    // em2dSetWallMatrix2: four probes round its feet (800 mm up to 600 mm down, 1.4 m out each way) give the surface's normal; its
    // up turned `rate` of the way to it; then onto the surface under it (700 mm either way), lifted by how far the normal turns
    // under it. False when it found no surface under it
    Vec3 now = Plus(place, m_travel), sum{};
    const Vec3 ends[4] = {{0.0f, -600.0f, 1400.0f}, {0.0f, -600.0f, -1400.0f}, {-1400.0f, -600.0f, 0.0f}, {1400.0f, -600.0f, 0.0f}};
    for (const Vec3& end : ends)
    {
        Vec3 at, normal;
        if (world.SceneryHit(Plus(now, Apply({0.0f, 800.0f, 0.0f})), Plus(now, Apply(end)), at, normal))
            sum = Plus(sum, normal);
    }
    if (sum[0] == 0.0f && sum[1] == 0.0f && sum[2] == 0.0f)
        sum[1] = 1.0f;
    m_wallNormal = Normalized(sum);
    TiltTo(m_wallNormal, rate);
    Vec3 at, normal;
    if (!world.SceneryHit(Plus(now, Apply({0.0f, 700.0f, 0.0f})), Plus(now, Apply({0.0f, -700.0f, 0.0f})), at, normal))
        return false;
    float lift = std::sin(std::acos(std::clamp(Dot(normal, m_wallNormal), -1.0f, 1.0f))) * 700.0f;
    m_travel = Plus(Minus(at, place), Apply({0.0f, lift, 0.0f}));
    return true;
}

void Novistador::SetFallMatrix()
{
    // em2dSetFallMatrix: falling off, its up eased back to straight up (0.2 a frame) to land feet first
    m_wallNormal = {0.0f, 1.0f, 0.0f};
    TiltTo(m_wallNormal, 0.2f);
}

std::uint16_t Novistador::SurfaceMove()
{
    // MotionMove with its model's matrix its own: the motion's root travel along its frame (MotionAddSpeed by em->mat); the root
    // turn left to the routine (the matrix isn't rebuilt from ang while it's on a surface). Its end, or a loop's going round (as
    // MotionMove's state is for a looping motion)
    Vec3 before = m_travel;
    float kept = facing;
    facing = 0.0f;
    std::uint16_t ended = Move();
    facing = kept;
    m_travel = Plus(before, Apply(Minus(m_travel, before)));
    return ended ? ended : static_cast<std::uint16_t>(m_looped ? Looped : 0);
}

bool Novistador::BodyTurn(Mat4& turn) const
{
    if (!m_surfaceLast)
        return false;
    // its frame against its facing's (RotY(-facing) * frame), as the runtime draws it turned by its facing
    Vec3 cols[3] = {Turned(m_frame.x, -facing), Turned(m_frame.y, -facing), Turned(m_frame.z, -facing)};
    turn = {};
    for (int r = 0; r < 3; r++)
    {
        for (int c = 0; c < 3; c++)
            turn[r][c] = cols[c][r];
    }
    turn[3][3] = 1.0f;
    return true;
}

float Novistador::PlayerDir(const Vec3& at) const
{
    // em2dGetPlDir: the way to `at` about its own up, in its frame
    Vec3 v = Local(at);
    return std::atan2(v[0], v[2]);
}

bool Novistador::WallWalkCheck(World& world)
{
    // em2dWallWalkCk (not a flyer): a wall 2 m ahead, or 2 m to a side 1.5 m up, from 500 mm up: up it (W_Walk, from the floor)
    if (type == 4)
        return false;
    const Vec3 a = Plus(place, Apply({0.0f, 500.0f, 0.0f}));
    const Vec3 ends[3] = {{0.0f, 500.0f, 2000.0f}, {2000.0f, 1500.0f, 0.0f}, {-2000.0f, 1500.0f, 1000.0f}};
    for (const Vec3& end : ends)
    {
        Vec3 at, normal;
        if (world.SceneryHit(a, Plus(place, Apply(end)), at, normal))
        {
            m_wallNormal = {0.0f, 1.0f, 0.0f};
            m_wallTarget = at;
            Set(RWWalk, 0, 1);
            return true;
        }
    }
    return false;
}

bool Novistador::WallFallCheck(World& world) const
{
    // em2dWallFallCk: no surface 500 mm ahead under it, nor behind it: the wall ends, it must drop
    Vec3 at, normal;
    if (world.SceneryHit(Plus(place, Apply({0.0f, 500.0f, 500.0f})), Plus(place, Apply({0.0f, -1000.0f, 500.0f})), at, normal))
        return false;
    return !world.SceneryHit(Plus(place, Apply({0.0f, -500.0f, 500.0f})), Plus(place, Apply({0.0f, -500.0f, -1000.0f})), at, normal);
}

bool Novistador::FallCheck(World& world)
{
    // em2dFallCk: the floor under it more than 250 mm down: off it (W_Fall)
    float floor;
    if (!world.FloorHeight(place, floor) || floor > place[1] - 250.0f)
        return false;
    m_wallNormal = {0.0f, 1.0f, 0.0f};
    Set(RWFall);
    return true;
}

bool Novistador::ToCeilingCheck(World& world)
{
    // em2dToCeilingCk (not a flyer), half the time: a ceiling within 8 m over it (from 500 mm up): up to it (ToCeiling)
    if (type == 4 || (Rnd(world.Random()) & 1))
        return false;
    Vec3 at, normal;
    if (!world.SceneryHit(Plus(place, {0.0f, 500.0f, 0.0f}), Plus(place, {0.0f, 8000.0f, 0.0f}), at, normal))
        return false;
    Set(RToCeiling);
    return true;
}

bool Novistador::DownJumpCheck(World& world)
{
    // em2dDownJumpCk: on its back, not a flyer, half the time, with a ceiling within 8 m over it: up to it from its back (DownJump)
    if (!(m_flags & 0x4000) || type == 4 || (Rnd(world.Random()) & 1))
        return false;
    Vec3 at, normal;
    if (!world.SceneryHit(Plus(place, {0.0f, 500.0f, 0.0f}), Plus(place, {0.0f, 8000.0f, 0.0f}), at, normal))
        return false;
    Set(RDownJump);
    return true;
}

bool Novistador::WallOverCheck(World& world)
{
    // em2dWallOverCk: held back (stuckCnt 18 in 20), not a flyer, a wall a metre ahead within 30 degrees of square on: over it
    if (m_stuck % 20 != 18 || type == 4)
        return false;
    Vec3 at, normal;
    if (!world.SceneryHit(Plus(place, Apply({0.0f, 500.0f, 0.0f})), Plus(place, Apply({0.0f, 500.0f, 1000.0f})), at, normal))
        return false;
    float angle = std::atan2(-normal[0], -normal[2]);
    if (std::fabs(Muku2(facing, angle, Pi)) > 0.52359879f)
        return false;
    m_jumpAngle = angle;
    Set(RWallOver);
    return true;
}

bool Novistador::FallCaught(World& world) const
{
    // em2dFallCatchCk: dropping onto him: within 1.5 m (flat), from 200 mm under his feet to 2 m over them, he free
    if (world.PlayerHurtNow() || world.PlayerLife() <= 0 || !(m_flags & 1) || world.PlayerHeld() || m_toPlayer2 > 2250000.0f)
        return false;
    float dy = place[1] + m_travel[1] - world.PlayerPlace()[1];
    return dy <= 2000.0f && dy >= -200.0f;
}

void Novistador::UpOnto(World& world, int motionNumber, int sequence, bool flipX)
{
    // DownJump and ToCeiling: the leap up; airborne 10 frames on, until a surface 1 m over its way is struck: onto it upside down
    // (turned half about its x or z), the landing, then along the ceiling (W_Walk, or W_Turn180 when he's behind)
    m_flags |= 0x100;
    switch (step)
    {
    case 0:
        SetMotion(world, motionNumber, sequence, 5, Plain);
        m_timer = 10;
        step++;
        [[fallthrough]];
    case 1:
    {
        if (m_timer)
        {
            m_timer--;
            m_flags |= 0x400;
        }
        else
        {
            m_flags |= 0x40;
            m_noHits = true;
        }
        Vec3 from = Plus(place, m_travel);
        Move();
        Vec3 to = Plus(place, m_travel), at, normal;
        if (!world.SceneryHit(Plus(from, {0.0f, 1000.0f, 0.0f}), Plus(to, {0.0f, 1000.0f, 0.0f}), at, normal))
            break;
        m_travel[1] = at[1] - place[1];
        m_frame = {Turned({1.0f, 0.0f, 0.0f}, facing), {0.0f, 1.0f, 0.0f}, Turned({0.0f, 0.0f, 1.0f}, facing)};
        TurnFrameLocal(flipX ? 0 : 2, Pi);
        m_surface = true;
        step++;
        [[fallthrough]];
    }
    case 2:
        Landed(world);
        m_wallNormal = {0.0f, -1.0f, 0.0f};
        SetMotion(world, MotionLand, NoSequence, 0, Looping);
        step++;
        [[fallthrough]];
    case 3:
    {
        m_flags |= 0x120;
        Vec3 him = Local(world.PlayerPlace());
        SetWallMatrix2(world, 1.0f);
        if (SurfaceMove())
        {
            m_wallNormal = {0.0f, -1.0f, 0.0f};
            Set(him[2] < -500.0f ? RWTurn : RWWalk);
        }
        break;
    }
    }
}

void Novistador::WallOver(World& world)
{
    // WallOver: turning square onto the low wall, then up and over it with its feet on the surfaces (SetWallMatrix2 0.4); 30
    // frames on, once on a floor again (its normal over 0.7 up), its facing its frame's and Turn or Walk
    m_flags |= 0x100;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionClimb, SeqClimb, 10, Looping);
        step++;
        [[fallthrough]];
    case 1:
        facing = Limit(facing + Muku2(facing, m_jumpAngle, 0.392699093f));
        Move();
        if (m_looped)
            step++;
        break;
    case 2:
        SetMotion(world, MotionClimb, SeqClimb, 10, Looping);
        m_timer = 30;
        step++;
        [[fallthrough]];
    case 3:
        m_flags |= 0x20;
        SetWallMatrix2(world, 0.4f);
        SurfaceMove();
        if (m_timer)
            m_timer--;
        else if (m_wallNormal[1] > 0.7f)
        {
            m_surface = false;
            facing = std::atan2(m_frame.z[0], m_frame.z[2]);
            Set(m_targetAngleAbs > Deg120 ? RTurn : RWalk);
        }
        break;
    }
}

void Novistador::WWait(World& world)
{
    // W_Wait: still on the wall or the ceiling; it finds him within 7 m; then, its attack wait out, along (W_Walk), or round when
    // he's 8 m behind it (W_Turn180)
    m_flags |= 0x120;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionCrouch, NoSequence, 30, Looping);
        step++;
        [[fallthrough]];
    case 1:
    {
        Vec3 him = Local(world.PlayerPlace());
        SetWallMatrix2(world, 0.4f);
        SurfaceMove();
        if (!(m_flags & 0x200))
        {
            if (m_toPlayer2 < 49000000.0f)
                m_flags |= 0x200;
        }
        else if (m_attackWait == 0)
            Set(RWWalk);
        else if (him[2] < -8000.0f)
            Set(RWTurn);
        break;
    }
    }
}

void Novistador::WWalk(World& world)
{
    // W_Walk: along the wall or the ceiling, turning (0.098 a frame) to where it climbed for 1-2 s (r_no_3), else to his head; after
    // 8-11 of its walk's loops on a floor or a ceiling, a wait (W_Wait, 30-59 frames' attack wait). Him in front of it within 2 m
    // (in its frame, 0-2.2 m up): on a floor the slash (Atk), on the ceiling within 500 mm the spit or the drop, on a wall the slash
    // (W_Atk). Over him on the ceiling: the spit (within 4 m, half the time) or the drop; walked long, going home, a wall ending
    // or the room's no-climb point: the drop (W_Fall); round when he's 8 m behind; on a floor beside him: the hop back
    m_flags |= 0x120;
    Vec3 him = Local(Plus(world.PlayerPlace(), {0.0f, 1800.0f, 0.0f}));
    switch (step)
    {
    case 0:
        SetMotion(world, MotionClimb, SeqClimb, 10, Looping);
        m_walkMode = static_cast<int>(Rnd(world.Random()) & 3);
        if (sub)
        {
            m_turnAngle = PlayerDir(m_wallTarget);
            m_timer = static_cast<int>(Rnd(world.Random()) % 60) + 60;
        }
        else
        {
            m_timer = 0;
            m_turnAngle = m_plDir;
        }
        m_timer8 = static_cast<int>(Rnd(world.Random()) & 3) + 8;
        step++;
        [[fallthrough]];
    case 1:
    {
        float angle;
        if (m_timer)
        {
            m_timer--;
            angle = Muku2(0.0f, m_turnAngle, 0.0981747732f);
            m_turnAngle -= angle;
        }
        else
        {
            angle = Muku2(0.0f, m_plDir, 0.0981747732f);
            m_plDir -= angle;
        }
        TurnFrameLocal(1, angle);
        SetWallMatrix2(world, 0.4f);
        if (SurfaceMove())
        {
            if (m_timer8)
                m_timer8--;
            else if (m_wallNormal[1] > 0.9f || m_wallNormal[1] < -0.9f)
            {
                m_attackWait = static_cast<int>(Rnd(world.Random()) % 30) + 30;
                Set(RWWait);
                break;
            }
        }
        const float up = m_wallNormal[1];
        const Vec3 player = world.PlayerPlace();
        if ((m_flags & 1) && him[0] > -300.0f && him[0] < 300.0f && him[1] > 0.0f && him[1] < 2200.0f && him[2] > 0.0f && him[2] < 2000.0f)
        {
            if (up > 0.9f)
            {
                if (!(m_flags & 0x200000))
                {
                    LeaveSurface();
                    Set(RAttack);
                    break;
                }
            }
            else if (m_toPlayer2 < 250000.0f && up < -0.9f)
            {
                Set(std::fabs(place[1] - player[1]) < 4000.0f ? RWPoison : RWFall);
                break;
            }
            else if (up < -0.9f || (up > -0.1f && up < 0.1f))
            {
                Set(RWAttack);
                break;
            }
        }
        if (up < -0.9f && m_toPlayer2 < 250000.0f)
            Set(std::fabs(place[1] - player[1]) < 4000.0f && Rnd(world.Random()) % 10 > 4 ? RWPoison : RWFall);
        else if ((m_flags & 0x2000) || (m_flags & 0x8000))
            Set(RWFall);
        else
        {
            if (him[2] < -8000.0f)
                Set(RWTurn);
            if (WallFallCheck(world))
                Set(RWFall);
            else if (up > 0.9f && m_toPlayer2 < 1440000.0f && std::fabs(place[1] - player[1]) < 500.0f && m_routeAngleAbs > Deg60 &&
                     m_routeAngleAbs < Deg110)
            {
                LeaveSurface();
                Set(RBackJump);
            }
        }
        break;
    }
    }
    m_attackCount++;
}

void Novistador::LeaveSurface()
{
    // its facing its frame's way ahead, its matrix the facing's again (on a floor)
    facing = std::atan2(m_frame.z[0], m_frame.z[2]);
    m_surface = false;
}

void Novistador::WAttack(World& world)
{
    // W_Atk: the slash from the wall (high when he's 1 m up its frame, else low), its claws on the hit keys (em2d_atk_info's
    // wall kind); hit, a wait (W_Wait); missed, on along (W_Walk)
    m_flags |= 0x20;
    switch (step)
    {
    case 0:
        if (Local(world.PlayerPlace())[1] > 1000.0f)
            SetMotion(world, MotionWallAttackHigh, SeqWallAttackHigh, 10, Plain);
        else
            SetMotion(world, MotionWallAttackLow, SeqWallAttackLow, 10, Plain);
        m_timer = 10;
        m_attackCount = 0;
        m_attackHit = false;
        step++;
        [[fallthrough]];
    case 1:
        SetWallMatrix2(world, 0.4f);
        if (SurfaceMove())
        {
            if (m_attackHit)
            {
                SetAttackWait(world, 100, 75, 60, 45, 30);
                Set(RWWait);
            }
            else
                Set(RWWalk);
            break;
        }
        if (motion.keyOld.free & 1)
        {
            int first = (motion.flags & Mirrored) ? 0xB : 7;
            for (int part = first; part < first + 3; part++)
                AttackCheck(world, 1, part);
        }
        break;
    }
}

void Novistador::WPoison(World& world)
{
    // W_AtkPoison: the poison drawn up 30 frames, then spat (frame 23 of its spit, dropping from it: em2dSetPoison type 1); then
    // a wait (W_Wait)
    m_flags |= 0x20 | 0x10000;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionCrouch, NoSequence, 10, Looping);
        m_poisonSound = world.Sound(8, SoundPoison, &place);
        m_timer = 30;
        step++;
        [[fallthrough]];
    case 1:
        SetWallMatrix2(world, 0.4f);
        SurfaceMove();
        if (m_timer)
            m_timer--;
        else
            step++;
        break;
    case 2:
        SetMotion(world, MotionPoison, SeqPoison, 10, Plain);
        m_timer = 10;
        m_attackCount = 0;
        m_damageTotal = (Rnd(world.Random()) & 1) ? 200 : 0;
        m_poisonWait = static_cast<int>(Rnd(world.Random()) % 150) + 300;
        step++;
        [[fallthrough]];
    case 3:
        SetWallMatrix2(world, 0.4f);
        if (SurfaceMove())
        {
            SetAttackWait(world, 100, 75, 60, 45, 30);
            m_damageTotal = 0;
            Set(RWWait);
        }
        else if (motion.sequenceFrame > 22.7f && motion.sequenceFrame < 23.3f)
        {
            world.StopSound(m_poisonSound);
            Vec3 root = PartPlace(Root);
            world.Sound(8, SoundSpit, &root);
            world.Release(SpitOf(PartPlace(Mouth), {0.0f, 0.0f, 0.0f}, 0x2D));
        }
        break;
    }
}

void Novistador::WTurn(World& world)
{
    // W_Turn180: turning round on the surface by its motion's root turn about its own up; then a wait
    m_flags |= 0x120;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionTurn, SeqTurn, 5, Plain);
        step++;
        [[fallthrough]];
    case 1:
    {
        float before = facing;
        Vec3 travel = m_travel;
        facing = 0.0f;
        std::uint16_t ended = Move();
        float turn = facing;
        facing = before;
        m_travel = Plus(travel, Apply(Minus(m_travel, travel)));
        TurnFrameLocal(1, turn);
        SetWallMatrix2(world, 0.4f);
        if (ended)
            Set(RWWait);
        break;
    }
    }
}

void Novistador::WallFall(World& world, int next)
{
    // EM2D_WALL_FALL: its speed (twice, 20 more down a frame) until the floor: landed, its facing its frame's way, the landing (step
    // 6); else falling feet first
    m_travel = Plus(m_travel, m_speed);
    m_speed[1] -= 20.0f;
    m_travel = Plus(m_travel, m_speed);
    float floor;
    Vec3 at = Plus(place, m_travel);
    if (world.FloorHeight(at, floor) && at[1] < floor)
    {
        m_travel[1] = floor - place[1];
        LeaveSurface();
        Landed(world);
        SetMotion(world, MotionLand, NoSequence, 5, Plain);
        Move();
        step = 6;
        return;
    }
    SetFallMatrix();
    if (next >= 0)
    {
        if (SurfaceMove())
            step = next;
        return;
    }
    SurfaceMove();
    if (FallCaught(world))
    {
        // onto him: on his face half the time, or when he's down to 299, else knocked down
        m_travel[1] = world.PlayerPlace()[1] - place[1];
        LeaveSurface();
        m_noHits = true;
        Set((Rnd(world.Random()) & 1) || world.PlayerLife() <= 299 ? RJumpAttackHit : RJumpKickHit);
    }
}

void Novistador::WFall(World& world)
{
    // W_Fall: off the wall or the ceiling (from a floor, a hop up and ahead, else out along its normal at 150 a frame), clinging 6
    // frames, then falling (onto him if he's under it), landed, Turn or Walk
    m_flags |= 0x140;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionWallFall, SeqWallFall, 5, Plain);
        if (m_wallNormal[1] > 0.9f)
            m_speed = Apply({0.0f, 80.0f, 80.0f});
        else
            m_speed = {m_wallNormal[0] * 150.0f, m_wallNormal[1] * 150.0f, m_wallNormal[2] * 150.0f};
        m_timer = 6;
        world.Sound(8, SoundDive, &place);
        step++;
        [[fallthrough]];
    case 1:
        m_flags |= 0x1000;
        if (m_timer)
        {
            m_timer--;
            SetWallMatrix2(world, 0.4f);
            SurfaceMove();
            if (m_timer == 0)
                step++;
            break;
        }
        WallFall(world, 2);
        break;
    case 2:
        SetMotion(world, MotionWallFallLoop, NoSequence, 5, Looping);
        step++;
        [[fallthrough]];
    case 3:
        m_flags |= 0x1000;
        WallFall(world, -1);
        break;
    case 6:
    case 7:
        step = 7;
        m_flags &= ~0x40u;
        if (Move())
            Set(m_targetAngleAbs > Deg120 ? RTurn : RWalk);
        break;
    default: break;
    }
}

void Novistador::CWait(World& world)
{
    // C_Wait: hanging from the ceiling (set 2); dropped when its placement's flag bit 0 is set, or he comes within 3 m (5 m while
    // he runs)
    m_flags |= 0x180;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionHang, NoSequence, 30, Looping);
        step++;
        [[fallthrough]];
    case 1:
        SurfaceMove();
        if ((flag & 1) || m_toPlayer2 < (world.PlayerRunning() ? 25000000.0f : 9000000.0f))
        {
            m_flags |= 0x200;
            Set(RCFall);
        }
        break;
    }
}

void Novistador::CFall(World& world)
{
    // C_Fall: letting go of the ceiling, then dropping (200 a frame and 20 more, twice a frame) feet first, onto him if he's under it
    // (his face half the time or when he's down to 299, else knocked down); landed, Turn or Walk
    m_flags |= 0x40;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionCeilingFall, NoSequence, 5, Plain);
        m_timer = 6;
        world.Sound(8, SoundDive, &place);
        step++;
        [[fallthrough]];
    case 1:
        m_flags |= 0x1000;
        if (SurfaceMove())
            step++;
        break;
    case 2:
        SetMotion(world, MotionWallFallLoop2, NoSequence, 5, Looping);
        m_speed = {0.0f, -200.0f, 0.0f};
        step++;
        [[fallthrough]];
    case 3:
        m_flags |= 0x1000;
        WallFall(world, -1);
        break;
    case 6:
    case 7:
        step = 7;
        if (Move())
            Set(m_targetAngleAbs > Deg120 ? RTurn : RWalk);
        break;
    default: break;
    }
}

void Novistador::DmWall(World& world)
{
    // Dm_Wall (and Die_Wall, dying): shot off the wall: 700 mm out from it, turned over, falling out from it (100 a frame) onto its
    // back; then WakeupWait, or Die_Down dead
    m_flags |= 0x40;
    switch (step)
    {
    case 0:
        m_speed = {m_wallNormal[0] * 100.0f, m_wallNormal[1] * 100.0f, m_wallNormal[2] * 100.0f};
        m_travel = Plus(m_travel, {m_wallNormal[0] * 700.0f, m_wallNormal[1] * 700.0f, m_wallNormal[2] * 700.0f});
        TurnFrameLocal(0, Pi);
        m_surface = true;
        SetMotion(world, MotionFallBack2, NoSequence, 0, Looping);
        if (group == 2)
            world.Sound(8, SoundFlinch, &place);
        m_flags |= 0x4000;
        step++;
        [[fallthrough]];
    case 1:
        DownFall(world, 2);
        break;
    case 2:
    case 3:
        step = 3;
        m_flags &= ~0x40u;
        if (Move())
        {
            if (hp > 0)
                Set(RWakeupWait);
            else
                SetIn(3, RDieDown);
        }
        break;
    default: break;
    }
}

void Novistador::DownFall(World& world, int next)
{
    // EM2D_DM_FALL / EM2D_DIE_FALL off a surface: its speed (twice, 20 more down a frame) to the floor, landing on its back
    m_speed[1] -= 20.0f;
    m_travel = Plus(m_travel, Plus(m_speed, m_speed));
    m_airborne = true;
    float floor;
    Vec3 at = Plus(place, m_travel);
    if (world.FloorHeight(at, floor) && at[1] < floor)
    {
        m_travel[1] = floor - place[1];
        LeaveSurface();
        SetMotion(world, MotionLandBack, SeqLandBack, 5, Plain);
        Move();
        world.Sound(8, 5, &place);
        step = next;
        return;
    }
    SetFallMatrix();
    SurfaceMove();
}

void Novistador::DmCeiling(World& world)
{
    // Dm_Ceiling (and Die_Ceiling, dying): shot off the ceiling: its fall from it; once its root is under the floor's height,
    // landed on its back, else from the motion's end dropping (200 a frame) onto its back; then WakeupWait, or Die_Down dead
    m_flags |= 0x40;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionDmCeiling, NoSequence, 0, Looping);
        if (group == 2)
            world.Sound(8, SoundFlinch, &place);
        m_flags |= 0x4000;
        step++;
        [[fallthrough]];
    case 1:
    {
        std::uint16_t ended = SurfaceMove();
        Vec3 root = Plus(PartPlace(Root), m_travel);
        float floor;
        if (world.FloorHeight(root, floor) && root[1] < floor)
        {
            m_travel[1] = floor - place[1];
            LeaveSurface();
            SetMotion(world, MotionLandBack, SeqLandBack, 5, Plain);
            Move();
            Landed(world);
            step = 4;
        }
        else if (ended || m_looped)
            step++;
        break;
    }
    case 2:
        m_speed = {0.0f, -200.0f, 0.0f};
        m_travel[1] = PartPlace(Root)[1] - 250.0f - place[1];
        SetMotion(world, MotionFallBack2, NoSequence, 0, Looping);
        step++;
        [[fallthrough]];
    case 3:
        DownFall(world, 4);
        break;
    case 4:
    case 5:
        step = 5;
        if (Move())
        {
            if (hp > 0)
                Set(RWakeupWait);
            else
                SetIn(3, RDieDown);
        }
        break;
    default: break;
    }
}

void Novistador::DieCeiling(World& world)
{
    // Die_Ceiling: dead on the ceiling: a metre down from it, turned round, dropping (200 a frame) onto its back; then Die_Down
    m_flags |= 0x40;
    switch (step)
    {
    case 0:
        m_speed = {0.0f, -200.0f, 0.0f};
        m_travel[1] -= 1000.0f;
        TurnFrameLocal(1, Pi);
        m_surface = true;
        SetMotion(world, MotionFallBack2, NoSequence, 0, Looping);
        m_flags |= 0x4000;
        step++;
        [[fallthrough]];
    case 1:
        DownFall(world, 2);
        break;
    case 2:
    case 3:
        step = 3;
        if (Move())
            SetIn(3, RDieDown);
        break;
    default: break;
    }
}

void Novistador::WWalkTest(World& world)
{
    // W_WalkTest (set 5): RE4's test of its wall walk: its climb on along whatever surface is under it, for good
    m_flags |= 0x120;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionClimb, SeqClimb, 10, Looping);
        step++;
        [[fallthrough]];
    case 1:
        SetWallMatrix2(world, 0.4f);
        SurfaceMove();
        break;
    }
}
}  // namespace re4
