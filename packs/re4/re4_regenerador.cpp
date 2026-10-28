// Resident Evil 4's em36, the Regenerador (re4_regenerador.h). The routine numbers (r_no_1), motion numbers (the decomp's, in em36's
// archive) and constants are em36.cpp's; distances there are squared millimetres
#include "re4_regenerador.h"

#include "re4_effects.h"
#include "re4_math.h"

#include <algorithm>
#include <cmath>

namespace re4
{
namespace
{
namespace fx = effects;

// em36's routines (r_no_1 of r_no_0 1: Em36_R1_move_tbl), damage (r_no_0 2: Em36_R2_move_tbl) and death (r_no_0 3)
enum Routine
{
    RWait = 0,
    RWalk = 1,
    RDash = 2,
    RTurn = 3,
    RJumpDown = 4,
    RFenceOver = 5,
    RThreat = 6,
    RCrash = 7,
    RAttack = 8,
    RSpineAttack = 9,
    RCatch = 0xA,
    RCatchHit = 0xB,
    RLongCatch = 0xC,
    RLongCatchHit = 0xD,
    RSpineCatchHit = 0xE,
    RLostCatch = 0xF,
    RFloorWait = 0x10,
    RFloorWalk = 0x11,
    RFloorTurn = 0x12,
    RFloorSpineAttack = 0x13,
    RFloorCatch = 0x14,
    RFloorCatchHit = 0x15,
    RWakeup = 0x16,
    RRegrowArm = 0x17,
    RRegrowArmLying = 0x18,
    RRegrowFoot = 0x19,
};
enum Damage
{
    DNormal = 0,
    DBig = 1,
    DWeak = 2,
    DDown = 3,
    DDownWeak = 4,
    DDownJump = 5,
};
enum Die
{
    XNormal = 0,
    XDown = 1,
};
constexpr int Em36Effects = 45;     // EFF_EM36
// The limbs (em36GetDmPosType, flags2 and atkTimer's order): their flags2 bits
enum Limb
{
    Torso = 0,
    Head = 1,
    RightArm = 2,
    LeftArm = 3,
    RightLeg = 4,
    LeftLeg = 5,
    Body = 6,     // em36PartsSet's 6: the body, swapped for the death's
};
constexpr std::uint32_t LimbBits[6] = {0x20, 0x10, 1, 2, 4, 8};
// em36LostParts: each limb's burst effects (its EFF_EM36 sets) as it goes
constexpr int LimbBursts[6][2] = {{1, 0x3B}, {0x12, -1}, {0x1B, 0x35}, {0x1C, 0x36}, {0x1D, 0x37}, {0x1E, 0x38}};
constexpr int RegrowFrames = 450;
constexpr float SixMetres2 = 36000000.0f;

// YarareAdd's hit capsules (em36_R0_Init): a part's (parts_no: its bone + 1) offset, radius and length along its y (or x)
struct Capsule
{
    float x, y, z, radius, length;
    int part;
    bool alongX;
};
constexpr Capsule Capsules[21] = {
    {35.0f, -150.0f, 70.0f, 180.0f, 50.0f, 3, false},   // hit[5]
    {-35.0f, -150.0f, 70.0f, 180.0f, 50.0f, 3, false},
    {50.0f, 0.0f, 0.0f, 180.0f, 0.0f, 3, false},
    {-50.0f, 0.0f, 0.0f, 180.0f, 0.0f, 3, false},
    {70.0f, 125.0f, -60.0f, 130.0f, 0.0f, 3, false},
    {-70.0f, 125.0f, -60.0f, 130.0f, 0.0f, 3, false},   // hit[10]
    {50.0f, -100.0f, 0.0f, 180.0f, 0.0f, 0x12, false},
    {-50.0f, -100.0f, 0.0f, 180.0f, 0.0f, 0x12, false},
    {0.0f, 0.0f, 0.0f, 95.0f, 100.0f, 4, false},
    {0.0f, 10.0f, 30.0f, 110.0f, 80.0f, 5, false},
    {0.0f, 50.0f, -20.0f, 110.0f, 35.0f, 5, false},     // hit[15]
    {-10.0f, -300.0f, 20.0f, 130.0f, 200.0f, 0x13, false},
    {0.0f, -500.0f, 0.0f, 85.0f, 550.0f, 0x14, false},
    {10.0f, -300.0f, 20.0f, 130.0f, 200.0f, 0x17, false},
    {0.0f, -500.0f, 0.0f, 85.0f, 550.0f, 0x18, false},
    {-80.0f, 0.0f, 0.0f, 95.0f, 80.0f, 7, true},        // hit[20]
    {-110.0f, 5.0f, 0.0f, 80.0f, 130.0f, 8, true},
    {-230.0f, 5.0f, 5.0f, 78.0f, 200.0f, 9, true},
    {-200.0f, 10.0f, 10.0f, 60.0f, 150.0f, 0xA, true},
    {-50.0f, -10.0f, 15.0f, 80.0f, 0.0f, 0xB, true},
    {0.0f, 0.0f, 0.0f, 95.0f, 80.0f, 0xD, true},        // hit[25] (its x the other way: the left arm's own frame)
};
constexpr Capsule LeftArmCapsules[4] = {
    {-20.0f, 5.0f, 0.0f, 80.0f, 130.0f, 0xE, true},
    {30.0f, 5.0f, 5.0f, 78.0f, 200.0f, 0xF, true},
    {50.0f, 10.0f, 10.0f, 60.0f, 150.0f, 0x10, true},
    {50.0f, -10.0f, 15.0f, 80.0f, 0.0f, 0x11, true},
};
// em36YarareCk: which capsules a lost limb switches off (by the capsule's index in Capsules, and LeftArmCapsules after them)
int CapsuleLimb(int index)
{
    switch (index)
    {
    case 0: case 1: return Torso;                       // hit[5], hit[6]
    case 8: case 9: case 10: return Head;               // hit[13]-hit[15]
    case 16: case 17: case 18: case 19: return RightArm;// hit[21]-hit[24]
    case 21: case 22: case 23: case 24: return LeftArm; // hit[26]-hit[29]
    case 12: return RightLeg;                           // hit[17]
    case 14: return LeftLeg;                            // hit[19]
    default: return -1;
    }
}
// em36_weak_parts / em36_weak_pos: the weak points' bones and offsets (YarareAdd's 100 mm spheres)
constexpr int WeakBones[5] = {3, 2, 0x2D, 0, 2};
constexpr Vec3 WeakOffsets[5] = {{-129.0f, -59.0f, 146.0f}, {121.0f, -30.0f, 234.0f}, {-130.0f, 43.0f, 214.0f},
                                 {138.0f, -65.0f, 190.0f}, {97.0f, -65.0f, -182.0f}};
constexpr float WeakRadius = 100.0f;

Vec3 Applied(const Mat4& m, const Vec3& v)
{
    return {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2] + m[0][3], m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2] + m[1][3],
            m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2] + m[2][3]};
}

float Dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// The square of the nearest approach of the line from `from` along unit `d` (ahead only) to the segment a-b, and how far along
// the line it is
float LineToSegment2(const Vec3& from, const Vec3& d, const Vec3& a, const Vec3& b, float& along)
{
    Vec3 u = Minus(b, a), w = Minus(from, a);
    float uu = Dot(u, u), ud = Dot(u, d), uw = Dot(u, w), dw = Dot(d, w);
    float den = uu - ud * ud;
    float s = 0.0f, t = 0.0f;   // s on the segment (0..1), t along the line
    if (uu < 1e-6f)
        t = -dw;
    else if (den > 1e-6f)
    {
        s = std::clamp((uw - ud * dw) / den, 0.0f, 1.0f);
        t = s * ud - dw;
    }
    else
        t = -dw;
    t = std::max(t, 0.0f);
    s = uu < 1e-6f ? 0.0f : std::clamp((Dot(u, Plus(w, Vec3{d[0] * t, d[1] * t, d[2] * t}))) / uu, 0.0f, 1.0f);
    Vec3 p = Plus(from, Vec3{d[0] * t, d[1] * t, d[2] * t}), q = Plus(a, Vec3{u[0] * s, u[1] * s, u[2] * s});
    along = t;
    return Length2(Minus(p, q));
}
}  // namespace

// ---- its parts -------------------------------------------------------------------------------------------------------------

Vec3 Regenerador::PartWorld(int bone) const
{
    if (pose.size() <= static_cast<std::size_t>(bone))
        return place;
    const Mat4& m = pose[static_cast<std::size_t>(bone)];
    return Plus(place, Turned({m[0][3], m[1][3], m[2][3]}, facing));
}

bool Regenerador::SetShown(int set) const
{
    // set 2n+1 limb n whole, 2n+2 its stump (re4_as_enemy.py's REGEN_SETS); the limbs past the torso, head, arms and legs drawn
    // whole while the body (6) is
    if (set < 1 || set > 14)
        return true;
    int limb = (set - 1) / 2;
    bool stump = (set - 1) % 2 == 1;
    return m_limbLost[static_cast<std::size_t>(limb)] == stump;
}

Regenerador::PartHit Regenerador::PartOf(const Vec3& from, const Vec3& direction) const
{
    // DamageYarare: the capsules switched on (em36YarareCk: a lost limb's are off; the weak points' only through the thermal scope,
    // which the caller asks), the one the line meets nearest along it; met by none, the one nearest the line
    PartHit best;
    float bestAlong = 1e30f, bestMiss = 1e30f;
    bool met = false;
    auto consider = [&](const Vec3& a, const Vec3& b, float radius, PartHit what) {
        float along = 0;
        float d2 = LineToSegment2(from, direction, a, b, along);
        bool in = d2 <= radius * radius;
        if (in && (!met || along < bestAlong))
        {
            met = true;
            bestAlong = along;
            best = what;
        }
        else if (!met && d2 - radius * radius < bestMiss)
        {
            bestMiss = d2 - radius * radius;
            best = what;
        }
    };
    auto capsule = [&](const Capsule& c, int index) {
        int limb = CapsuleLimb(index);
        if (limb >= 0 && (m_flags2 & LimbBits[limb]))
            return;
        std::size_t bone = static_cast<std::size_t>(c.part - 1);
        if (bone >= pose.size())
            return;
        Mat4 m = pose[bone];
        Vec3 a = Applied(m, {c.x, c.y, c.z});
        Vec3 b = Applied(m, c.alongX ? Vec3{c.x + c.length, c.y, c.z} : Vec3{c.x, c.y + c.length, c.z});
        consider(Plus(place, Turned(a, facing)), Plus(place, Turned(b, facing)), c.radius, {c.part, -1});
    };
    if (!(m_flags2 & LimbBits[Torso]))
    {
        // YarareInit's own capsule, on part 2 (the torso's: off with it, as em36YarareCk's hitInfo)
        static constexpr Capsule Middle{0.0f, 30.0f, 40.0f, 190.0f, 50.0f, 2, false};
        capsule(Middle, -1);
    }
    for (int i = 0; i < 21; i++)
        capsule(Capsules[i], i);
    for (int i = 0; i < 4; i++)
        capsule(LeftArmCapsules[i], 21 + i);
    for (int i = 0; i < 5; i++)
    {
        if (weakLife[static_cast<std::size_t>(i)] <= 0 || pose.size() <= static_cast<std::size_t>(WeakBones[i]))
            continue;
        Vec3 at = Plus(place, Turned(Applied(pose[static_cast<std::size_t>(WeakBones[i])], WeakOffsets[i]), facing));
        // the weak points are met before the body they sit on: a shot that passes through one hits it
        float along = 0;
        if (LineToSegment2(from, direction, at, at, along) <= WeakRadius * WeakRadius && (!met || along <= bestAlong + 200.0f))
        {
            met = true;
            bestAlong = along;
            best = {1, i};
        }
    }
    return best;
}

// ---- a frame -----------------------------------------------------------------------------------------------------------

bool Regenerador::Moved() { return Move() != 0 || m_looped; }

Vec3 Regenerador::PlayerAhead(World& world, float frames) const
{
    Vec3 p = world.PlayerPlace();
    return {p[0] + m_playerPace[0] * frames, p[1], p[2] + m_playerPace[2] * frames};
}

void Regenerador::Route(World& world)
{
    // em36RouteCk: the way to the player (RE4's route; here straight at him) and how far it would turn to it; the lines to him at
    // 1300 mm (a way found, 1; the enemies' collision too, 0x1000) and at 500 (the room's, 0x800)
    if (hp <= 0)
        return;
    Vec3 player = world.PlayerPlace();
    m_target = player;
    m_targetAngle = Muku(player, facing, Pi);
    m_targetAngleAbs = std::fabs(m_targetAngle);
    float dx = player[0] - place[0], dz = player[2] - place[2];
    m_toPlayer2 = dx * dx + dz * dz;
    if (world.LineClear({place[0], place[1] + 1300.0f, place[2]}, {player[0], player[1] + 1300.0f, player[2]}))
        m_flags |= 1 | 0x1000;
    if (world.LineClear({place[0], place[1] + 500.0f, place[2]}, {player[0], player[1] + 500.0f, player[2]}))
        m_flags |= 0x800;
}

bool Regenerador::Find(World& world)
{
    // em36FindCk: within 15 m inside 60 degrees, 5 m while he runs (his footsteps), or 3.5 m, with a way to him; his gunfire within
    // 25 m; a hit
    if (m_flags & 0x200)
        return false;
    bool find = false;
    if (m_flags & 1)
    {
        if (m_toPlayer2 < 225000000.0f && m_targetAngleAbs < 1.0471976f)
            find = true;
        if (world.PlayerRunning() && m_toPlayer2 < 25000000.0f)
            find = true;
        if (m_toPlayer2 < 12250000.0f)
            find = true;
    }
    if (world.PlayerFired() && m_toPlayer2 < 625000000.0f)
        find = true;
    if (find)
        m_flags |= 0x200;
    return find;
}

void Regenerador::Init(World& world)
{
    // em36_R0_Init: every limb whole, its weak points (its life their sum), the waits; then the idle
    for (bool& lost : m_limbLost)
        lost = false;
    WeakInit(world);
    m_flags = 0;
    m_wait = 0;
    m_findWait = static_cast<int>(Rnd(world.Random()) % 150) + 150;
    m_dashWait = static_cast<int>(Rnd(world.Random()) % 600) + 450;
    m_playerLast = world.PlayerPlace();
    SetMotion(world, 0x026, NoSequence, 0, Looping);
    Move();
    Set(RWait);
}

void Regenerador::WeakInit(World& world)
{
    // em36WeakInit: two of the five left out (types 0 and 1) (one, half the time and above rank 7; at rank 2 and under the left out are 2 or 3 and
    // another), the fifth only above rank 9; 1000 each, its life their sum
    int a = static_cast<int>(Rnd(world.Random()) & 3), b = static_cast<int>(Rnd(world.Random()) & 3);
    int level = world.GameLevel();
    if (Rnd(world.Random()) % 10 > 4 || level > 7)
        b = a;
    if (level <= 2)
        a = Rnd(world.Random()) % 10 <= 4 ? 2 : 3;
    int sum = 0;
    for (int i = 0; i < 5; i++)
    {
        bool out = !Spined() && (i == a || i == b || (level <= 9 && i == 4));   // (the Iron Maiden has all five)
        weakLife[static_cast<std::size_t>(i)] = out ? 0 : 1000;
        sum += weakLife[static_cast<std::size_t>(i)];
    }
    hp = sum;
    m_hpMax = sum;
}

void Regenerador::Step(World& world, Vec3& travel)
{
    // cEm36::move: its waits counted down, a point of life back a frame, the way to the player; its routine; the regrowth
    m_travel = {};
    if (!m_started)
    {
        m_started = true;
        Init(world);
    }
    Vec3 player = world.PlayerPlace();
    m_playerPace = {player[0] - m_playerLast[0], 0.0f, player[2] - m_playerLast[2]};
    m_playerLast = player;
    m_flags &= 0xFFD40220u;
    if (m_wait)
        m_wait--;
    if (m_ignoreHits)
        m_ignoreHits--;
    for (int& t : m_limbTimer)
        if (t)
            t--;
    if (hp > 0)
        hp = std::min(hp + 1, m_hpMax);
    Route(world);
    if (m_flags & 1)
    {
        if (m_findWait)
            m_findWait--;
        if (m_dashWait)
            m_dashWait--;
    }
    switch (group)
    {
    case 1:
        // the branch checks (em36_R1_br_*): a grab connecting on its motion's free bit 2
        if (hp > 0 && (motion.keyOld.free & 2))
        {
            if (routine == RCatch && CatchReach(world, 1700.0f))
                Set(RCatchHit);
            else if (routine == RLongCatch && LongReach(world))
                Set(RLongCatchHit);
            else if (routine == RLostCatch && CatchReach(world, 1000.0f))
                Set(RFloorCatchHit);
            else if (routine == RFloorCatch && CatchReach(world, 1000.0f))
                Set(RFloorCatchHit);
        }
        switch (routine)
        {
        case RWait: Wait(world); break;
        case RWalk: Walk(world); break;
        case RDash: Dash(world); break;
        case RTurn: Turn(world); break;
        case RThreat: Threat(world); break;
        case RAttack: Attack(world); break;
        case RCatch: Catch(world); break;
        case RSpineAttack: SpineAttack(world); break;
        case RSpineCatchHit: SpineCatchHit(world); break;
        case RFloorWalk: FloorWalk(world); break;
        case RFloorSpineAttack: FloorSpineAttack(world); break;
        case RCatchHit: CatchHit(world); break;
        case RLongCatch: LongCatch(world); break;
        case RLongCatchHit: LongCatchHit(world); break;
        case RLostCatch: LostCatch(world); break;
        case RFloorWait: FloorWait(world); break;
        case RFloorTurn: FloorTurn(world); break;
        case RFloorCatch: FloorCatch(world); break;
        case RFloorCatchHit: FloorCatchHit(world); break;
        case RWakeup: Wakeup(world); break;
        case RRegrowArm: RegrowArm(world, false); break;
        case RRegrowArmLying: RegrowArm(world, true); break;
        case RRegrowFoot: RegrowFoot(world); break;
        default: Set(RWalk); break;     // (the room scenes' and the ledges' and fences' routines: not ported)
        }
        break;
    case 2:
        m_flags |= 8;
        switch (routine)
        {
        case DNormal: DamageNormal(world); break;
        case DBig: DamageBig(world); break;
        case DWeak: DamageWeak(world, false); break;
        case DDown: DamageDown(world); break;
        case DDownWeak: DamageWeak(world, true); break;
        default: DamageDownJump(world); break;
        }
        break;
    case 3:
        m_flags |= 8;
        if (routine == XNormal)
            Die(world, 0x56, 0x57);
        else
            Die(world, 0x89, 0x8A);
        break;
    }
    if (motion.keyOld.free & 0x80)
        m_flags |= 0xA0;
    // em36BreathSeStopCk and MotionMove's own: the sequence's sounds, its voices cutting the breath
    if (int number = motion.keyOld.sound - 1; motion.keyOld.sound != 0)
    {
        if ((number >= 6 && number <= 0xE) || number == 0x38)
            Voice(world, number);
        else
            world.Sound(8, number, &place);
    }
    Regrow(world);
    SpineScale(world);
    travel = m_travel;
}

void Regenerador::Hit(World& world, const re4::Hit& hit)
{
    // em36DmCk with em36SetDmVal: the part the shot met (PartOf), a weak point's own damage (a rifle through the thermal scope: 1000,
    // and with none left its death), the mine's and the grenade's death; a hit may tear off the limb it landed on (em36LostParts);
    // then the flinch for how it stands, lies or lunges
    if (group == 3)
        return;
    m_ignoreHits = hit.weapon == 0x10 ? 0x11 : 1;
    m_flags |= 0x200;
    bool near = hit.distance2 < SixMetres2;
    Vec3 dir = hit.direction;
    PartHit at = Length2(dir) > 0.5f ? PartOf(Vec3{hit.from[0], hit.from[1] + 1200.0f, hit.from[2]}, dir) : PartHit{3, -1};
    bool rifle = hit.weapon == 9 || hit.weapon == 0xA || hit.weapon == 0x28;
    bool weakHit = false;
    if (rifle && world.ThermalScope() && at.weak >= 0)
    {
        // em36SetDmVal: that Plaga dead (1000); none left, the shot kills it
        int before = hp + hit.taken;
        weakLife[static_cast<std::size_t>(at.weak)] = 0;
        int sum = 0;
        for (int life : weakLife)
            sum += life;
        hp = sum <= 0 ? 0 : before - 1000;
        weakHit = true;
    }
    if (at.weak >= 0 && !weakHit)
        at.part = 3;    // unseen without the scope: the body it sits on
    world.Sound(8, 0x1C, &place);
    if (hit.weapon == 0xD || hit.weapon == 0x12)
        hp = 0;
    m_hitPart = at.part;
    m_hitFrom = hit.from;
    if (hp <= 0)
    {
        if (m_flags & 0x100)
            SetIn(2, DDownJump);
        else if (m_flags & 0x20)
            SetIn(3, XDown);
        else
            SetIn(3, XNormal);
        return;
    }
    if (m_flags & 0x40)
        return;
    int w = hit.weapon;
    auto light = [](int w) {
        switch (w)
        {
        case 0: case 1: case 2: case 3: case 4: case 0xB: case 0xC: case 0x10: case 0x11: case 0x14: case 0x15: case 0x1B:
        case 0x1D: case 0x26: case 0x27: case 0x2B:
            return true;
        default:
            return false;
        }
    };
    auto shotgun = [](int w) { return w == 7 || w == 8 || w == 0x21; };
    if (m_flags & 0x100)
    {
        // lunging low: the heavy ones may tear a limb off; knocked back on the floor
        if ((shotgun(w) && near) || w == 5 || w == 6 || w == 9 || w == 0xA || w == 0xF || w == 0x28 || w == 0x2C)
            LoseLimb(world, at.part);
        SetIn(2, DDownJump);
        return;
    }
    if (m_flags & 0x20)
    {
        // lying: one light hit in ten tears a limb off too; a weak point hit convulses it
        if (light(w) && w != 0x29 && w != 0x2D)
        {
            if (Rnd(world.Random()) % 10 == 5)
                LoseLimb(world, at.part);
        }
        else if ((shotgun(w) && near) || w == 5 || w == 6 || w == 0xF || w == 0x2C)
            LoseLimb(world, at.part);
        else if (w == 9 || w == 0xA || w == 0x28)
        {
            if (weakHit)
            {
                SetIn(2, DDownWeak);
                return;
            }
            LoseLimb(world, at.part);
        }
        else if (shotgun(w))
            ;   // far off: no reaction but the flinch
        SetIn(2, DDown);
        return;
    }
    if (light(w))
    {
        // standing: a light hit flinches it not at all; one in ten tears a limb off
        if (Rnd(world.Random()) % 10 == 5 && LoseLimb(world, at.part))
            SetIn(2, DNormal);
        return;
    }
    if (shotgun(w))
    {
        if (!near)
            return;
        LoseLimb(world, at.part);
        SetIn(2, DNormal);
        return;
    }
    switch (w)
    {
    case 0xD: case 0x12: case 0x13: case 0x17: case 0x29: case 0x2A: case 0x2D:
        SetIn(2, DBig);
        return;
    case 9: case 0xA: case 0x28:
        if (weakHit)
        {
            SetIn(2, DWeak);
            return;
        }
        [[fallthrough]];
    case 5: case 6: case 0xF: case 0x1C: case 0x2C:
        LoseLimb(world, at.part);
        SetIn(2, DNormal);
        return;
    default:
        return;     // the knife (0xE) and the rest: blood only
    }
}

bool Regenerador::LoseLimb(World& world, int part)
{
    // em36GetDmPosType, em36LostParts: the limb of the part hit, if still on: its stump shown, its bursts and sound 8/0x18, its
    // regrowth in 450 frames, the groan every 30 frames for 91
    int limb;
    switch (part)
    {
    case 4: case 5: limb = Head; break;
    case 7: case 8: case 9: case 0xA: case 0xB: limb = RightArm; break;
    case 0xD: case 0xE: case 0xF: case 0x10: case 0x11: limb = LeftArm; break;
    case 0x13: case 0x14: limb = RightLeg; break;
    case 0x17: case 0x18: limb = LeftLeg; break;
    default: limb = Torso; break;
    }
    if (m_flags2 & LimbBits[limb])
        return false;
    m_flags2 |= LimbBits[limb];
    PartsSet(limb, true);
    Vec3 at = PartWorld(limb == Head ? 4 : limb == RightArm ? 7 : limb == LeftArm ? 13 : limb == RightLeg ? 19 : limb == LeftLeg ? 23 : 2);
    for (int set : LimbBursts[limb])
        if (set >= 0)
            world.EffectOf(Em36Effects, set, at);
    world.Sound(8, 0x18, &place);
    m_lostTimer = 0x5B;
    m_limbTimer[static_cast<std::size_t>(limb)] = RegrowFrames;
    return true;
}

bool Regenerador::RegrowCheck()
{
    // em36RegeneCk: both arms' waits out and one missing: the standing regrowth
    if (m_limbTimer[RightArm] != 0 || m_limbTimer[LeftArm] != 0 || !(m_flags2 & 3))
        return false;
    Set(RRegrowArm);
    return true;
}

void Regenerador::Regrow(World& world)
{
    // em36RegeneCk2: the head and the torso grow back by themselves when their waits run out (their effects 9 frames before, the
    // regrown sound 8/0x17); the lost limbs' groan
    if (hp <= 0)
        return;
    for (int limb : {Head, Torso})
    {
        if (!(m_flags2 & LimbBits[limb]))
            continue;
        int left = m_limbTimer[static_cast<std::size_t>(limb)];
        if (left == 9)
            world.EffectOf(Em36Effects, limb == Head ? 0x39 : 0x3A, PartWorld(limb == Head ? 4 : 2));
        if (left == 0)
        {
            m_flags2 &= ~LimbBits[limb];
            PartsSet(limb, false);
            world.Sound(8, 0x17, &place);
        }
    }
    if (m_lostTimer)
    {
        if (m_lostTimer % 30 == 1)
            world.Sound(8, 0x27, &place);
        m_lostTimer--;
    }
}

void Regenerador::Breath(World& world)
{
    // em36BreathSe: its breath every 60 to 89 frames
    if (m_breathWait)
    {
        m_breathWait--;
        return;
    }
    m_breathWait = static_cast<int>(Rnd(world.Random()) % 30) + 59;
    m_voice = world.Sound(8, 0x1F, &place);
}

void Regenerador::Voice(World& world, int number)
{
    // em36VoiceSet: the voice at its head, cutting the breath, which waits 2 frames
    world.StopSound(m_voice);
    Vec3 head = PartWorld(3);
    m_voice = world.Sound(8, number, &head);
    m_breathWait = 2;
}

bool Regenerador::CanDash(World& world) const
{
    (void)world;
    return type <= 1 && m_dashWait == 0 && (m_flags & 1) && m_toPlayer2 > 25000000.0f && m_toPlayer2 < 100000000.0f;
}

void Regenerador::SetFindWait(World& world)
{
    // em36SetFindWait: 150 to 299 frames before the next stretched grab (300 to 449 at rank 3 and under, 90 to 239 over 6)
    int level = world.GameLevel();
    m_findWait = static_cast<int>(Rnd(world.Random()) % 150) + (level <= 3 ? 300 : level > 6 ? 90 : 150);
}

bool Regenerador::AttackSweep(World& world, int bone)
{
    // em36AtkCk2 of attack 0 (the arm swing: 400 mm, 780 of his life): the part swept from last frame against him, once a swing
    Vec3 now = PartWorld(bone);
    now[1] = place[1] + 500.0f;
    Vec3 was = m_partOld;
    m_partOld = now;
    if (m_attackHit || world.PlayerLife() <= 0 || world.PlayerHurtNow() || world.PlayerHeld())
        return false;
    if (!PlayerInSweep(was, now, 400.0f, world.PlayerPlace()))
        return false;
    m_attackHit = true;
    world.Sound(8, 0x1B, &place);
    LifeDown(world, 780, false);
    world.EffectOf(Em36Effects, world.PlayerLife() <= 0 ? 0x33 : 0x34, world.PlayerPlace());
    return true;
}

bool Regenerador::CatchReach(World& world, float reach)
{
    // em36CatchCk (1.7 m) and em36BiteCk (1 m): him alive, free and unhurt, a way to him at its waist, in a box 800 mm wide up to
    // `reach` ahead and 500 mm up or down, nothing between, nor beside the reach
    if (world.PlayerHurtNow() || world.PlayerLife() <= 0 || hp <= 0 || !(m_flags & 1) || world.PlayerHeld() || !(m_flags & 0x800))
        return false;
    Vec3 player = world.PlayerPlace();
    Vec3 local = Turned(Minus(player, place), -facing);
    if (local[1] < -500.0f || local[1] > 500.0f || local[2] < 0.0f || local[2] > reach || local[0] <= -400.0f || local[0] >= 400.0f)
        return false;
    Vec3 a{place[0], place[1] + 500.0f, place[2]}, b{player[0], player[1] + 500.0f, player[2]};
    if (!world.LineClear(a, b))
        return false;
    float to = std::atan2(player[0] - place[0], player[2] - place[2]);
    Vec3 side0 = Plus(place, Turned({300.0f, 500.0f, 0.0f}, to)), side1 = Plus(place, Turned({300.0f, 500.0f, 500.0f}, to));
    return world.LineClear(side0, side1);
}

bool Regenerador::LongReach(World& world)
{
    // em36LongCatchCk: his feet within 500 mm of its hand (part 10) and 500 up or down, nothing between nor along the reach
    if (world.PlayerHurtNow() || world.PlayerLife() <= 0 || hp <= 0 || !(m_flags & 1) || world.PlayerHeld() || !(m_flags & 0x800))
        return false;
    Vec3 player = world.PlayerPlace(), hand = PartWorld(10);
    float dx = hand[0] - player[0], dz = hand[2] - player[2];
    if (dx * dx + dz * dz > 250000.0f || std::fabs(place[1] - player[1]) > 500.0f)
        return false;
    if (!world.LineClear({place[0], place[1] + 500.0f, place[2]}, {player[0], player[1] + 500.0f, player[2]}))
        return false;
    float to = std::atan2(player[0] - place[0], player[2] - place[2]);
    float length = std::sqrt(Length2({player[0] - place[0], 0.0f, player[2] - place[2]}));
    return world.LineClear(Plus(place, Turned({300.0f, 500.0f, 0.0f}, to)), Plus(place, Turned({300.0f, 500.0f, length}, to)));
}

bool Regenerador::AttackChoice(World& world)
{
    // em36AtkRtnCk, at where he will be 18 frames on (where he is: its head lost, or rank 2 and under): the stretched grab from 1.5 to
    // 3.5 m (its wait out, both arms on, one time in five above rank 1, always over 9); within 1.5 m the grab (both arms, half the
    // time), the arm swing (an arm left), or without arms the lunging bite
    Vec3 v = (m_flags2 & 0x10) || world.GameLevel() <= 2 ? world.PlayerPlace() : PlayerAhead(world, 18.0f);
    float d = (place[0] - v[0]) * (place[0] - v[0]) + (place[2] - v[2]) * (place[2] - v[2]);
    float dy = std::fabs(place[1] - world.PlayerPlace()[1]);
    int level = world.GameLevel();
    if (m_findWait == 0 && (m_flags & 1) && !(m_flags2 & 3) && d > 2250000.0f && d < 12250000.0f && dy < 250.0f &&
        (m_flags & 0x800) && m_targetAngleAbs < 0.7853982f)
    {
        if (level > 9 || (Rnd(world.Random()) % 10 > (Spined() ? 3u : 7u) && level > 1))
        {
            Set(RLongCatch);
            return true;
        }
        SetFindWait(world);
    }
    if (!(d < 2250000.0f) || !(dy < 500.0f))
        return false;
    if ((m_flags & 1) && !(m_flags2 & 3) && Rnd(world.Random()) % 10 > 4 && (m_flags & 0x804) == 0x800)
    {
        Set(Spined() ? RSpineAttack : RCatch);   // (the Iron Maiden stabs where the Regenerador grabs)
        return true;
    }
    if ((m_flags & 0x1000) && (m_flags2 & 3) != 3)
    {
        Set(RAttack);
        return true;
    }
    if (Spined())
    {
        Set(RSpineAttack);
        return true;
    }
    if ((m_flags & 1) && (m_flags2 & 3))
    {
        Set(RLostCatch);
        return true;
    }
    return false;
}

void Regenerador::WalkTail(World& world)
{
    // em36WalkTail: the regrowth first; him dead, the idle; else its breath (doors, ledges and fences not yet)
    if (RegrowCheck())
        return;
    if (world.PlayerLife() <= 0)
        Set(RWait);
    else
        Breath(world);
}

// ---- standing ------------------------------------------------------------------------------------------------------------

void Regenerador::Wait(World& world)
{
    // Wait: the idle (0x26) looking for him; found and its wait out, a turn past 135 degrees or the walk beyond 3 m
    m_flags |= 0x10;
    if (step == 0)
    {
        SetMotion(world, 0x026, NoSequence, 0x1E, Looping);
        step = 1;
    }
    Move();
    if (world.PlayerLife() > 0)
    {
        Find(world);
        if ((m_flags & 0x200) && m_wait == 0)
        {
            if (m_targetAngleAbs > 2.3561945f)
                Set(RTurn);
            if (m_toPlayer2 > 9000000.0f)
                Set(RWalk);
        }
    }
    if (!RegrowCheck())
        Breath(world);
}

void Regenerador::Walk(World& world)
{
    // Walk (0x27): at him, 6 to 11 runs of it before a roar; its attacks, the turn past 135 degrees, the dash from 5 to 10 m
    m_flags |= 0x10;
    if (step == 0)
    {
        if (Spined())
            SetMotion(world, 0x02D, 0x02E, 10, Looping);
        else
            SetMotion(world, 0x027, 0x028, 10, Looping);
        m_timer = static_cast<int>(Rnd(world.Random()) % 6) + 6;
        m_timer2 = 0;
        step = 1;
    }
    facing = Limit(facing + Muku(m_target, facing, 0.09817477f));
    if (Moved() && (m_flags & 1))
    {
        if (m_timer == 0)
        {
            m_wait = 30;
            Set(RThreat);
            WalkTail(world);
            return;
        }
        m_timer--;
    }
    if (!AttackChoice(world))
    {
        if (m_targetAngleAbs > 2.3561945f)
            Set(RTurn);
        if (!(m_flags & 4) && CanDash(world))
            Set(RDash);
    }
    if (Spined() && !RegrowCheck() && world.PlayerLife() > 0)
    {
        // its spines' rattle as it walks, every 60 frames
        if (m_timer2)
            m_timer2--;
        else
        {
            m_timer2 = 59;
            world.Sound(8, 0x2E, &place);
        }
    }
    WalkTail(world);
}

void Regenerador::Dash(World& world)
{
    // Dash (0x29): its next voice 450 to 705 frames off, 4 to 6 runs, then a roar; its attacks and the turn as it runs
    m_flags |= 0x10;
    if (step == 0)
    {
        m_dashWait = static_cast<int>(Rnd(world.Random()) % 450) + 450;
        SetMotion(world, 0x029, 0x02A, 10, Looping);
        m_timer = static_cast<int>(Rnd(world.Random()) % 3) + 4;
        step = 1;
    }
    facing = Limit(facing + Muku(m_target, facing, 0.09817477f));
    if (Moved() && (m_flags & 1))
    {
        if (m_timer == 0)
        {
            m_wait = 30;
            Set(RThreat);
            WalkTail(world);
            return;
        }
        m_timer--;
    }
    if (!AttackChoice(world) && m_targetAngleAbs > 2.3561945f)
        Set(RTurn);
    WalkTail(world);
}

void Regenerador::Turn(World& world)
{
    // Turn (0x2B): the about-face, it and its turn steering to him at pi/32 a frame, its attacks still chosen; then the dash or the
    // walk
    m_flags |= 0x10;
    if (step == 0)
    {
        SetMotion(world, 0x02B, 0x02C, 3, Plain);
        m_turn = Limit(facing + Pi);
        step = 1;
    }
    float d = Muku(m_target, m_turn, 0.09817477f);
    m_turn = Limit(m_turn + d);
    facing = Limit(facing + d);
    if (Moved())
        Set(CanDash(world) ? RDash : RWalk);
    else
        AttackChoice(world);
    Breath(world);
}

void Regenerador::Threat(World& world)
{
    // Threat (0x31): the roar; then the idle (him dead), the turn past 135 degrees or the walk
    m_flags |= 0x10;
    if (step == 0)
    {
        SetMotion(world, 0x031, 0x032, 10, Plain);
        step = 1;
    }
    if (Moved())
    {
        if (world.PlayerLife() <= 0)
            Set(RWait);
        else
        {
            if (m_targetAngleAbs > 2.3561945f)
                Set(RTurn);
            Set(RWalk);
        }
    }
}

void Regenerador::Attack(World& world)
{
    // Atk: the arm swing (0x44 at him in front, homing 20 frames: 5 at rank 2 and under, 30 over 7; else 0x46), mirrored with the
    // right arm lost; swept along the swinging forearm; a hit, the roar; else the walk
    m_flags |= 0x10;
    if (step == 0)
    {
        std::uint32_t flip = (m_flags2 & 1) ? MirroredPlain : Plain;
        Vec3 v = (m_flags2 & 0x10) ? world.PlayerPlace() : PlayerAhead(world, 18.0f);
        if (std::fabs(Muku(v, facing, Pi)) < HalfPi)
        {
            SetMotion(world, 0x044, 0x045, 5, flip);
            int level = world.GameLevel();
            m_timer = level <= 2 ? 5 : level > 7 ? 30 : 20;
        }
        else
        {
            SetMotion(world, 0x046, 0x047, 5, flip);
            m_timer = 0;
        }
        m_timer2 = 23;
        m_attackHit = false;
        m_partOld = PartWorld((motion.flags & Mirrored) ? 14 : 8);
        step = 1;
    }
    Vec3 v = world.PlayerPlace();
    if (m_timer2)
    {
        m_timer2--;
        v = (m_flags2 & 0x10) ? world.PlayerPlace() : PlayerAhead(world, 18.0f);
    }
    if (m_timer)
    {
        m_timer--;
        facing = Limit(facing + Muku(v, facing, 0.13659098f));
    }
    if (Moved())
    {
        if (m_attackHit)
        {
            m_wait = 0;
            Set(RThreat);
        }
        else
            Set(RWalk);
        return;
    }
    if (motion.keyOld.free & 1)
        AttackSweep(world, (motion.flags & Mirrored) ? 14 : 8);
    else
        m_partOld = PartWorld((motion.flags & Mirrored) ? 14 : 8);
}

void Regenerador::Catch(World& world)
{
    // Catch: the grab (0x35 in front, 0x37 turned round), its turn homing on where he will be while its free bit 8 is set (20
    // frames: 5 at rank 2 and under, 30 over 7); the hold is the branch check's (Step); missed, the turn or the walk
    m_flags |= 0x10;
    if (step == 0)
    {
        Vec3 v = (m_flags2 & 0x10) ? world.PlayerPlace() : PlayerAhead(world, 18.0f);
        if (std::fabs(Muku(v, facing, Pi)) < HalfPi)
        {
            SetMotion(world, 0x035, 0x036, 5, Plain);
            m_turn = facing;
        }
        else
        {
            SetMotion(world, 0x037, 0x038, 5, Plain);
            m_turn = Limit(facing + Pi);
        }
        int level = world.GameLevel();
        m_timer = level <= 2 ? 5 : level > 7 ? 30 : 20;
        m_timer2 = 18;
        m_attackHit = false;
        step = 1;
    }
    Vec3 v = world.PlayerPlace();
    if (m_timer2)
    {
        m_timer2--;
        v = (m_flags2 & 0x10) ? world.PlayerPlace() : PlayerAhead(world, static_cast<float>(m_timer2));
    }
    if (motion.keyOld.free & 8)
    {
        float d = Muku(v, m_turn, 0.12566371f);
        m_turn = Limit(m_turn + d);
        facing = Limit(facing + d);
    }
    if (Moved())
    {
        if (m_targetAngleAbs > 2.3561945f)
            Set(RTurn);
        Set(RWalk);
    }
}

void Regenerador::CatchHit(World& world)
{
    // CatchHit: him held (0x3B, its sound 8/0xE; the breath cut), 20 of his life a frame from frame 25 as he mashes, its voice 0xB
    // at frame 23; past 30 presses (him above 1) thrown off (0x3C); the motion out with him at 1 or less, the death bite (0x3E,
    // his life 0). (He plays the Ganado's strangle: em36's own motions for him aren't in his banks)
    m_flags |= 0x10;
    switch (step)
    {
    case 0:
        SetMotion(world, 0x03B, NoSequence, 5, Plain);
        HoldPlayer(world, 0.0f, -328.61f, 648.33f, World::HeldMotion::Strangled);
        world.Sound(8, 0xE, &place);
        world.StopSound(m_voice);
        m_breathWait = 2;
        m_timer = 25;
        m_timer2 = 10;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        if (m_timer)
            m_timer--;
        else
            LifeDown(world, 20, true);
        bool ended;
        if (m_timer2)
        {
            m_timer2--;
            ended = CatchMove(world) != 0;
        }
        else
            ended = Move() != 0;
        if (ended)
            step = world.PlayerLife() > 1 ? 4 : 2;
        else if (world.MashCount() > 30 && world.PlayerLife() > 1)
            step = 4;
        else if (motion.shownFrame > 22.7f && motion.shownFrame < 23.3f)
            Voice(world, 0xB);
        break;
    }
    case 2:
        SetMotion(world, 0x03E, 0x03F, 5, Plain);
        world.SetPlayerLife(0);
        world.EffectOf(Em36Effects, 0x31, world.PlayerPlace());
        step = 3;
        [[fallthrough]];
    case 3:
        if (Moved())
        {
            world.ReleasePlayer();
            Set(RThreat);
        }
        break;
    case 4:
        SetMotion(world, 0x03C, 0x03D, 5, Plain);
        world.EffectOf(Em36Effects, 0xC, place);
        world.Sound(8, 0x3B, &place);
        step = 5;
        [[fallthrough]];
    case 5:
        if (Moved())
        {
            world.ReleasePlayer();
            Set(RWalk);
        }
        else if (motion.keyOld.free & 1)
            world.StopSound(m_voice);
        break;
    }
}

void Regenerador::LongCatch(World& world)
{
    // LongCatch (0x39, its effect 7): the stretched arm, homing as the grab does; the hold is the branch check's; missed, its wait
    // set anew, the turn or the walk
    m_flags |= 0x10;
    if (step == 0)
    {
        SetMotion(world, 0x039, 0x03A, 5, Plain);
        m_turn = facing;
        world.EffectOf(Em36Effects, 7, place);
        int level = world.GameLevel();
        m_timer = level <= 2 ? 5 : level > 7 ? 30 : 20;
        m_attackHit = false;
        m_timer2 = 18;
        step = 1;
    }
    Vec3 v = world.PlayerPlace();
    if (m_timer2)
    {
        m_timer2--;
        v = (m_flags2 & 0x10) ? world.PlayerPlace() : PlayerAhead(world, static_cast<float>(m_timer2));
    }
    if (motion.keyOld.free & 8)
    {
        float d = Muku(v, m_turn, 0.12566371f);
        m_turn = Limit(m_turn + d);
        facing = Limit(facing + d);
    }
    if (Moved())
    {
        SetFindWait(world);
        if (m_targetAngleAbs > 2.3561945f)
            Set(RTurn);
        Set(RWalk);
    }
}

void Regenerador::LongCatchHit(World& world)
{
    // LongCatchHit (0x42): him reeled in (hits held off meanwhile; the drag's sound 8/0x24, then 8/0x23 on its free bit 1), then the
    // close grab; something of the room coming between breaks it (Crash: here the walk)
    m_ignoreHits = 2;
    m_flags |= 0x10;
    if (step == 0)
    {
        SetMotion(world, 0x042, 0x043, 0, Plain);
        HoldPlayer(world, 0.0f, 186.17f, 3266.86f, World::HeldMotion::Strangled);
        world.Sound(8, 0x24, &place);
        world.EffectOf(Em36Effects, 0x24, place);
        step = 1;
    }
    if (CatchMove(world))
    {
        SetFindWait(world);
        Set(Spined() ? RSpineCatchHit : RCatchHit);
        return;
    }
    if (motion.keyOld.free & 1)
        world.Sound(8, 0x23, &place);
    Vec3 player = world.PlayerPlace();
    if (!world.LineClear({place[0], place[1] + 500.0f, place[2]}, {player[0], player[1] + 500.0f, player[2]}))
    {
        world.ReleasePlayer();
        Set(RWalk);
    }
}

void Regenerador::LostCatch(World& world)
{
    // LostCatch (0x40): both arms gone, the lunging bite, homing as the grab does; the hold is the branch check's (the floor bite's)
    m_flags |= 0x10;
    if (step == 0)
    {
        SetMotion(world, 0x040, 0x041, 5, Plain);
        m_turn = facing;
        int level = world.GameLevel();
        m_timer = level <= 2 ? 5 : level > 7 ? 30 : 20;
        m_attackHit = false;
        m_timer2 = 18;
        step = 1;
    }
    Vec3 v = world.PlayerPlace();
    if (m_timer2)
    {
        m_timer2--;
        v = (m_flags2 & 0x10) ? world.PlayerPlace() : PlayerAhead(world, static_cast<float>(m_timer2));
    }
    if (motion.keyOld.free & 8)
    {
        float d = Muku(v, m_turn, 0.12566371f);
        m_turn = Limit(m_turn + d);
        facing = Limit(facing + d);
    }
    if (Moved())
    {
        if (m_targetAngleAbs > 2.3561945f)
            Set(RTurn);
        Set(RWalk);
    }
}

// ---- on the floor --------------------------------------------------------------------------------------------------------

void Regenerador::FloorWait(World& world)
{
    // D_Wait (0x76 or 0x62): legless; its legs' waits out, their regrowth; legs back, up; else the bite from the floor within 6 m and
    // 30 degrees (its wait out), or the quarter turn past 30
    m_flags |= 0xB0;
    if (step == 0)
    {
        if (Spined() || Rnd(world.Random()) % 10 > 4)
            SetMotion(world, 0x076, 0x077, 10, Looping);
        else
            SetMotion(world, 0x062, NoSequence, 10, Looping);
        step = 1;
    }
    if (Moved())
    {
        // (the Iron Maiden crawls at him beyond 1.5 m)
        if (Spined() && m_toPlayer2 > 2250000.0f && world.PlayerLife() > 0)
            Set(RFloorWalk);
        else
            step = 0;
    }
    else if (m_limbTimer[RightLeg] == 0 && m_limbTimer[LeftLeg] == 0)
        Set(RRegrowFoot);
    else if (!(m_flags2 & 0xC))
        Set(RWakeup);
    else if (world.PlayerLife() > 0)
    {
        if (m_wait == 0)
        {
            Vec3 v = (m_flags2 & 0x10) ? world.PlayerPlace() : PlayerAhead(world, 10.0f);
            float d = (place[0] - v[0]) * (place[0] - v[0]) + (place[2] - v[2]) * (place[2] - v[2]);
            // (the Iron Maiden's spines from the floor within 1.5 m)
            if ((m_flags & 1) && (Spined() ? d < 2250000.0f : d < 36000000.0f && m_targetAngleAbs < 0.5235988f))
            {
                m_wait = 90;
                Set(Spined() ? RFloorSpineAttack : RFloorCatch);
                return;
            }
        }
        else if (m_targetAngleAbs > 0.5235988f)
            Set(RFloorTurn);
    }
    Breath(world);
}

void Regenerador::FloorTurn(World& world)
{
    // D_Turn (0x74): a quarter turn on the floor toward his side, homing while its free bit 8 is set; the bite from the floor within
    // 4 m in front; then the legs' regrowth, another turn or D_Wait
    m_flags |= 0xB0;
    if (step == 0)
    {
        if (m_targetAngle < 0.0f)
        {
            SetMotion(world, 0x074, 0x075, 10, Plain);
            m_turn = Limit(facing - HalfPi);
        }
        else
        {
            SetMotion(world, 0x074, 0x075, 10, MirroredPlain);
            m_turn = Limit(facing + HalfPi);
        }
        step = 1;
    }
    if (motion.keyOld.free & 8)
    {
        float d = Muku(m_target, m_turn, 0.09817477f);
        m_turn = Limit(m_turn + d);
        facing = Limit(facing + d);
    }
    if (Moved())
    {
        if (m_limbTimer[RightLeg] == 0 && m_limbTimer[LeftLeg] == 0)
            Set(RRegrowFoot);
        else if (m_targetAngleAbs > 0.5235988f)
            Set(RFloorTurn);
        else
            Set(RFloorWait);
    }
    else if (m_wait == 0)
    {
        Vec3 v = (m_flags2 & 0x10) || world.GameLevel() <= 2 ? world.PlayerPlace() : PlayerAhead(world, 10.0f);
        float d = (place[0] - v[0]) * (place[0] - v[0]) + (place[2] - v[2]) * (place[2] - v[2]);
        if ((m_flags & 1) && d < 16000000.0f && m_targetAngleAbs < 0.5235988f)
        {
            Set(Spined() ? RFloorSpineAttack : RFloorCatch);
            return;
        }
    }
    Breath(world);
}

void Regenerador::FloorCatch(World& world)
{
    // D_Catch (0x64): the lunging bite from the floor, homing 20 frames (5 at rank 2 and under, 30 over 7); its free bit 0x40 the
    // low lunge (hits knock it back); the hold is the branch check's; then 30 frames of D_Wait
    m_flags |= 0x10;
    if (step == 0)
    {
        SetMotion(world, 0x064, 0x065, 5, Plain);
        int level = world.GameLevel();
        m_timer = level <= 2 ? 5 : level > 7 ? 30 : 20;
        m_attackHit = false;
        step = 1;
    }
    if (m_timer)
    {
        m_timer--;
        facing = Limit(facing + Muku(m_target, facing, 0.19634955f));
    }
    if (Moved())
    {
        m_wait = 30;
        Set(RFloorWait);
    }
    if (motion.keyOld.free & 0x40)
        m_flags |= 0x100;
}

void Regenerador::FloorCatchHit(World& world)
{
    // D_CatchHit (0x66, its voice 0xB): him bitten from the floor, 20 of his life a frame as he mashes; past 30 presses (him above
    // 1) or the motion out with him above 1, thrown off (0x67) and 90 frames of D_Wait; else the death bite (0x69, his life 0)
    m_flags |= 0x10;
    switch (step)
    {
    case 0:
        SetMotion(world, 0x066, NoSequence, 0, Plain);
        HoldPlayer(world, 0.0f, -101.71f, 555.67f, World::HeldMotion::Strangled);
        Voice(world, 0xB);
        world.EffectOf(Em36Effects, 0x2B, place);
        step = 1;
        [[fallthrough]];
    case 1:
        LifeDown(world, 20, true);
        if (CatchMove(world))
            step = world.PlayerLife() > 1 ? 4 : 2;
        else if (world.MashCount() > 30 && world.PlayerLife() > 1)
            step = 4;
        break;
    case 2:
        SetMotion(world, 0x069, NoSequence, 0, Plain);
        world.SetPlayerLife(0);
        world.EffectOf(Em36Effects, 0x2E, place);
        m_timer = 10;
        step = 3;
        [[fallthrough]];
    case 3:
        if (m_timer)
        {
            m_timer--;
            CatchMove(world);
        }
        else if (Moved())
            world.ReleasePlayer();
        break;
    case 4:
        SetMotion(world, 0x067, 0x068, 0, Plain);
        world.StopSound(m_voice);
        world.EffectOf(Em36Effects, 0x2C, place);
        m_timer = 10;
        step = 5;
        [[fallthrough]];
    case 5:
    {
        bool ended;
        if (m_timer)
        {
            m_timer--;
            ended = CatchMove(world) != 0;
        }
        else
            ended = Move() != 0;
        if (ended)
        {
            world.ReleasePlayer();
            m_wait = 90;
            Set(RFloorWait);
        }
        break;
    }
    }
}

void Regenerador::Wakeup(World& world)
{
    // Wakeup (0x6A): up off the floor, its legs back (no damage reaction; free bit 0x80 the lying part); then the dash or the walk
    m_flags |= 0x40;
    if (step == 0)
    {
        SetMotion(world, 0x06A, 0x06B, 5, Plain);
        step = 1;
    }
    if (motion.keyOld.free & 0x80)
        m_flags |= 0x20;
    else
        m_flags &= ~0x20u;
    if (Moved())
    {
        m_flags &= ~0x20u;
        Set(CanDash(world) ? RDash : RWalk);
    }
}

void Regenerador::RegrowArm(World& world, bool lying)
{
    // RegeneArm (standing: 0x52 one arm, mirrored for the left; 0x54 both) and RegeneArm2 (lying: 0x6C, 0x6E), no damage reaction:
    // the motion's free bits 1 and 2 put the arms back; then (standing) the dash or the walk, (lying) the legs or up
    m_flags |= lying ? 0xD0 : 0x50;
    if (step == 0)
    {
        int one = lying ? 0x06C : 0x052, both = lying ? 0x06E : 0x054;
        if ((m_flags2 & 3) == 3)
        {
            SetMotion(world, both, both + 1, 5, Plain);
            world.EffectOf(Em36Effects, lying ? 0x3F : 0x11, place);
        }
        else if (m_flags2 & 2)
        {
            SetMotion(world, one, one + 1, 5, MirroredPlain);
            world.EffectOf(Em36Effects, lying ? 0x3D : 0xE, place);
        }
        else
        {
            SetMotion(world, one, one + 1, 5, Plain);
            world.EffectOf(Em36Effects, lying ? 0x3E : 0xD, place);
        }
        step = 1;
    }
    if (Moved())
    {
        if (lying)
            Set((m_flags2 & 0xC) ? RRegrowFoot : RWakeup);
        else
            Set(CanDash(world) ? RDash : RWalk);
        return;
    }
    bool mirrored = (motion.flags & Mirrored) != 0;
    if (motion.keyOld.free & 1)
    {
        int limb = mirrored ? LeftArm : RightArm;
        m_flags2 &= ~LimbBits[limb];
        PartsSet(limb, false);
    }
    if (motion.keyOld.free & 2)
    {
        int limb = mirrored ? RightArm : LeftArm;
        m_flags2 &= ~LimbBits[limb];
        PartsSet(limb, false);
    }
}

void Regenerador::RegrowFoot(World& world)
{
    // RegeneFoot (0x70 one leg, mirrored for the left; 0x72 both), lying: the free bits put the legs back; then the arms (their
    // waits out) or up
    m_flags |= 0xD0;
    if (step == 0)
    {
        if ((m_flags2 & 0xC) == 0xC)
        {
            SetMotion(world, 0x072, 0x073, 5, Plain);
            world.EffectOf(Em36Effects, 0x40, place);
        }
        else if (m_flags2 & 8)
        {
            SetMotion(world, 0x070, 0x071, 5, MirroredPlain);
            world.EffectOf(Em36Effects, 0x10, place);
        }
        else
        {
            SetMotion(world, 0x070, 0x071, 5, Plain);
            world.EffectOf(Em36Effects, 0xF, place);
        }
        step = 1;
    }
    if (Moved())
    {
        if ((m_flags2 & 3) && m_limbTimer[RightArm] == 0 && m_limbTimer[LeftArm] == 0)
            Set(RRegrowArmLying);
        else
            Set(RWakeup);
        return;
    }
    bool mirrored = (motion.flags & Mirrored) != 0;
    if (motion.keyOld.free & 1)
    {
        int limb = mirrored ? LeftLeg : RightLeg;
        m_flags2 &= ~LimbBits[limb];
        PartsSet(limb, false);
    }
    if (motion.keyOld.free & 2)
    {
        int limb = mirrored ? RightLeg : LeftLeg;
        m_flags2 &= ~LimbBits[limb];
        PartsSet(limb, false);
    }
}

// ---- hit -----------------------------------------------------------------------------------------------------------------

void Regenerador::DamageNormal(World& world)
{
    // Dm_Normal: the flinch for the limb hit (body 0x5B, head 0x58, an arm 0x4A, a leg 0x4C: it falls), from in front or behind
    // (0x5C, 0x59, 0x4B, 0x4E); a leg lost, on the floor after (D_Wait), else the dash or the walk
    m_flags |= 0x10;
    int limb = m_hitPart == 4 || m_hitPart == 5 ? Head
               : m_hitPart >= 7 && m_hitPart <= 0xB ? RightArm
               : m_hitPart >= 0xD && m_hitPart <= 0x11 ? LeftArm
               : m_hitPart == 0x13 || m_hitPart == 0x14 ? RightLeg
               : m_hitPart == 0x17 || m_hitPart == 0x18 ? LeftLeg
                                                         : Torso;
    if (step == 0)
    {
        sub = limb;
        bool front = std::fabs(Muku(m_hitFrom, facing, Pi)) < HalfPi;
        bool left = limb == LeftArm || limb == LeftLeg;
        std::uint32_t flip = left ? MirroredPlain : Plain;
        if (front)
        {
            switch (limb)
            {
            case Head: SetMotion(world, 0x058, NoSequence, 3, flip); break;
            case RightArm: case LeftArm: SetMotion(world, 0x04A, NoSequence, 3, flip); break;
            case RightLeg: case LeftLeg: SetMotion(world, 0x04C, 0x04D, 3, flip); break;
            default: SetMotion(world, 0x05B, NoSequence, 3, flip); break;
            }
        }
        else
        {
            switch (limb)
            {
            case Head: SetMotion(world, 0x059, 0x05A, 3, flip); break;
            case RightArm: case LeftArm: SetMotion(world, 0x04B, NoSequence, 3, flip); break;
            case RightLeg: case LeftLeg: SetMotion(world, 0x04E, 0x04F, 3, flip); break;
            default: SetMotion(world, 0x05C, 0x05D, 3, flip); break;
            }
        }
        step = 1;
    }
    bool leg = sub == RightLeg || sub == LeftLeg;
    if (leg)
        m_flags |= 0x40;
    if (Moved())
    {
        if (leg && (m_flags2 & 0xC))
        {
            m_flags |= 0x20;
            Set(RFloorWait);
        }
        else
            Set(CanDash(world) ? RDash : RWalk);
    }
}

void Regenerador::DamageBig(World& world)
{
    // Dm_Big (0x48 or 0x49, mirrored half the time): the heavy stagger, its pain voice and sound 8/0x2A; then the dash or the walk
    m_flags |= 0x10 | 0x200000;
    if (step == 0)
    {
        int number = Rnd(world.Random()) % 10 > 4 ? 0x048 : 0x049;
        SetMotion(world, number, NoSequence, 3, Rnd(world.Random()) % 10 > 4 ? MirroredPlain : Plain);
        Voice(world, 0x38);
        world.Sound(8, 0x2A, &place);
        if (Spined())
            world.Sound(8, 0x36, &place);
        m_timer = 60;
        step = 1;
    }
    Twitch(world, true);
    if (Moved())
        Set(CanDash(world) ? RDash : RWalk);
}

void Regenerador::DamageWeak(World& world, bool lying)
{
    // Dm_Weak (0x93) standing, Dm_DownWeak (0x60) lying: a weak point shot, the convulsion with its voice; then the dash or the
    // walk (standing), up or D_Wait (lying)
    m_flags |= lying ? 0x30 : 0x10;
    if (step == 0)
    {
        std::uint32_t flip = Rnd(world.Random()) % 10 > 4 ? MirroredPlain : Plain;
        if (lying)
            SetMotion(world, 0x060, 0x061, 3, flip);
        else
            SetMotion(world, 0x093, 0x094, 3, flip);
        DamageVoice(world);
        m_timer = 60;
        step = 1;
    }
    if (Moved())
    {
        if (lying)
            Set((m_flags2 & 0xC) ? RFloorWait : RWakeup);
        else
            Set(CanDash(world) ? RDash : RWalk);
        return;
    }
    Twitch(world, true);
}

void Regenerador::DamageDown(World& world)
{
    // Dm_Down (0x5E, mirrored half the time): the flinch lying; then up (its legs back) or D_Wait
    m_flags |= 0x30;
    if (step == 0)
    {
        SetMotion(world, 0x05E, NoSequence, 3, Rnd(world.Random()) % 10 > 4 ? MirroredPlain : Plain);
        step = 1;
    }
    if (Moved())
        Set((m_flags2 & 0xC) ? RFloorWait : RWakeup);
}

void Regenerador::DamageDownJump(World& world)
{
    // Dm_DownJump (0x50): hit in its low lunge, knocked back on the floor; then its death (no life), D_Wait seven times in ten, or
    // another bite from the floor
    m_flags |= 0x30;
    if (step == 0)
    {
        SetMotion(world, 0x050, 0x051, 3, Plain);
        step = 1;
    }
    if (Moved())
    {
        if (hp <= 0)
            SetIn(3, XDown);
        else if (Rnd(world.Random()) % 10 > 2)
            Set(RFloorWait);
        else
            Set(Spined() ? RFloorSpineAttack : RFloorCatch);
    }
}

void Regenerador::Die(World& world, int motionNumber, int sequenceNumber)
{
    // em36DieCore: the fall (its effect 0x3C, its voice); at its free bit 1 the body's death model, its sound 8/0x25, the groan every
    // 30 frames; the motion out, 150 frames, then it sinks 6 mm a frame (its effect 0x47, its sound 8/0x3F) and fades away
    switch (step)
    {
    case 0:
        SetMotion(world, motionNumber, sequenceNumber, 30, Plain);
        world.EffectOf(Em36Effects, 0x3C, place);
        DamageVoice(world);
        world.ReleasePlayer();
        m_timer = 1;
        m_timer2 = 0;
        step = 1;
        [[fallthrough]];
    case 1:
        if (Moved())
        {
            step = 2;
            break;
        }
        if (motion.keyOld.free & 1)
        {
            PartsSet(Body, true);
            world.Sound(8, 0x25, &place);
            m_seTimer = 0x97;
            m_timer = 0;
        }
        Twitch(world, false);
        break;
    case 2:
        m_timer2 = 150;
        world.EffectOf(Em36Effects, 0x47, place);
        world.Sound(8, 0x3F, &place);
        m_flags |= 0x100000;
        step = 3;
        [[fallthrough]];
    case 3:
        place[1] -= 6.0f;
        if (m_timer2)
            m_timer2--;
        else
        {
            m_gone = true;
            step = 4;
        }
        break;
    default:
        break;
    }
    if (m_seTimer)
    {
        m_seTimer--;
        if (m_seTimer % 30 == 0)
            world.Sound(8, 0x27, &place);
    }
}

// ---- the Iron Maiden's spines ----------------------------------------------------------------------------------------------

namespace
{
// em36_spine_parts and their sizes out: em36_spine_scale0, 1 (flags 0x4000) and 2 (0x8000)
constexpr int SpineBones[14] = {0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B};
constexpr Vec3 SpineOut[3][14] = {
    {{3, 3, 3}, {2, 2, 2}, {1.5f, 1.5f, 1.5f}, {4, 4, 4}, {4, 4, 4}, {3, 3, 3}, {4, 4, 4}, {4, 4, 4}, {3, 3, 3}, {2, 1.5f, 2},
     {2, 1.5f, 2}, {2, 1.5f, 2}, {2, 1.5f, 2}, {4, 4, 4}},
    {{6, 6, 6}, {2, 2, 2}, {1.5f, 1.5f, 1.5f}, {4, 4, 4}, {4, 4, 4}, {3, 3, 3}, {4, 4, 4}, {4, 4, 4}, {3, 3, 3}, {2, 1.5f, 2},
     {2, 1.5f, 2}, {2, 1.5f, 2}, {2, 1.5f, 2}, {6, 6, 6}},
    {{8, 8, 8}, {4, 4, 4}, {3, 3, 3}, {8, 8, 8}, {8, 8, 8}, {6, 6, 6}, {8, 8, 8}, {8, 8, 8}, {6, 6, 6}, {4, 3, 4}, {4, 3, 4},
     {4, 3, 4}, {4, 3, 4}, {8, 8, 8}},
};
}  // namespace

Vec3 Regenerador::BoneScale(int bone) const
{
    for (int i = 0; i < 14; i++)
        if (SpineBones[i] == bone)
            return m_spineScale[static_cast<std::size_t>(i)];
    return {1.0f, 1.0f, 1.0f};
}

void Regenerador::SpineScale(World& world)
{
    // em36SpineScaleMove: each spine eased out (0.2 of the way a frame) while flags 0x2000 says so (0x10000 only the right arm's,
    // 0x31-0x33; 0x20000 only the left's, 0x34-0x36), to its size of the table 0x4000 or 0x8000 picks, and back in otherwise; the
    // sounds of their coming out (8/0x32) and going in (8/0x33), not while it twitches (0x80000)
    if (!Spined())
        return;
    bool any = false;
    int table = (m_flags & 0x4000) ? 1 : (m_flags & 0x8000) ? 2 : 0;
    for (int i = 0; i < 14; i++)
    {
        int bone = SpineBones[i];
        bool out = (m_flags & 0x2000) != 0;
        if ((m_flags & 0x10000) && static_cast<unsigned>(bone - 0x31) > 2)
            out = false;
        if ((m_flags & 0x20000) && static_cast<unsigned>(bone - 0x34) > 2)
            out = false;
        float& way = m_spine[static_cast<std::size_t>(i)];
        way = out ? way * 0.8f + 0.2f : way * 0.8f;
        any = any || out;
        const Vec3& to = SpineOut[table][i];
        m_spineScale[static_cast<std::size_t>(i)] = {1.0f + (to[0] - 1.0f) * way, 1.0f + (to[1] - 1.0f) * way, 1.0f + (to[2] - 1.0f) * way};
    }
    if (m_flags & 0x80000)
    {
        m_flags &= ~0x40000u;
        return;
    }
    if (any && !(m_flags & 0x40000))
    {
        m_flags |= 0x40000;
        world.Sound(8, 0x32, &place);
    }
    else if (!any && (m_flags & 0x40000))
    {
        m_flags &= ~0x40000u;
        world.Sound(8, 0x33, &place);
    }
}

void Regenerador::Twitch(World& world, bool count)
{
    // em36DmTwitch (em36DieTwitch: its timer not counted): while its timer runs, its spines jerk out at random (all, the big
    // ones, the biggest, the right arm's, the left arm's) or in
    m_flags |= 0x80000;
    if (m_timer == 0)
        return;
    if (count)
        m_timer--;
    switch (Rnd(world.Random()) % 6)
    {
    case 0: m_flags |= 0x2000; break;
    case 1: m_flags |= 0x6000; break;
    case 2: m_flags |= 0xA000; break;
    case 3: m_flags |= 0x22000; break;
    case 4: m_flags |= 0x12000; break;
    default: m_flags &= ~0x2000u; break;
    }
}

void Regenerador::DamageVoice(World& world)
{
    // em36DmVoice: its pain voice, and the Iron Maiden's spines' sound 8/0x36
    Voice(world, 0x38);
    if (Spined())
        world.Sound(8, 0x36, &place);
}

bool Regenerador::SpineSweep(World& world)
{
    // em36AtkCk of attack 1 (em36_atk_tbl's: 1500 mm, 780 of his life): its root swept from last frame against him, once an attack;
    // his blood (EmSubBloodSet) and the spines' sound 8/0x35
    Vec3 now = PartWorld(0), was = m_rootOld;
    m_rootOld = now;
    if (m_attackHit || world.PlayerLife() <= 0 || world.PlayerHurtNow() || world.PlayerHeld())
        return false;
    if (!PlayerInSweep(was, now, 1500.0f, world.PlayerPlace()))
        return false;
    m_attackHit = true;
    world.Sound(8, 0x35, &place);
    LifeDown(world, 780, false);
    world.EffectOf(Em36Effects, 0x2D, world.PlayerPlace());
    return true;
}

void Regenerador::SpineAttack(World& world)
{
    // SpineAtk (0xA3): the spines burst out on its free bit 0 (flags 0xA000: the bigger ones), the stab swept from its root; a hit,
    // the roar; else the walk
    m_flags |= 0x10;
    if (step == 0)
    {
        SetMotion(world, 0x0A3, 0x0A4, 5, Plain);
        m_attackHit = false;
        m_timer2 = 23;
        m_rootOld = PartWorld(0);
        step = 1;
    }
    if (Moved())
    {
        if (m_attackHit)
        {
            m_wait = 0;
            Set(RThreat);
        }
        else
            Set(RWalk);
    }
    else if (motion.keyOld.free & 1)
    {
        m_flags |= 0xA000;
        SpineSweep(world);
    }
    else
        m_rootOld = PartWorld(0);
}

void Regenerador::SpineCatchHit(World& world)
{
    // SpineCatchHit: him reeled onto its spines, 1100 of his life at once; the kill (0x9E, him dead) or the survived (0x9D), its
    // sound 8/0x35; the spines out (0x6000) 45 frames, or for good once he is dead; survived, let go and the roar
    m_flags |= 0x10;
    if (step == 0)
    {
        LifeDown(world, 1100, false);
        SetMotion(world, world.PlayerLife() <= 0 ? 0x09E : 0x09D, NoSequence, 0, Plain);
        HoldPlayer(world, 0.0f, -50.16f, 887.11f, World::HeldMotion::Strangled);
        world.Sound(8, 0x35, &place);
        world.EffectOf(Em36Effects, world.PlayerLife() <= 0 ? 0x45 : 0x44, world.PlayerPlace());
        m_timer = 10;
        m_timer2 = 45;
        step = 1;
    }
    bool ended;
    if (m_timer)
    {
        m_timer--;
        ended = CatchMove(world) != 0;
    }
    else
        ended = Move() != 0;
    if (m_timer2)
    {
        m_timer2--;
        m_flags |= 0x6000;
    }
    if (world.PlayerLife() <= 0)
        m_flags |= 0x6000;
    if (ended && world.PlayerLife() > 0)
    {
        world.ReleasePlayer();
        Set(RThreat);
    }
}

void Regenerador::FloorWalk(World& world)
{
    // D_Walk (0xA1): the Iron Maiden crawling at him, pi/32 a frame; each run of it the quarter turn past 30 degrees, D_Wait within
    // 1 m (or him dead), the legs' regrowth, or up; meanwhile its spines from the floor within 1.5 m
    m_flags |= 0xB0;
    if (step == 0)
    {
        SetMotion(world, 0x0A1, 0x0A2, 10, Looping);
        step = 1;
    }
    facing = Limit(facing + Muku(m_target, facing, 0.09817477f));
    if (Moved())
    {
        if (m_targetAngleAbs > 0.5235988f)
            Set(RFloorTurn);
        else if (world.PlayerLife() <= 0 || m_toPlayer2 < 1000000.0f)
            Set(RFloorWait);
        else if (m_limbTimer[RightLeg] == 0 && m_limbTimer[LeftLeg] == 0)
            Set(RRegrowFoot);
        else if (!(m_flags2 & 0xC))
            Set(RWakeup);
    }
    else if (m_wait == 0)
    {
        Vec3 v = (m_flags2 & 0x10) || world.GameLevel() <= 2 ? world.PlayerPlace() : PlayerAhead(world, 10.0f);
        float d = (place[0] - v[0]) * (place[0] - v[0]) + (place[2] - v[2]) * (place[2] - v[2]);
        if ((m_flags & 1) && d < 2250000.0f)
        {
            m_wait = 90;
            Set(RFloorSpineAttack);
            return;
        }
    }
    Breath(world);
}

void Regenerador::FloorSpineAttack(World& world)
{
    // D_SpineAtk (0xA5): the spines from the floor on its free bit 0 (0xA000); then 30 frames of D_Wait
    m_flags |= 0xB0;
    if (step == 0)
    {
        SetMotion(world, 0x0A5, 0x0A6, 5, Plain);
        m_attackHit = false;
        m_timer2 = 23;
        m_rootOld = PartWorld(0);
        step = 1;
    }
    if (Moved())
    {
        m_wait = 30;
        Set(RFloorWait);
    }
    else if (motion.keyOld.free & 1)
    {
        m_flags |= 0xA000;
        SpineSweep(world);
    }
    else
        m_rootOld = PartWorld(0);
}
}  // namespace re4
