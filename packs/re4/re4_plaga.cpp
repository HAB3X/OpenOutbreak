// Resident Evil 4's em25, the Plaga (re4_plaga.h). The routine numbers (r_no_1), motion numbers (the decomp's, in em25's archive) and
// constants are em25.cpp's; distances there are squared millimetres
#include "re4_plaga.h"

#include "re4_math.h"
#include "re4_thrown.h"
#include "re4_world.h"

#include <algorithm>
#include <cmath>

namespace re4
{
namespace
{
namespace fx = effects;

// em25's routines (r_no_1 of r_no_0 1: Em25_R1_move_tbl), damage (r_no_0 2) and death (r_no_0 3)
enum Routine
{
    RHide = 0,
    RBirth = 1,
    RWait = 2,
    RWalk = 3,
    RRun = 4,
    RTurn90 = 5,
    RJumpAttack = 6,
    RBite = 7,
    RAppear = 8,
    RAttachedWait = 9,
    RAttachedAttack = 0xA,
    RAttachedPoison = 0xB,
};
enum Damage
{
    DAttached = 0,
    DGoOut = 1,
    DSmall = 2,
    DBig = 3,
};
enum Die
{
    XAttached = 0,
    XNormal = 1,
    XBig = 2,
};
constexpr int Em25Effects = 29;     // EFF_EM25
// On its host its motions keep their root's place in the pose (em25OnParent's Mot_flag 0x40000000: no travel of its own)
constexpr std::uint32_t OnHost = 0, OnHostLooping = Loop;
constexpr int AliveFrames = 900;
// em25_atk_tbl: 0 the floor bite (300 mm round, 500, its flag 4: left alive), 1 the bite from the host (500 mm, 800)
struct Attack
{
    float radius;
    int power;
    bool spare;
};
constexpr Attack Attacks[2] = {{300.0f, 500, true}, {500.0f, 800, false}};

fx::Mtx Placed(const Vec3& place, float turn, float scale)
{
    fx::Mtx m = fx::RotMatrix({0.0f, turn, 0.0f});
    for (int r = 0; r < 3; r++)
    {
        for (int k = 0; k < 3; k++)
            m[r][k] *= scale;
        m[r][3] = place[r];
    }
    return m;
}

fx::Mtx Of(const Mat4& m)
{
    fx::Mtx out{};
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < 4; k++)
            out[r][k] = m[r][k];
    return out;
}
}  // namespace

fx::Mtx Plaga::HostPart() const
{
    if (m_host == nullptr || m_host->pose.size() <= static_cast<std::size_t>(m_hostPart))
        return Placed(place, facing, 1.0f);
    return fx::Concat(Placed(m_host->place, m_host->facing, 1.0f), Of(m_host->pose[static_cast<std::size_t>(m_hostPart)]));
}

fx::Mtx Plaga::Frame() const
{
    // em->mat: on its host's part (em25OnParent: the part's matrix, then its own turn, place and scale), else its own place
    if (mode == 1 && m_host != nullptr)
        return fx::Concat(HostPart(), Placed(m_local, m_localTurn, scale));
    return Placed(place, facing, scale);
}

Vec3 Plaga::PartWorld(int part) const
{
    if (pose.size() <= static_cast<std::size_t>(part))
        return {place[0], place[1], place[2]};
    return fx::Apply(Frame(), {pose[static_cast<std::size_t>(part)][0][3], pose[static_cast<std::size_t>(part)][1][3],
                               pose[static_cast<std::size_t>(part)][2][3]});
}

// ---- what its host asks --------------------------------------------------------------------------------------------------

void Plaga::SetParent(const Enemy& host, int part)
{
    m_host = &host;
    m_hostPart = part;
    m_local = {};
    m_localTurn = 0.0f;
    m_dead = false;
    mode = 1;
    Set(RAppear);
}

void Plaga::SetAttack()
{
    Set(RAttachedAttack);
    m_attackHit = false;
}

void Plaga::SetPoison() { Set(RAttachedPoison); }

void Plaga::SetDamage() { SetIn(2, DAttached); }

void Plaga::GoOut(bool knocked) { SetIn(2, DGoOut, 0, knocked ? 1 : 0); }

void Plaga::SetDie() { SetIn(3, XAttached); }

void Plaga::HostGone()
{
    m_host = nullptr;
    Set(RHide);
}

// ---- a frame -----------------------------------------------------------------------------------------------------------

void Plaga::Route(World& world)
{
    // em25RouteCk, for a floor Plaga: the way to the player (Go_pos: RE4's route; here straight at him, found when nothing of the
    // room stands between) and how far it would turn to it
    if (hp <= 0 || mode != 0)
        return;
    Vec3 player = world.PlayerPlace();
    Vec3 a{place[0], place[1] + 500.0f, place[2]}, b{player[0], player[1] + 500.0f, player[2]};
    if (world.LineClear(a, b))
        m_flags |= 1;
    float dx = player[0] - place[0], dz = player[2] - place[2];
    m_toPlayer2 = dx * dx + dz * dz;
    m_goAngle = std::fabs(Muku(player, facing, Pi));
}

void Plaga::Step(World& world, Vec3& travel)
{
    // cEm25::move: its waits counted down (and while the player reels from a hit, it won't attack for 120 frames), the way to
    // him, then its routine; on its host it rides the host's part (no travel of its own), on the floor its motion moves it
    m_travel = {};
    m_flags &= ~0x2Fu;
    if (m_aliveTimer)
        m_aliveTimer--;
    if (m_attackWait)
        m_attackWait--;
    if (world.PlayerHurtNow())
        m_attackWait = 120;
    Route(world);
    switch (group)
    {
    case 1:
        if (routine == RJumpAttack && (motion.keyOld.free & 1) && CatchCheck(world))
            Set(RBite);    // br_JumpAtk
        switch (routine)
        {
        case RHide: Hide(world); break;
        case RBirth: Birth(world); break;
        case RWait: Wait(world); break;
        case RWalk: Crawl(world, false); break;
        case RRun: Crawl(world, true); break;
        case RTurn90: Turn90(world); break;
        case RJumpAttack: JumpAttack(world); break;
        case RBite: Bite(world); break;
        case RAppear: Appear(world); break;
        case RAttachedWait: AttachedWait(world); break;
        case RAttachedAttack: AttachedAttack(world); break;
        case RAttachedPoison: AttachedPoison(world); break;
        default: Set(RHide); break;
        }
        break;
    case 2:
        m_flags |= 8;
        switch (routine)
        {
        case DAttached: DamageAttached(world); break;
        case DGoOut: DropOut(world); break;
        case DSmall: DamageSmall(world); break;
        case DBig: DamageBig(world); break;
        default: Set(RWait); break;    // Dm_Frame (not yet: no fire volumes)
        }
        break;
    case 3:
        switch (routine)
        {
        case XAttached: DieAttached(world); break;
        case XNormal: DieOnFloor(world, false); break;
        default: DieOnFloor(world, true); break;
        }
        break;
    }
    if (hp > 0 || m_host != nullptr)
    {
        // its breath every 30 frames (on its host 8/0x1A at the host, on the floor 8/8), and on its host its effect 0xB every 2
        if (m_breathWait)
            m_breathWait--;
        else
        {
            m_breathWait = 30;
            world.Sound(8, m_host ? 0x1A : 8, m_host ? &m_host->place : &place);
        }
        if (m_host)
        {
            if (m_effectWait)
                m_effectWait--;
            else
                m_effectWait = 2;     // (its set 0xB on its parts every 2 frames: not yet, RE4 plays it on the Plaga's own parts)
        }
    }
    travel = mode == 1 ? Vec3{} : m_travel;
}

void Plaga::Hit(World& world, const re4::Hit& hit)
{
    // em25DmCk, the hit points taken by the game: the hit's sound; dead on the floor, burst (Die_Big); on its host left 1 for the
    // host to decide; else on the floor half the time flinching (one in four knocked over), on its host recoiling
    (void)hit;
    world.Sound(8, 0xB, &place);
    if (hp <= 0)
    {
        if (mode == 1)
        {
            SetIn(2, DAttached);
            hp = 1;
            m_dead = true;
        }
        else
            SetIn(3, XBig);
        return;
    }
    if (m_flags & 8)
        return;
    if (mode == 1)
        SetIn(2, DAttached);
    else if (!(Rnd(world.Random()) & 1))
        SetIn(2, (Rnd(world.Random()) & 3) ? DSmall : DBig);
}

void Plaga::OnParent(World& world)
{
    // em25OnParent: on its host's part, its head turned toward the player (within a quarter turn of the host's facing, 0.098 a
    // frame), or back straight when the part is tilted
    if (m_host == nullptr)
        return;
    if (m_flags & 0x20)
        m_localTurn *= 0.9f;
    else
    {
        float ang = Clamp(Limit(std::atan2(world.PlayerPlace()[0] - m_host->place[0], world.PlayerPlace()[2] - m_host->place[2]) -
                                m_host->facing),
                          HalfPi);
        m_localTurn += Muku2(m_localTurn, ang, 0.09817477f);
    }
}

bool Plaga::CatchCheck(World& world)
{
    // em25CatchCk on the leap's hit key: the player not reeling, alive, not held, it alive with a way to him, him in the box ahead
    // (300 mm to either side, 250 up or down, 1000 ahead) and nothing between
    if (world.PlayerHurtNow() || world.PlayerLife() <= 0 || hp <= 0 || !(m_flags & 1) || world.PlayerHeld())
        return false;
    Vec3 v = Turned(Minus(world.PlayerPlace(), place), -facing);
    if (v[0] < -300.0f || v[0] > 300.0f || v[1] < -250.0f || v[1] > 250.0f || v[2] < 0.0f || v[2] > 1000.0f)
        return false;
    Vec3 player = world.PlayerPlace();
    return world.LineClear({place[0], place[1] + 500.0f, place[2]}, {player[0], player[1] + 500.0f, player[2]});
}

bool Plaga::AttackCheck(World& world, int attack, int part)
{
    // em25AtkCk: once an attack, its part `part` swept from where it was to where it is against the player (em25_atk_tbl); the bite
    // from the host bloodies him (EmPlBloodSet2 0x1D/0x10), takes his head when it kills him, and its sound 8/0x21
    Vec3 now = PartWorld(part), was = m_partOld;
    m_partOld = now;
    if (m_attackHit)
        return false;
    const Attack& a = Attacks[attack];
    Vec3 player = world.PlayerPlace();
    if (world.PlayerLife() <= 0 || world.PlayerHurtNow() || !PlayerInSweep(was, now, a.radius, player) ||
        !world.LineClear({player[0], player[1] + 1000.0f, player[2]}, now))
        return false;
    m_attackHit = true;
    LifeDown(world, a.power, a.spare);
    if (attack == 1)
    {
        world.EffectOf(Em25Effects, 0x10, now);
        if (world.PlayerLife() <= 0)
            world.PlayerHeadLost();
        world.Sound(8, 0x21, &place);
    }
    return true;
}

void Plaga::Poison(World& world)
{
    // em25SetPoison: from its part 0, along its host's facing and its own turn: 130 mm a frame ahead and 40 up, its sound 8/0x1E
    // and the spit's set 6 there
    Vec3 from = PartWorld(0);
    float turn = m_host ? Limit(m_host->facing + m_localTurn) : facing;
    world.Sound(8, 0x1E, &from);
    world.EffectOf(Em25Effects, 6, from);
    world.Release(SpitOf(from, Turned({0.0f, 40.0f, 130.0f}, turn)));
}

void Plaga::DiesByItself()
{
    if (m_aliveTimer == 0)
    {
        hp = 0;
        SetIn(3, XBig);
    }
}

// ---- out of play, and on the floor -----------------------------------------------------------------------------------

void Plaga::Hide(World& world)
{
    // Hide: out of play (no life, unseen) until a host grows it (setParent) or the room bears it (setBirth)
    if (step == 0)
    {
        SetMotion(world, 0x008, NoSequence, 0, Looping);
        Move();
        hp = 0;
        shown = false;
        m_host = nullptr;
        m_dead = false;
        compressY = 1.0f;
        scale = 1.0f;
        step = 1;
    }
}

void Plaga::Birth(World& world)
{
    switch (step)
    {
    case 0:
        // on the floor at full life, seen, landing (0x26), 900 frames to live
        scale = 1.0f;
        fade = 1.0f;
        hp = m_hpMax;
        shown = true;
        SetMotion(world, 0x026, 0x02E, 0, Plain);
        compressY = 1.0f;
        m_aliveTimer = AliveFrames;
        step = 1;
        [[fallthrough]];
    case 1:
        if (Move())
            Set(RWait);
        break;
    }
}

void Plaga::Wait(World& world)
{
    switch (step)
    {
    case 0:
        // the idle (0x19), 30 to 59 frames before it moves; then turned toward the player when he's more than 70 degrees off, the
        // leap within 2 m and 30 degrees, the run from 5 m, else the crawl
        SetMotion(world, 0x019, NoSequence, 5, Looping);
        if (m_attackWait <= 29)
            m_attackWait = static_cast<int>(Rnd(world.Random()) % 30) + 30;
        step = 1;
        [[fallthrough]];
    case 1:
        Move();
        if (world.PlayerLife() > 0)
        {
            if (m_goAngle > 1.2217305f)
                Set(RTurn90);
            else if (m_attackWait == 0)
            {
                if (m_toPlayer2 < 4000000.0f && m_goAngle < 0.5235988f)
                    Set(RJumpAttack);
                else if (m_toPlayer2 > 25000000.0f)
                    Set(RRun);
                else
                    Set(RWalk);
            }
        }
        break;
    }
    DiesByItself();
}

void Plaga::Crawl(World& world, bool run)
{
    switch (step)
    {
    case 0:
        // the crawl (0x1A) for 5 to 9 runs of it, the run (0x1C) for 2 to 4, turning toward the player 0.098 a frame; stopping
        // within 2 m of him and 30 degrees, turning when he's more than 70 degrees off
        if (run)
            SetMotion(world, 0x01C, 0x01D, 5, Looping);
        else
            SetMotion(world, 0x01A, 0x01B, 5, Looping);
        m_timer = static_cast<int>(Rnd(world.Random()) % (run ? 3 : 5)) + (run ? 2 : 5);
        step = 1;
        [[fallthrough]];
    case 1:
        facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.09817477f));
        if (Move() || m_looped)
        {
            if (m_timer == 0)
            {
                Set(RWait);
                break;
            }
            m_timer--;
        }
        if (m_toPlayer2 < 4000000.0f && m_goAngle < 0.5235988f)
            Set(RWait);
        else if (m_goAngle > 1.2217305f)
            Set(RTurn90);
        break;
    }
    DiesByItself();
}

void Plaga::Turn90(World& world)
{
    switch (step)
    {
    case 0:
        // a quarter turn toward the player (0x1E, mirrored to his other side)
        SetMotion(world, 0x01E, 0x01F, 5, Muku(world.PlayerPlace(), facing, Pi) < 0.0f ? Plain : MirroredPlain);
        step = 1;
        [[fallthrough]];
    case 1:
        if (Move())
        {
            if (std::fabs(Muku(world.PlayerPlace(), facing, Pi)) > 1.2217305f)
                step = 0;
            else if (m_toPlayer2 > 9000000.0f)
                Set(m_toPlayer2 > 25000000.0f ? RRun : RWalk);
            else
                Set(RWait);
        }
        break;
    }
    DiesByItself();
}

void Plaga::JumpAttack(World& world)
{
    switch (step)
    {
    case 0:
        // the leap (0x26), turned toward him for 10 frames; missed, back to waiting
        SetMotion(world, 0x026, 0x02E, 5, Plain);
        m_timer = 10;
        m_attackHit = false;
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.09817477f));
        }
        if (Move())
            Set(RWait);
        break;
    }
}

void Plaga::Bite(World& world)
{
    switch (step)
    {
    case 0:
        // on his face (0x27, its sound 8/0x12): 5 of his life a frame for 50 frames as he mashes (left 1), then 500
        // more when he pressed fewer than 15 times, and when that leaves him 1 or less it kills him; else thrown off (its sound
        // 8/0x14), 60 frames before it attacks again. (He plays the Ganado's strangle: em25's own motion for him isn't in his banks)
        SetMotion(world, 0x027, NoSequence, 0, Plain);
        HoldPlayer(world, 0.0f, -150.0f, 628.0f, World::HeldMotion::Strangled);
        world.Sound(8, 0x12, &place);
        m_timer = 50;
        m_timer2 = 10;
        sub = static_cast<int>(Rnd(world.Random()) & 3);
        m_biteSound = 0;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        bool ended;
        if (m_timer2)
        {
            m_timer2--;
            ended = CatchMove(world) != 0;
        }
        else
            ended = Move() != 0;
        if (ended)
        {
            world.ReleasePlayer();
            m_attackWait = 60;
            Set(RWait);
            break;
        }
        float frame = motion.shownFrame;
        if (frame > 19.7f && frame < 20.3f)
            m_biteSound = world.Sound(8, 0x13, &place);
        if (m_timer)
        {
            m_timer--;
            LifeDown(world, 5, true);
            if (m_timer == 0)
            {
                if (world.MashCount() < 15)
                    LifeDown(world, 500, true);
                if (world.PlayerLife() <= 1)
                {
                    world.SetPlayerLife(0);
                    step = 2;
                }
                else
                {
                    world.StopSound(m_biteSound);
                    world.Sound(8, 0x14, &place);
                }
            }
        }
        break;
    }
    case 2:
        // the kill (0x2B)
        SetMotion(world, 0x02B, NoSequence, 0, Plain);
        world.StopSound(m_biteSound);
        step = 3;
        [[fallthrough]];
    case 3:
        if (Move())
        {
            world.ReleasePlayer();
            m_attackWait = 60;
            Set(RWait);
        }
        break;
    }
}

// ---- on its host -------------------------------------------------------------------------------------------------------

void Plaga::Appear(World& world)
{
    switch (step)
    {
    case 0:
        // out of the neck (0x0C, its sequence 0x0D): grown and faded in a tenth a frame; then on its host with no life
        // of its own (the host takes the hits), able to attack
        scale = 0.0f;
        SetMotion(world, 0x00C, 0x00D, 0, OnHost);
        m_breathWait = 0;
        m_attackEnable = false;
        compressY = 1.0f;
        fade = 0.0f;
        shown = true;
        step = 1;
        [[fallthrough]];
    case 1:
        scale = scale * 0.9f + 0.1f;
        fade = std::min(1.0f, fade + 0.1f);
        OnParent(world);
        if (Move())
        {
            scale = 1.0f;
            fade = 1.0f;
            hp = 0;
            m_attackEnable = true;
            Set(RAttachedWait);
        }
        break;
    }
}

void Plaga::AttachedWait(World& world)
{
    // P_Wait: on its host between attacks: the idle (8), reared up (9) with the player within 5 m or its host's part tilted up over
    // 60 degrees, ducked (0xA) tilted down over 60
    m_attackEnable = true;
    float ang = 0.0f;
    if (m_host)
    {
        fx::Mtx p = HostPart();
        Vec3 v = fx::ApplySR(p, {0.0f, 0.0f, 1.0f});
        float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        ang = length > 0.0f ? std::asin(std::clamp(v[1] / length, -1.0f, 1.0f)) : 0.0f;
    }
    if (ang > 0.5235988f || ang < -0.5235988f)
        m_flags |= 0x20;
    auto playerNear2 = [&]() {
        Vec3 p = PartWorld(0), player = world.PlayerPlace();
        float dx = player[0] - p[0], dy = player[1] - p[1], dz = player[2] - p[2];
        return dx * dx + dy * dy + dz * dz;
    };
    switch (step)
    {
    case 0:
        SetMotion(world, 0x008, NoSequence, 30, OnHostLooping);
        m_timer = 10;
        step = 1;
        [[fallthrough]];
    case 1:
        OnParent(world);
        Move();
        if (m_timer)
        {
            m_timer--;
            break;
        }
        if (ang > 1.0471976f)
            step = 2;
        else if (ang < -1.0471976f)
            step = 4;
        else if (playerNear2() < 25000000.0f)
            step = 2;
        break;
    case 2:
        SetMotion(world, 0x009, NoSequence, 30, OnHostLooping);
        step = 3;
        [[fallthrough]];
    case 3:
        OnParent(world);
        Move();
        if ((playerNear2() > 64000000.0f && ang < 0.7853982f) || ang < -0.5235988f)
            step = 0;
        break;
    case 4:
        SetMotion(world, 0x00A, NoSequence, 30, OnHostLooping);
        step = 5;
        [[fallthrough]];
    case 5:
        OnParent(world);
        Move();
        if (ang > -0.7853982f)
            step = 0;
        break;
    }
}

void Plaga::AttachedAttack(World& world)
{
    switch (step)
    {
    case 0:
        // the bite from the shoulders (0x13, its sequence 0x14): its part 2 swept at the player on the hit keys
        SetMotion(world, 0x013, 0x014, 5, OnHost);
        m_attackHit = false;
        m_partOld = PartWorld(2);
        step = 1;
        [[fallthrough]];
    case 1:
        OnParent(world);
        if (Move())
            Set(RAttachedWait);
        else if (motion.keyOld.free & 1)
            AttackCheck(world, 1, 2);
        else
            m_partOld = PartWorld(2);
        break;
    }
}

void Plaga::AttachedPoison(World& world)
{
    switch (step)
    {
    case 0:
        // the spit (0x15, its sequence 0x16) at its frame 18
        SetMotion(world, 0x015, 0x016, 5, OnHost);
        m_attackHit = false;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        OnParent(world);
        float frame = motion.shownFrame;
        if (Move())
            Set(RAttachedWait);
        else if (frame > 17.7f && frame < 18.3f)
            Poison(world);
        break;
    }
    }
}

void Plaga::DamageAttached(World& world)
{
    switch (step)
    {
    case 0:
        // recoiling with its host (0x0E or 0x0F, its sound 8/5), not attacking for 30 frames
        SetMotion(world, (Rnd(world.Random()) & 1) ? 0x00E : 0x00F, NoSequence, 5, OnHostLooping);
        world.Sound(8, 5, &place);
        m_timer = 30;
        step = 1;
        [[fallthrough]];
    case 1:
        OnParent(world);
        if (m_timer)
        {
            m_timer--;
            m_attackEnable = false;
        }
        else
            m_attackEnable = true;
        if (Move() || m_looped)
            Set(RAttachedWait);
        break;
    }
}

void Plaga::DropOut(World& world)
{
    switch (step)
    {
    case 0:
    {
        // off its dying host: where it was over the host's floor (the host's own place when something stands between), the
        // floor's Plaga now (900 frames to live, full life), landing (0x24 knocked down with it, else 0x26), its sound 8/5
        fx::Mtx m = Frame();
        if (m_host)
        {
            facing = m_host->facing;
            place = {m[0][3], m_host->place[1], m[2][3]};
            Vec3 a = m_host->place, b = place;
            a[1] += 100.0f;
            b[1] += 100.0f;
            if (!world.LineClear(a, b))
                place = m_host->place;
        }
        mode = 0;
        m_host = nullptr;
        scale = 1.0f;
        if (sub)
            SetMotion(world, 0x024, 0x025, 5, Plain);
        else
            SetMotion(world, 0x026, 0x02E, 5, Plain);
        m_aliveTimer = AliveFrames;
        hp = m_hpMax;
        world.Sound(8, 5, &place);
        compressY = 1.0f;
        Move();
        step = 1;
        break;
    }
    case 1:
        if (Move())
            Set(RWait);
        break;
    }
}

void Plaga::DamageSmall(World& world)
{
    switch (step)
    {
    case 0:
        SetMotion(world, 0x021, NoSequence, 5, Plain);
        world.Sound(8, 5, &place);
        world.Sound(8, 0, &place);
        step = 1;
        [[fallthrough]];
    case 1:
        if (Move())
            Set(RWait);
        break;
    }
}

void Plaga::DamageBig(World& world)
{
    switch (step)
    {
    case 0:
        // knocked over (0x29, its sequence 0x2A): dying, or up again (0x24) and waiting
        SetMotion(world, 0x029, 0x02A, 5, Plain);
        world.Sound(8, 5, &place);
        step = 1;
        [[fallthrough]];
    case 1:
        if (Move())
        {
            if (hp <= 0)
                SetIn(3, XNormal);
            else
                step = 2;
        }
        break;
    case 2:
        SetMotion(world, 0x024, 0x025, 5, Plain);
        step = 3;
        [[fallthrough]];
    case 3:
        if (Move())
            Set(RWait);
        break;
    }
}

void Plaga::DieAttached(World& world)
{
    switch (step)
    {
    case 0:
        // dying with its host (0x10): 15 frames, then shrunk a tenth a frame until gone, back to waiting unseen
        SetMotion(world, 0x010, NoSequence, 5, OnHost);
        m_dead = true;
        m_timer = 15;
        hp = 0;
        step = 1;
        [[fallthrough]];
    case 1:
        OnParent(world);
        Move();
        if (m_timer)
            m_timer--;
        else
            scale *= 0.9f;
        if (scale < 0.01f)
        {
            scale = 0.0f;
            shown = false;
            Set(RHide);
        }
        break;
    }
}

void Plaga::DieOnFloor(World& world, bool burst)
{
    switch (step)
    {
    case 0:
        // its death (0x20; bursting 0x22 with its sequence 0x23), its sound 8/0xE (bursting 8/0xD); then sinking 3 mm a
        // frame, squashed a hundredth a frame to a tenth, and gone
        if (burst)
            SetMotion(world, 0x022, 0x023, 5, Plain);
        else
            SetMotion(world, 0x020, NoSequence, 5, Plain);
        world.Sound(8, burst ? 0xD : 0xE, &place);
        hp = 0;
        step = 1;
        [[fallthrough]];
    case 1:
        if (Move())
        {
            if (!burst)
                world.Sound(8, 0xD, &place);
            step = 2;
        }
        break;
    case 2:
        m_travel[1] -= 3.0f;
        Move();
        compressY -= 0.01f;
        if (compressY < 0.1f)
        {
            compressY = 0.1f;
            shown = false;
            Set(RHide);
        }
        break;
    }
}
}  // namespace re4
