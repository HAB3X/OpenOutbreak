// Resident Evil 4's Armadura (re4_armadura.h)
#include "re4_armadura.h"

#include <algorithm>
#include <cmath>

namespace re4
{
namespace
{
// em3c's archive (the decomp's arc/em3c.h numbers, as the pack's motions are named): the light set's and the second set's
constexpr int MotionWait[2] = {0x10, 0x2A}, MotionWalk[2] = {0x11, 0x2B}, SeqWalk[2] = {0x12, 0x2C}, MotionRun[2] = {0x13, 0x2D},
              SeqRun[2] = {0x14, 0x2E}, MotionStart[2] = {0x19, 0x33}, SeqStart[2] = {0x1A, 0x34}, MotionTurn[2] = {0x1B, 0x35},
              SeqTurn[2] = {0x1C, 0x36}, MotionSwing[2] = {0x1D, 0x37}, SeqSwing[2] = {0x1E, 0x38}, MotionKick[2] = {0x1F, 0x39},
              SeqKick[2] = {0x20, 0x3A}, MotionDmFront[2] = {0x21, 0x3B}, SeqDmFront[2] = {0x22, 0x3C}, MotionDmBack[2] = {0x23, 0x3D},
              SeqDmBack[2] = {0x24, 0x3E}, MotionDmBig[2] = {0x25, 0x3F}, SeqDmBig[2] = {0x26, 0x40}, MotionDmHead[2] = {0x27, 0x41},
              SeqDmHead[2] = {0x28, 0x42}, MotionCore[2] = {0x29, 0x43};
// em3cSetParasite's heads: the light armour's (entry 71, obj16 type 0xB) and its tentacles (entry 68, type 0xC on its parts
// 0x16-0x19), the dark armour's (entry 82, type 0xD); their motions (setMotData), the tentacles' loop
constexpr int LightCore = 71, Tentacle = 68, DarkCore = 82, TentacleLoop = 0x4A;
constexpr std::array<int, 11> LightCoreMotions = {0x4D, 0x4E, 0x52, 0x54, 0x55, 0x55, 0x55, 0x4F, 0x53, 0x50, 0x51};
constexpr std::array<int, 11> DarkCoreMotions = {0x58, 0x58, 0x59, 0x5A, 0x5E, 0x5C, 0x5F, 0x5B, 0x5B, 0x5D, 0x5D};
// em3c.snd: its step, its death, its head burst, the burst head landing, the swing or kick landing, a hit (the body, the neck,
// the head), the head reaction, the voices of its parasite (light, dark), the parasite hit, its death, the item
constexpr int SoundStep = 0, SoundDie = 4, SoundBurst = 7, SoundHeadLand = 8, SoundStrike = 9, SoundBody = 0xE, SoundHead = 0xF,
              SoundHeadHit = 0x11, SoundDarkVoice = 0x30, SoundGrow = 0x36, SoundCoreHit = 0x37, SoundNeck = 0x38, SoundLightVoice = 0x3A,
              SoundCoreDie = 0x3D, SoundGone = 0x3E;
// em3c_atk_tbl: the swing (0) and the kick (1): their sphere and power
constexpr float StrikeRadius = 400.0f;
constexpr int StrikePower[2] = {0x30C, 0x17C};
constexpr int Weapon = 0x1A;             // its weapon's part (GetPartsAddr 0x1A)
constexpr float Deg120 = 2.0943952f;
constexpr float SixMetres2 = 36000000.0f;
// its body's bones' parents (re4_bin.read of em3c.dat's entries 1 and 5, alike): a part hanging on a falling piece follows it
constexpr int BodyParent[31] = {-1, 0, 1, 2, 3, 2, 5, 5, 7, 8, 9, 2, 11, 11, 13, 14, 15, 0, 17, 18, 19, 20, 17, 22, 23, 24, 16, 5, 11, 5, 11};
// em3c_bomb_parts and em3c_bomb_time: the parts that fall apart and the frames each waits; em3c_bomb_pt: each kind's five points
constexpr int BombParts[25] = {0x01, 0x03, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
                               0x10, 0x11, 0x12, 0x13, 0x14, 0x16, 0x17, 0x18, 0x1B, 0x1C, 0x1D, 0x1E};
constexpr int BombTime[25] = {3, 2, 6, 5, 4, 3, 2, 1, 6, 5, 4, 3, 2, 1, 4, 5, 6, 7, 4, 5, 6, 5, 5, 5, 4};
constexpr float BombPoint[5][5][3] = {
    {{0, 0, 300}, {0, 0, -300}, {300, 0, 0}, {-300, 0, 0}, {0, 300, 0}},
    {{0, 0, 300}, {0, 0, -300}, {300, 0, 0}, {-300, 0, 0}, {0, 600, 0}},
    {{0, 0, 200}, {0, 0, -200}, {200, 0, 0}, {-200, 0, 0}, {0, -500, 0}},
    {{0, 0, 200}, {0, 0, -200}, {200, 0, 0}, {-200, 0, 0}, {0, -600, 0}},
    {{0, 0, 2000}, {0, 0, -500}, {200, 0, 0}, {-200, 0, 0}, {0, 300, 0}},
};

int BombKind(int bone)
{
    switch (bone)
    {
    case 1: return 1;
    case 0x10: return 4;
    case 0x12:
    case 0x16: return 2;
    case 0x11:
    case 0x13:
    case 0x14:
    case 0x17:
    case 0x18: return 3;
    default: return 0;
    }
}

Vec3 Normalized(const Vec3& v)
{
    float l = std::sqrt(Length2(v));
    return l > 1e-6f ? Vec3{v[0] / l, v[1] / l, v[2] / l} : Vec3{0.0f, 0.0f, 1.0f};
}

Vec3 Cross(const Vec3& a, const Vec3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
}  // namespace

Mat4 Armadura::Frame() const
{
    // its model's frame: its place, its facing, 1.2 times its size (em3cModelInit's scale)
    const float c = std::cos(facing), s = std::sin(facing), k = Scale();
    return {{{c * k, 0.0f, s * k, m_drawPlace[0]}, {0.0f, k, 0.0f, m_drawPlace[1]}, {-s * k, 0.0f, c * k, m_drawPlace[2]}, {0, 0, 0, 1}}};
}

Mat4 Armadura::PartRoom(int bone) const
{
    if (pose.size() <= static_cast<size_t>(bone))
        return Frame();
    return Product(Frame(), pose[static_cast<size_t>(bone)]);
}

void Armadura::Motion2(World& world, int light, int lightSeq, int dark, int darkSeq, int blend, std::uint32_t flags, int frame)
{
    SetMotion(world, m_secondSet ? dark : light, m_secondSet ? darkSeq : lightSeq, blend, flags, frame);
}

void Armadura::Start(World& world)
{
    // em3c_R0_Init: the head's own life (a 14th of its life and 1-25 more) and count (1-3), its motions' set (types 1, 3), its start
    // by its placement's set: 1 still armour until its flag bit 0 (StartWait); 0 (and 2, whose ambush isn't ported) Wait
    m_started = true;
    m_life = m_lifeMax = hp;
    m_headLife = m_lifeMax / 14 + static_cast<int>(Rnd(world.Random()) % 25) + 1;
    m_headCount = static_cast<int>(Rnd(world.Random()) % 3) + 1;
    m_secondSet = type == 1 || type == 3;
    m_drawPlace = place;
    m_placeLast = place;
    m_playerPast[0] = m_playerPast[1] = world.PlayerPlace();
    if (set == 1)
    {
        m_wait = true;
        Set(RStartWait);
    }
    else
        Set(RWait);
    Motion2(world, MotionWait[0], NoSequence, MotionWait[1], NoSequence, 0, Plain);
    Move();
}

void Armadura::Look(World& world)
{
    // em3cRouteCk, once in 4 frames (its set number's): a point beside him by its set number (none, 1.5 m or 2 m to either side,
    // scaled by his distance up to 6 m), pulled 350 mm in front of a wall between, its way there (straight: RE4's route finding
    // isn't here) and its distance to him
    if (hp <= 0 || (m_frames & 3) != (m_setNumber & 3))
        return;
    const Vec3 player = world.PlayerPlace();
    float spread = std::min(std::sqrt(m_toPlayer2), 6000.0f) / 6000.0f;
    static const float Side[5] = {0.0f, 1500.0f, -1500.0f, 2000.0f, -2000.0f};
    Vec3 aside = Plus(player, Turned({spread * Side[m_setNumber % 5], 500.0f, 0.0f}, world.PlayerFacing()));
    Vec3 top = Plus(player, {0.0f, 500.0f, 0.0f}), at, normal;
    if (world.SceneryHit(top, aside, at, normal))
    {
        Vec3 back = Normalized(Minus(top, at));
        aside = Plus(at, {back[0] * 350.0f, back[1] * 350.0f, back[2] * 350.0f});
    }
    m_flags &= ~1u;
    if (world.LineClear(Plus(place, {0.0f, 500.0f, 0.0f}), aside))
        m_flags |= 1;
    m_routePlace = aside;
    m_routeAngle = Muku(aside, facing, Pi);
    m_routeAngleAbs = std::fabs(m_routeAngle);
    m_routeDistance = std::sqrt(Length2(Minus(player, place)));
}

bool Armadura::Find(World& world)
{
    // em3cFindCk: a way to him and him ahead (60 degrees) within 10 m, or a shot of his within 25 m of its way, or it hit
    if (m_flags & 0x80)
        return false;
    if (!(m_flags & 1))
        return false;
    if ((m_routeAngleAbs < 1.0471976f && m_toPlayer2 < 100000000.0f) || (world.PlayerFired() && m_routeDistance < 25000.0f))
    {
        m_flags |= 0x80;
        return true;
    }
    return false;
}

bool Armadura::Stays(World& world) const
{
    // em3cStayCk: others nearer him than it (one at rank 2 and under, two above) hold it back, unless he's over 5 m off with no way
    const Enemy* kin[16];
    int n = world.Kin(*this, kin, 16), nearer = 0;
    for (int i = 0; i < n; i++)
    {
        const auto* other = dynamic_cast<const Armadura*>(kin[i]);
        nearer += other && other->hp > 0 && !other->m_wait && other->m_routeDistance < m_routeDistance;
    }
    if (nearer <= (world.GameLevel() <= 2 ? 0 : 1))
        return false;
    return !(m_toPlayer2 > 25000000.0f && !(m_flags & 1));
}

void Armadura::SetAttackWait(World& world)
{
    m_attackWait = world.GameLevel() <= 1 ? 75 : world.GameLevel() <= 3 ? 60 : 45;
}

void Armadura::Choose(World& world, bool running)
{
    // Walk's and Run's choice: him (where he'll be, 18 frames on) in front within 2 m: its swing or kick (MoveAtk), or the dark
    // armour's parasite half the time when it may (CoreAtk); else behind it: Turn; walking, a run at rank 10, or (over 7 m off,
    // its run wait out, over rank 1) one half the time, else a run wait of 150
    Vec3 player = world.PlayerPlace();
    for (int k : {0, 2})
        player[k] += (player[k] - m_playerPast[1][k]) * 18.0f;
    float dx = place[0] - player[0], dz = place[2] - player[2];
    if (std::fabs(Muku(player, facing, Pi)) < HalfPi && dx * dx + dz * dz < 4000000.0f)
    {
        if ((type == 2 || type == 3) && m_core && (Rnd(world.Random()) & 1) && m_core->AttackEnabled())
            Set(RCoreAttack);
        else
            Set(RMoveAttack);
        return;
    }
    if (m_routeAngleAbs > Deg120)
    {
        Set(RTurn);
        return;
    }
    if (running)
        return;
    if (world.GameLevel() > 9)
        Set(RRun);
    else if (m_routeDistance > 7000.0f && m_runWait == 0 && world.GameLevel() > 1)
    {
        if (Rnd(world.Random()) % 10 > 4)
            m_runWait = 150;
        else
            Set(RRun);
    }
}

void Armadura::Step(World& world, Vec3& travel)
{
    m_frames++;
    if (!m_started)
        Start(world);
    else
        hp = m_life;
    m_travel = {};
    // cEm3c::move: the frame's flags cleared, its waits counted down (an attack waits 5 frames while he's hurt)
    m_flags &= ~0x707u;
    if (m_wait)
        m_flags |= 0x400;
    if (m_attackWait)
        m_attackWait--;
    if (m_runWait)
        m_runWait--;
    if (world.PlayerHurtNow() && m_attackWait <= 4)
        m_attackWait = 5;
    const Vec3 player = world.PlayerPlace();
    m_playerPast[1] = m_playerPast[0];
    m_playerPast[0] = player;
    float dx = player[0] - place[0], dy = player[1] - place[1], dz = player[2] - place[2];
    m_toPlayer2 = dx * dx + dy * dy + dz * dz;
    // its weapon's place the frames before (its swing's sweep starts two frames back)
    Vec3 weapon = MatApply(PartRoom(Weapon), {0.0f, 0.0f, 0.0f});
    if (!m_weaponKnown)
        m_weaponPast[0] = m_weaponPast[1] = weapon;
    m_weaponPast[1] = m_weaponPast[0];
    m_weaponPast[0] = weapon;
    m_weaponKnown = true;
    // HoseiCnt: it moved under half of what it meant to
    float wanted = std::hypot(m_travelLast[0], m_travelLast[2]), moved = std::hypot(place[0] - m_placeLast[0], place[2] - m_placeLast[2]);
    m_held = wanted > 0.0f && moved < wanted * 0.5f ? m_held + 1 : 0;
    m_placeLast = place;
    Look(world);
    if (group == 1)
    {
        switch (routine)
        {
        case RStartWait: StartWait(world); break;
        case RWalk: Walk(world); break;
        case RRun: Run(world); break;
        case RTurn: Turn(world); break;
        case RMoveAttack: MoveAttack(world); break;
        case RCoreAttack: CoreAttack(world); break;
        default: Wait(world); break;
        }
    }
    else if (group == 2)
    {
        m_flags |= 0x100;
        switch (routine)
        {
        case RNormal: DmNormal(world); break;
        case RBig: DmBig(world); break;
        default: DmHead(world); break;
        }
    }
    else
        Die(world);
    m_drawPlace = Plus(place, m_travel);
    BombControl(world);
    if (m_headOff && --m_headOff == 0)
        m_headHidden = true;
    // em3cFootSe: its step on the sequence's sounds 1 and 2
    if (motion.keyOld.sound == 1 || motion.keyOld.sound == 2)
        world.Sound(8, SoundStep, &m_drawPlace);
    // its parasite's voice every 30 frames while it lives; its heads stepped on its body as posed
    if (m_core && hp > 0)
    {
        if (m_coreVoice)
            m_coreVoice--;
        else
        {
            m_coreVoice = 30;
            world.Sound(8, (type == 2 || type == 3) ? SoundDarkVoice : SoundLightVoice, &m_drawPlace);
        }
    }
    if (m_core)
    {
        m_core->Step(world, PartRoom(m_core->Part()), *this, m_drawPlace);
        for (auto& tentacle : m_tentacles)
        {
            if (!m_core->Bones().empty() && static_cast<size_t>(tentacle->Part()) < m_core->Bones().size())
                tentacle->Step(world, m_core->Bones()[static_cast<size_t>(tentacle->Part())], *this, m_drawPlace);
        }
        if (m_core->Gone())
        {
            m_core.reset();
            m_tentacles.clear();
        }
    }
    m_life = hp;
    travel = m_travelLast = m_travel;
}

void Armadura::Hit(World& world, const re4::Hit& hit)
{
    // em3cDmCk: the incendiary and 0x16 nothing; it finds him; a hit's sound by where (the head, part 5; the neck, part 3; the
    // body); still armour, no life taken; else its damage (em3cSetDmVal: the weapon's, the game's here; the neck's x3), a flash or
    // 0x2A killing its parasite; then the head's own life and count (Dm_Head), below half its life the heavy stagger (Dm_Big), or
    // by weapon: the heavy ones a stagger, a near shotgun a flinch half the time
    if (!m_started || m_life <= 0)
    {
        hp = m_life;
        return;
    }
    const int w = hit.weapon;
    if (w == 0x14 || w == 0x16)
    {
        hp = m_life;
        return;
    }
    m_flags |= 0x80;
    m_hit = hit;
    m_near = hit.distance2 < SixMetres2;
    world.Sound(8, hit.part == 5 ? SoundHead : hit.part == 3 ? SoundNeck : SoundBody, &place);
    if (m_wait)
    {
        hp = m_life;
        return;
    }
    int damage = std::max(m_life - hp, 0);
    if (hit.part == 3)
        damage *= 3;
    hp = m_life - damage;
    if (m_core && (w == 0x17 || w == 0x2A))
        hp = 0;
    m_life = hp;
    if (hp <= 0)
    {
        if (m_core)
            world.Sound(8, SoundCoreDie, &place);
        SetIn(3, RDie);
        return;
    }
    if (m_flags & 0x300)
        return;
    if (hit.part == 5)
    {
        if (m_core)
            world.Sound(8, SoundCoreHit, &place);
        m_headLife -= damage;
        m_headCount--;
        if (m_headLife <= 0)
        {
            SetIn(2, RHead);
            return;
        }
        if (m_headCount <= 0)
        {
            m_headCount = static_cast<int>(Rnd(world.Random()) % 3) + 1;
            SetIn(2, RHead);
        }
        return;
    }
    if (hp < m_lifeMax / 2 && !(m_flags & 0x800))
    {
        SetIn(2, RBig);
        return;
    }
    switch (w)
    {
    case 0: case 1: case 2: case 3: case 4: case 9: case 0xA: case 0xB: case 0xC: case 0xE: case 0x10: case 0x11: case 0x1B:
    case 0x1D: case 0x26: case 0x27: case 0x28: case 0x2B:
        break;
    case 7: case 8: case 0x21:
        if (m_near && Rnd(world.Random()) % 10 > 4)
            SetIn(2, RNormal);
        break;
    default:
        SetIn(2, (Rnd(world.Random()) & 3) ? RBig : RNormal);
        break;
    }
}

void Armadura::StartWait(World& world)
{
    // StartWait (set 1): standing still as armour on its rising motion's first frame, no hits, until its flag bit 0; then it
    // rises at full life, has found him, and turns or walks
    m_flags |= 0x400;
    switch (step)
    {
    case 0:
    case 1:
        step = 1;
        Motion2(world, MotionStart[0], SeqStart[0], MotionStart[1], SeqStart[1], 0, Plain);
        Move();
        if (!(flag & 1))
            break;
        step = 2;
        [[fallthrough]];
    case 2:
        m_wait = false;
        hp = m_life = m_lifeMax;
        m_flags |= 0x80;
        Motion2(world, MotionStart[0], SeqStart[0], MotionStart[1], SeqStart[1], 0, Plain);
        step++;
        [[fallthrough]];
    case 3:
        if (Move())
            Set(m_routeAngleAbs > Deg120 ? RTurn : RWalk);
        break;
    }
}

void Armadura::Wait(World& world)
{
    // Wait: standing; once it has found him, not held back and its attack wait out, Turn or Walk
    switch (step)
    {
    case 0:
        Motion2(world, MotionWait[0], NoSequence, MotionWait[1], NoSequence, 10, Plain);
        step++;
        [[fallthrough]];
    case 1:
        Move();
        Find(world);
        if ((m_flags & 0x80) && !Stays(world) && m_attackWait == 0)
            Set(m_routeAngleAbs > Deg120 ? RTurn : RWalk);
        break;
    }
}

void Armadura::Walk(World& world)
{
    // Walk: at its point beside him (pi/64 a frame); at its loop's end held back: Wait; its attack wait within 2.5 m: Wait; else
    // Choose
    switch (step)
    {
    case 0:
    {
        const Motion* m = world.MotionOf(m_secondSet ? MotionWalk[1] : MotionWalk[0]);
        int frame = m ? static_cast<int>(static_cast<float>(m->last) * static_cast<float>(sub) / 256.0f) : 0;
        Motion2(world, MotionWalk[0], SeqWalk[0], MotionWalk[1], SeqWalk[1], 10, Looping, frame);
        step++;
        [[fallthrough]];
    }
    case 1:
        facing = Limit(facing + Muku(m_routePlace, facing, Pi / 64.0f));
        Move();
        if (m_looped && Stays(world))
        {
            Set(RWait);
            break;
        }
        if (m_attackWait && m_toPlayer2 < 6250000.0f)
        {
            Set(RWait);
            break;
        }
        Choose(world, false);
        break;
    }
}

void Armadura::Run(World& world)
{
    // Run: at its point beside him (pi/48 a frame); at its loop's end within 3 m with a way: Walk, held back: Wait; its attack
    // wait within 2.5 m: Wait; then Choose (no new run)
    switch (step)
    {
    case 0:
    {
        const Motion* m = world.MotionOf(m_secondSet ? MotionRun[1] : MotionRun[0]);
        int frame = m ? static_cast<int>(static_cast<float>(m->last) * static_cast<float>(sub) / 256.0f) : 0;
        Motion2(world, MotionRun[0], SeqRun[0], MotionRun[1], SeqRun[1], 5, Looping, frame);
        step++;
        [[fallthrough]];
    }
    case 1:
        facing = Limit(facing + Muku(m_routePlace, facing, Pi / 48.0f));
        Move();
        if (m_looped)
        {
            if (m_toPlayer2 < 9000000.0f && (m_flags & 1))
            {
                Set(RWalk);
                break;
            }
            if (Stays(world))
            {
                Set(RWait);
                break;
            }
        }
        if (m_attackWait && m_toPlayer2 < 6250000.0f)
            Set(RWait);
        if (routine == RRun)
            Choose(world, true);
        break;
    }
}

void Armadura::Turn(World& world)
{
    // Turn180: round, onto its point on its turning keys (pi/32 a frame); then Wait held back, else Walk
    switch (step)
    {
    case 0:
        Motion2(world, MotionTurn[0], SeqTurn[0], MotionTurn[1], SeqTurn[1], 5, Plain);
        m_turnTo = Limit(facing + Pi);
        step++;
        [[fallthrough]];
    case 1:
        if (motion.keyOld.free & 8)
        {
            float a = Muku(m_routePlace, m_turnTo, Pi / 32.0f);
            m_turnTo = Limit(m_turnTo + a);
            facing = Limit(facing + a);
        }
        if (Move())
            Set(Stays(world) ? RWait : RWalk);
        break;
    }
}

void Armadura::AttackCheck(World& world, int kind)
{
    // em3cAtkCk2 on its swing's keys: its weapon's way from two frames back to points 0, 0.5, 1 m (and 1.5 m for the light set)
    // along it, em3c_atk_tbl's sphere on him; a hit takes its power (the kick knocks him down, turned to it)
    if (m_attackHit || !(motion.keyOld.free & 1) || world.PlayerLife() <= 0 || world.PlayerHurtNow())
        return;
    const Mat4 weapon = PartRoom(Weapon);
    for (float along : {0.0f, 500.0f, 1000.0f, 1500.0f})
    {
        if (along > 1000.0f && m_secondSet)
            break;
        if (!PlayerInSweep(m_weaponPast[1], MatApply(weapon, {0.0f, 0.0f, along}), StrikeRadius, world.PlayerPlace()))
            continue;
        m_attackHit = true;
        LifeDown(world, StrikePower[kind], false);
        if (kind == 1 && world.PlayerLife() > 0)
        {
            // plemDmMStar: turned to face it (or away when it's behind him), knocked down
            const Vec3 player = world.PlayerPlace();
            float toIt = std::atan2(place[0] - player[0], place[2] - player[2]);
            bool behind = std::fabs(Limit(toIt - world.PlayerFacing())) >= HalfPi;
            world.MovePlayer({0.0f, 0.0f, 0.0f}, behind ? Limit(toIt + Pi) : toIt);
            world.HoldPlayer(World::HeldMotion::ArmaduraKnocked);
            world.ReleasePlayer();
        }
        world.Sound(8, SoundStrike, &place);
        return;
    }
}

void Armadura::MoveAttack(World& world)
{
    // MoveAtk: the kick (a lunge, from off to the side, half the time) or the swing, homing on him a while (20 frames; 10 at rank
    // 2 and under, 30 over 7); its strikes on its keys; then its attack wait and Wait when it hit or he's within 2.5 m, else Walk
    switch (step)
    {
    case 0:
    {
        Vec3 player = world.PlayerPlace();
        for (int k : {0, 2})
            player[k] += (player[k] - m_playerPast[1][k]) * 18.0f;
        bool kick = std::fabs(Muku(player, facing, Pi)) >= Pi / 12.0f;
        if (Rnd(world.Random()) % 10 > 4)
            kick = false;
        m_timer = world.GameLevel() <= 2 ? 10 : world.GameLevel() > 7 ? 30 : 20;
        if (kick)
        {
            Motion2(world, MotionKick[0], SeqKick[0], MotionKick[1], SeqKick[1], 5, Looping);
            m_timer = 0;
            m_attackType = 1;
        }
        else
        {
            Motion2(world, MotionSwing[0], SeqSwing[0], MotionSwing[1], SeqSwing[1], 5, Looping);
            m_attackType = 0;
        }
        m_attackHit = false;
        step++;
        [[fallthrough]];
    }
    case 1:
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(m_routePlace, facing, Pi / 32.0f));
        }
        if (Move() || m_looped)
        {
            if (m_attackHit || m_toPlayer2 < 6250000.0f)
            {
                SetAttackWait(world);
                Set(RWait);
            }
            else
                Set(RWalk);
        }
        else
            AttackCheck(world, m_attackType);
        break;
    }
}

void Armadura::CoreAttack(World& world)
{
    // CoreAtk: the light armour stands 120 frames while its parasite bites (setAtk); the dark one leans in (its motion) while its
    // parasite goes for his head (setCritical); then as MoveAtk's end, by whether the parasite hit
    switch (step)
    {
    case 0:
        if (type == 2 || type == 3)
        {
            sub = 1;
            SetMotion(world, m_secondSet ? MotionCore[1] : MotionCore[0], NoSequence, 10, Plain);
            if (m_core)
                m_core->SetCritical();
        }
        else
        {
            sub = 0;
            Motion2(world, MotionWait[0], NoSequence, MotionWait[1], NoSequence, 10, Plain);
            if (m_core)
                m_core->SetAttack(0);
        }
        m_timer = 120;
        m_attackHit = false;
        step++;
        [[fallthrough]];
    case 1:
    {
        bool ended = Move() != 0;
        bool end = sub == 0 ? (m_timer ? (m_timer--, false) : true) : ended;
        if (m_core && m_core->AttackHit())
            m_attackHit = true;
        if (end)
        {
            if (m_attackHit)
            {
                SetAttackWait(world);
                Set(RWait);
            }
            else
                Set(RWalk);
        }
        break;
    }
    }
}

void Armadura::AfterHit(World& world)
{
    // the damage routines' end: a run at rank 10, or (over 7 m off, its run wait out, over rank 1) one half the time, else Walk
    if (world.GameLevel() > 9)
        Set(RRun);
    else if (m_routeDistance > 7000.0f && m_runWait == 0 && world.GameLevel() > 1 && Rnd(world.Random()) % 10 > 4)
        Set(RRun);
    else
        Set(RWalk);
}

void Armadura::DmNormal(World& world)
{
    // Dm_Normal: the flinch from the front, the back, or (half the time) the heavy stagger
    switch (step)
    {
    case 0:
    {
        int dir = std::fabs(Muku(m_hit.from, facing, Pi)) < HalfPi ? 0 : 1;
        if (Rnd(world.Random()) & 1)
            dir = 2;
        if (dir == 0)
            Motion2(world, MotionDmFront[0], SeqDmFront[0], MotionDmFront[1], SeqDmFront[1], 5, Plain);
        else if (dir == 1)
            Motion2(world, MotionDmBack[0], SeqDmBack[0], MotionDmBack[1], SeqDmBack[1], 5, Plain);
        else
            Motion2(world, MotionDmBig[0], SeqDmBig[0], MotionDmBig[1], SeqDmBig[1], 5, Plain);
        step++;
        [[fallthrough]];
    }
    case 1:
        if (Move())
            AfterHit(world);
        break;
    }
}

void Armadura::DmBig(World& world)
{
    // Dm_Big: the heavy stagger; below half its life with no parasite yet, its head bursts 60 frames in
    switch (step)
    {
    case 0:
        Motion2(world, MotionDmBig[0], SeqDmBig[0], MotionDmBig[1], SeqDmBig[1], 5, Plain);
        m_timer = 60;
        step++;
        [[fallthrough]];
    case 1:
        if (Move())
            AfterHit(world);
        else if (hp < m_lifeMax / 2 && !(m_flags & 0x800) && m_timer && --m_timer == 0)
            BombHead(world);
        break;
    }
}

void Armadura::DmHead(World& world)
{
    // Dm_Head: the head's reaction (no other head hit restarts it), its sound; its head's life used up, it bursts on the key
    m_flags |= 0x200;
    switch (step)
    {
    case 0:
        Motion2(world, MotionDmHead[0], SeqDmHead[0], MotionDmHead[1], SeqDmHead[1], 5, Plain);
        world.Sound(8, SoundHeadHit, &place);
        step++;
        [[fallthrough]];
    case 1:
        if (Move())
            AfterHit(world);
        else if ((motion.keyOld.free & 1) && m_headLife <= 0)
            BombHead(world);
        break;
    }
}

void Armadura::Die(World& world)
{
    // Die_Normal: its sound, its parasite let go (fading on its own), the armour falling apart; 60 frames on its item and its last
    // sound, then fading out (1/35 a frame) for good
    switch (step)
    {
    case 0:
        m_timer = 60;
        world.Sound(8, SoundDie, &place);
        if (m_core)
            m_core->ClearLostWait();
        BombAll(world, 0);
        step++;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            if (--m_timer == 0)
            {
                if (item >= 0)
                    world.DropItem(item, std::max(itemCount, 1), place);
                world.Sound(8, SoundGone, &place);
            }
        }
        else
        {
            m_visible -= 0.02857f;
            if (m_visible <= 0.0f)
            {
                m_visible = 0.0f;
                step++;
            }
        }
        break;
    default: break;
    }
}

void Armadura::BombAll(World& world, int delay)
{
    // em3cPartsBombSet: every part of em3c_bomb_parts not already falling a piece, its five points where its frame puts them, a
    // random push each, waiting `delay` and its own time
    for (int i = 0; i < 25; i++)
    {
        const int bone = BombParts[i];
        auto existing = std::find_if(m_pieces.begin(), m_pieces.end(), [bone](const Piece& p) { return p.bone == bone; });
        if (existing != m_pieces.end() && existing->falling)
            continue;
        Piece piece;
        piece.bone = bone;
        piece.kind = BombKind(bone);
        piece.room = PartRoom(bone);
        piece.loose = piece.falling = true;
        for (int j = 0; j < 5; j++)
        {
            const float* pt = BombPoint[piece.kind][j];
            piece.point[j] = MatApply(piece.room, {pt[0], pt[1], pt[2]});
            piece.speed[j] = {Rand11(world.Random()) * 50.0f, Rand11(world.Random()) * 30.0f, Rand11(world.Random()) * 50.0f};
        }
        piece.delay = delay + BombTime[i];
        if (existing != m_pieces.end())
            *existing = piece;
        else
            m_pieces.push_back(piece);
    }
}

void Armadura::BombHead(World& world)
{
    // em3cPartsBombHead: once, its head (part 3) a piece pushed 10 mm ahead, hidden 45 frames on, its sound, and the Plaga in its
    // place
    m_headLife = 0;
    if (m_flags & 0x10)
        return;
    Piece piece;
    piece.bone = 3;
    piece.kind = 0;
    piece.room = PartRoom(3);
    piece.loose = piece.falling = true;
    const Vec3 push = Turned({0.0f, 0.0f, 10.0f}, facing);
    for (int j = 0; j < 5; j++)
    {
        const float* pt = BombPoint[0][j];
        piece.point[j] = MatApply(piece.room, {pt[0], pt[1], pt[2]});
        piece.speed[j] = {Rand11(world.Random()) * 10.0f + push[0], Rand11(world.Random()) * 10.0f + push[1],
                          Rand11(world.Random()) * 10.0f + push[2]};
    }
    m_pieces.push_back(piece);
    m_headOff = 45;
    m_flags |= 0x10;
    world.Sound(8, SoundBurst, &place);
    SetParasite(world);
}

void Armadura::SetParasite(World& world)
{
    // em3cSetParasite: the light armour's head (0xB) 200 mm over its part 2, with its four tentacles on the head's parts
    // 0x16-0x19 each a quarter of their loop on; the dark armour's (0xD); its knock-down; its sound
    m_flags |= 0x800;
    const bool light = !(type == 2 || type == 3);
    m_core = std::make_unique<HeadParasite>(light ? 0xB : 0xD, light ? LightCore : DarkCore, 2, Vec3{0.0f, 200.0f, 0.0f}, Vec3{0, 0, 0});
    m_core->SetMotions(light ? LightCoreMotions : DarkCoreMotions, true);
    if (light)
    {
        const Motion* loop = world.MotionOf(TentacleLoop);
        int quarter = loop ? loop->last / 4 : 0;
        const Vec3 turns[4] = {{-0.6632251f, 0, 0}, {0, 0, 0.61086524f}, {0, 0, -0.5235988f}, {0, 0, 0}};
        for (int i = 0; i < 4; i++)
        {
            auto tentacle = std::make_unique<HeadParasite>(0xC, Tentacle, 0x16 + i, Vec3{0, 0, 0}, turns[i]);
            tentacle->SetLoop(world, TentacleLoop, quarter * i);
            m_tentacles.push_back(std::move(tentacle));
        }
    }
    Vec3 neck = MatApply(PartRoom(3), {0, 0, 0});
    world.Sound(8, SoundGrow, &neck);
}

void Armadura::BombControl(World& world)
{
    // em3cPartsBombControl: each falling piece past its wait: 10 a frame of gravity, its points moved, five passes keeping each pair
    // at its rest distance and above its floor (its feet), those on the floor slowed and bounced, the rest's speed from where they
    // went (0.999); still (its speeds' squares under 1), it lies; its frame from its points (its z from 1 to 0, its x from 3 to
    // 2, its middle between 0 and 1)
    for (Piece& piece : m_pieces)
    {
        if (!piece.falling)
            continue;
        if (piece.delay)
        {
            piece.delay--;
            continue;
        }
        Vec3 old[5];
        for (int k = 0; k < 5; k++)
        {
            piece.speed[k][1] -= 10.0f;
            old[k] = piece.point[k];
            piece.point[k] = Plus(piece.point[k], piece.speed[k]);
        }
        unsigned grounded = 0;
        for (int n = 0; n < 5; n++)
        {
            for (int j = 0; j < 5; j++)
            {
                for (int k = 0; k < 5; k++)
                {
                    if (j == k)
                        continue;
                    const float* pj = BombPoint[piece.kind][j];
                    const float* pk = BombPoint[piece.kind][k];
                    float rest = std::sqrt((pj[0] - pk[0]) * (pj[0] - pk[0]) + (pj[1] - pk[1]) * (pj[1] - pk[1]) + (pj[2] - pk[2]) * (pj[2] - pk[2]));
                    Vec3 d = Minus(piece.point[k], piece.point[j]);
                    float length = std::sqrt(Length2(d));
                    if (length < 1e-6f)
                        continue;
                    float s = (rest - length) * 0.5f / length;
                    Vec3 by = {d[0] * s, d[1] * s, d[2] * s};
                    piece.point[k] = Plus(piece.point[k], by);
                    piece.point[j] = Minus(piece.point[j], by);
                    for (int q : {j, k})
                    {
                        if (piece.point[q][1] < m_drawPlace[1])
                        {
                            piece.point[q][1] = m_drawPlace[1];
                            grounded |= 1u << q;
                        }
                    }
                }
            }
        }
        float sum = 0.0f;
        for (int j = 0; j < 5; j++)
        {
            if ((grounded >> j) & 1)
            {
                piece.speed[j][0] *= 0.8f;
                piece.speed[j][1] *= Rand01(world.Random()) * 0.2f - 0.6f;
                piece.speed[j][2] *= 0.8f;
                if (piece.bone == 3 && (m_flags & 0x50) == 0x10)
                {
                    world.Sound(8, SoundHeadLand, &m_drawPlace);     // the burst head landing, once
                    m_flags |= 0x40;
                }
            }
            else
            {
                Vec3 v = Minus(piece.point[j], old[j]);
                piece.speed[j] = {v[0] * 0.999f, v[1] * 0.999f, v[2] * 0.999f};
            }
            sum += Length2(piece.speed[j]);
        }
        if (sum < 1.0f)
            piece.falling = false;
        Vec3 c = Normalized(Minus(piece.point[0], piece.point[1]));
        Vec3 a = Minus(piece.point[2], piece.point[3]);
        Vec3 b = Normalized(Cross(c, a));
        a = Normalized(Cross(b, c));
        Vec3 middle = {(piece.point[0][0] + piece.point[1][0]) * 0.5f, (piece.point[0][1] + piece.point[1][1]) * 0.5f,
                       (piece.point[0][2] + piece.point[1][2]) * 0.5f};
        piece.room = {{{a[0], b[0], c[0], middle[0]}, {a[1], b[1], c[1], middle[1]}, {a[2], b[2], c[2], middle[2]}, {0, 0, 0, 1}}};
    }
}

void Armadura::Repose(std::vector<Mat4>& world) const
{
    // its pieces in its model space (their room frames against its own), what hangs on a piece and isn't one following it, and its
    // head (parts 3, 4) shrunk to nothing once its HeadOffTimer has run out
    if (m_pieces.empty() && !m_headHidden)
        return;
    const float c = std::cos(facing), s = std::sin(facing), k = 1.0f / Scale();
    const Mat4 back = {{{c * k, 0.0f, -s * k, 0.0f}, {0.0f, k, 0.0f, 0.0f}, {s * k, 0.0f, c * k, 0.0f}, {0, 0, 0, 1}}};
    const Mat4 toModel = Product(back, {{{1, 0, 0, -m_drawPlace[0]}, {0, 1, 0, -m_drawPlace[1]}, {0, 0, 1, -m_drawPlace[2]}, {0, 0, 0, 1}}});
    const std::vector<Mat4> before = world;
    std::vector<bool> moved(world.size(), false);
    for (const Piece& piece : m_pieces)
    {
        if (piece.loose && static_cast<size_t>(piece.bone) < world.size())
        {
            world[static_cast<size_t>(piece.bone)] = Product(toModel, piece.room);
            moved[static_cast<size_t>(piece.bone)] = true;
        }
    }
    {
        for (size_t i = 0; i < world.size() && i < 31; i++)
        {
            int parent = BodyParent[i];
            if (moved[i] || parent < 0 || !moved[static_cast<size_t>(parent)])
                continue;
            // its frame against its parent's as posed, on its parent's new one
            const Mat4& p = before[static_cast<size_t>(parent)];
            Mat4 inverse = IdentityMat();
            for (int r = 0; r < 3; r++)
            {
                float l2 = p[0][r] * p[0][r] + p[1][r] * p[1][r] + p[2][r] * p[2][r];
                for (int q = 0; q < 3; q++)
                    inverse[r][q] = l2 > 0.0f ? p[q][r] / l2 : 0.0f;
                inverse[r][3] = 0.0f;
            }
            for (int r = 0; r < 3; r++)
                inverse[r][3] = -(inverse[r][0] * p[0][3] + inverse[r][1] * p[1][3] + inverse[r][2] * p[2][3]);
            world[i] = Product(world[static_cast<size_t>(parent)], Product(inverse, before[i]));
            moved[i] = true;
        }
    }
    if (m_headHidden)
    {
        for (size_t bone : {size_t{3}, size_t{4}})
        {
            if (bone < world.size())
            {
                for (int r = 0; r < 3; r++)
                    for (int q = 0; q < 3; q++)
                        world[bone][r][q] = 0.0f;
            }
        }
    }
}

void Armadura::Objects(std::vector<DrawnObject>& out) const
{
    if (!m_core)
        return;
    auto add = [&out](const HeadParasite& head) {
        if (!head.Gone() && !head.Bones().empty())
            out.push_back({head.Entry(), head.Bones(), head.Fade()});
    };
    add(*m_core);
    for (const auto& tentacle : m_tentacles)
        add(*tentacle);
}
}  // namespace re4
