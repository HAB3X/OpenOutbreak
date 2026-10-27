// Resident Evil 4's Ganado (re4_ganado.h). The routine numbers (r_no_1), motion numbers (the decomp's, in em10's archive) and
// constants are em10.cpp's; distances there are squared millimetres
#include "re4_ganado.h"

#include <cmath>

namespace re4
{
namespace
{
constexpr float Pi = 3.14159265f, HalfPi = 1.5707964f;

// em10's routines (r_no_1)
enum Routine
{
    RWait = 0x00,
    RFind = 0x0D,
    RWalk = 0x10,
    RTurn180 = 0x15,
    RDownWakeWait = 0x1E,
    RDownWake = 0x1F,
    RCatch = 0x33,
    RNeckHang = 0x34,
    RBackhold = 0x37,
};

// MotionSetCore's flags as em10 passes them (5 a looping move, 1 a move, 0x41 a mirrored one)
constexpr std::uint32_t Plain = MoveByRoot, Looping = MoveByRoot | Loop, MirroredPlain = MoveByRoot | Mirrored;
constexpr int NoSequence = -1;

float Limit(float a) { return std::remainder(a, 2.0f * Pi); }   // LIMIT_ANGLE
float Clamp(float a, float limit) { return a > limit ? limit : a < -limit ? -limit : a; }
float Muku2(float from, float to, float limit) { return Clamp(Limit(to - from), limit); }

// A vector in a model's frame turned by its facing into the room's (RotMatrix of ang.y)
Vec3 Turned(const Vec3& v, float facing)
{
    float c = std::cos(facing), s = std::sin(facing);
    return {c * v[0] + s * v[2], v[1], -s * v[0] + c * v[2]};
}
}  // namespace

float Ganado::Muku(const Vec3& to, float from, float limit) const
{
    return Clamp(Limit(std::atan2(to[0] - place[0], to[2] - place[2]) - from), limit);
}

void Ganado::SetMotion(World& world, int number, int sequence, int blend, std::uint32_t flags, int frame)
{
    const Motion* m = world.MotionOf(number);
    const Sequence* s = sequence == NoSequence ? nullptr : world.SequenceOf(sequence);
    motion.Set(m, s, blend, flags, frame);
}

std::uint16_t Ganado::Move()
{
    // MotionMove: the motion's root travel, turned by the facing, moves it (MotionAddSpeed); its root turn turns it
    Vec3 travel;
    float turn;
    std::uint16_t state = motion.Move(travel, turn);
    Vec3 t = Turned(travel, facing);
    for (int i = 0; i < 3; i++)
        m_travel[i] += t[i];
    facing = Limit(facing + turn);
    return state & (Ended | EndedBack);
}

std::uint16_t Ganado::CatchMove(World& world)
{
    // EmCatchMotionMove (0.3 of the turn, 0.2 of the place a frame): it follows the player as he was moved, closes the rest of
    // the way to where the hold puts it, moves by its motion facing the player, and turns 0.3 of what is left toward him
    Vec3 player = world.PlayerPlace();
    for (int i : {0, 2})
    {
        m_travel[i] += player[i] - m_targetLast[i];
        float step = m_catchAdjust[i] * 0.2f;
        m_travel[i] += step;
        m_catchAdjust[i] -= step;
    }
    m_targetLast = player;
    float ry = facing;
    facing = Limit(ry + m_catchTurn);
    std::uint16_t ended = Move();
    float turn = m_catchTurn * 0.3f;
    m_catchTurn -= turn;
    facing = Limit(ry + turn);
    // and the player the same toward it: the Ganado's move this frame, his share of the closing, his turn
    Vec3 by{m_travel[0], 0.0f, m_travel[2]};
    for (int i : {0, 2})
    {
        float step = m_playerAdjust[i] * 0.2f;
        by[i] += step;
        m_playerAdjust[i] -= step;
    }
    float playerTurn = m_playerTurn * 0.3f;
    m_playerTurn -= playerTurn;
    world.MovePlayer(by, Limit(world.PlayerFacing() + playerTurn));
    m_targetLast = {player[0] + by[0], player[1], player[2] + by[2]};
    return ended;
}

void Ganado::Look(World& world)
{
    Vec3 player = world.PlayerPlace();
    float dx = player[0] - place[0], dz = player[2] - place[2];
    m_toPlayer2 = dx * dx + dz * dz;
    m_goDir = Muku(player, facing, Pi);
    m_goAngle = m_playerAngle = std::fabs(m_goDir);
    if (m_attackWait > 0)
        m_attackWait--;
}

void Ganado::SetAttackWait(World& world)
{
    // em10SetAtkWait: 30 frames before it attacks again (45 at rank 3 and under, 75 at 1)
    int level = world.GameLevel();
    m_attackWait = level <= 1 ? 75 : level <= 3 ? 45 : 30;
}

void Ganado::Step(World& world, Vec3& travel)
{
    m_travel = {};
    Look(world);
    // em10_R0_Move: the routine's branch check, then its move (a check that changes the routine runs the new one's move)
    if (routine == RCatch && hp > 0 && (motion.keyOld.free & 2))
    {
        // br_Catch: on the catch frame, a hold if the player is caught: from behind when he faces away with others near,
        // else the strangle
        if (CatchCheck(world))
        {
            if (std::fabs(Muku2(facing, world.PlayerFacing(), Pi)) < HalfPi && world.OtherGanadoNear(*this, 3000.0f))
                Set(RBackhold);
            else
                Set(RNeckHang);
        }
    }
    switch (routine)
    {
    case RWait:
        Wait(world);
        break;
    case RFind:
        Find(world);
        break;
    case RWalk:
        Walk(world);
        break;
    case RTurn180:
        Turn180(world);
        break;
    case RCatch:
        Catch(world);
        break;
    case RNeckHang:
        NeckHang(world);
        break;
    case RBackhold:
        Backhold(world);
        break;
    case RDownWakeWait:
        DownWakeWait(world);
        break;
    case RDownWake:
        DownWake(world);
        break;
    default:
        Set(RWait);
        break;
    }
    travel = m_travel;
}

bool Ganado::FindCheck(World& world, int a)
{
    // em10FindCk: 15 m within 60 degrees of its facing, or 3.5 m anywhere; not 2 m above or below when walking (a != 0).
    // Not yet: the player's gunfire and footsteps heard, the alarm bell
    if (m_flags & 0x100)
        return false;
    bool find = false;
    if (m_flags & 1)
    {
        if (m_toPlayer2 < 225000000.0f && m_playerAngle < 1.0471976f)
            find = true;
        if (m_toPlayer2 < 12250000.0f)
            find = true;
        if (a != 0 && std::fabs(place[1] - world.PlayerPlace()[1]) > 2000.0f)
            find = false;
    }
    if (find)
        SetFind(world);
    return find;
}

void Ganado::SetFind(World& world)
{
    // em10SetRtnFind: the first to find him looks (Find), or walks straight at him when near or in his sight; one behind him
    // turns round first
    m_flags |= 0x100;
    if (world.OtherGanadoFinding(*this))
    {
        WalkSet(world);
        return;
    }
    if (m_playerAngle < HalfPi)
    {
        Vec3 player = world.PlayerPlace();
        float seen = std::fabs(Limit(std::atan2(place[0] - player[0], place[2] - player[2]) - world.PlayerFacing()));
        if (m_toPlayer2 < 9000000.0f || (m_toPlayer2 < 49000000.0f && seen < 0.7853982f))
            WalkSet(world);
        else
            Set(RFind);
    }
    else
        Set(RTurn180, 0, 1);
}

void Ganado::WalkSet(World& world)
{
    // em10WalkRtnSet, for the plain village Ganado: turn round when the player is behind, else walk. Not yet: back off, stay,
    // the dash
    if (world.PlayerLife() <= 0)
    {
        Set(RWait);
        return;
    }
    if (m_goAngle > 2.7488937f)
    {
        Set(RTurn180);
        return;
    }
    Set(RWalk);
}

bool Ganado::CatchStartCheck(World& world)
{
    // em10CatchPLRtnCk: bare-handed, the player alive and not held, within 1.1 m (2 m when he runs at it), level with it and
    // nothing between. Not yet: the dash grab (DashCatch), the low ranks' staying instead
    if (m_attackWait != 0 || world.PlayerHeld() || world.PlayerLife() <= 0 || !(m_flags & 1))
        return false;
    Vec3 player = world.PlayerPlace();
    if (std::fabs(place[1] - player[1]) > 300.0f)
        return false;
    if (m_toPlayer2 > 1210000.0f && (!world.PlayerRunning() || m_toPlayer2 > 4000000.0f))
        return false;
    Vec3 a = place, b = player;
    a[1] += 1500.0f;
    b[1] += 1500.0f;
    if (!world.LineClear(a, b))
        return false;
    Set(RCatch);
    return true;
}

bool Ganado::CatchCheck(World& world)
{
    // em10CatchCk on the catch frame: the player not hurt, alive, not held, in the box in front of it (900 mm ahead, 400 mm
    // to each side, 500 mm up or down) and nothing between
    if (world.PlayerHurtNow() || world.PlayerLife() <= 0 || hp <= 0 || !(m_flags & 1) || world.PlayerHeld())
        return false;
    Vec3 player = world.PlayerPlace();
    Vec3 d{player[0] - place[0], player[1] - place[1], player[2] - place[2]};
    Vec3 v = Turned(d, -facing);
    if (v[1] < -500.0f || v[1] > 500.0f || v[2] < 0.0f || v[2] > 900.0f || v[0] <= -400.0f || v[0] >= 400.0f)
        return false;
    Vec3 a = place, b = player;
    a[1] += 500.0f;
    b[1] += 500.0f;
    return world.LineClear(a, b);
}

void Ganado::HoldPlayer(World& world, float ang, float x, float z, World::HeldMotion held)
{
    // EmCatchPLSet (mode 2): each turns to face the other (the player then by `ang` more), the Ganado to stand at (x, z) in the
    // player's frame, each closing half of the way
    Vec3 player = world.PlayerPlace();
    float playerFacing = world.PlayerFacing();
    m_catchTurn = Muku(player, facing, Pi);
    float toGanado = Limit(std::atan2(place[0] - player[0], place[2] - player[2]) - playerFacing);
    m_playerTurn = Limit(toGanado + ang);
    Vec3 p = Turned({x, 0.0f, z}, playerFacing + m_playerTurn);
    for (int i : {0, 2})
    {
        float d = (player[i] + p[i] - place[i]) * 0.5f;
        m_catchAdjust[i] = d;
        m_playerAdjust[i] = -d;
    }
    m_targetLast = player;
    world.HoldPlayer(held);
}

void Ganado::Wait(World& world)
{
    switch (step)
    {
    case 0:
    {
        // em10SetWaitMotion: the idle (5), started at a random frame
        const Motion* idle = world.MotionOf(5);
        int frames = idle ? std::max<int>(1, idle->last) : 1;
        SetMotion(world, 5, NoSequence, 10, Looping, static_cast<int>(world.Random() % static_cast<std::uint32_t>(frames)));
        step = 1;
        [[fallthrough]];
    }
    case 1:
        Move();
        if (world.PlayerLife() <= 0)
            break;
        if (FindCheck(world, 0))
            break;
        if (m_flags & 0x100)
            WalkSet(world);
        break;
    }
}

void Ganado::Find(World& world)
{
    switch (step)
    {
    case 0:
        SetMotion(world, 0x73, 0x74, 10, Plain);
        m_timer = 30;
        step = 1;
        [[fallthrough]];
    case 1:
        facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.19634955f));
        if (m_timer && --m_timer == 0)
        {
            // em10FindNotify: the others near are told (not yet)
        }
        if (Move())
            WalkSet(world);
        break;
    }
}

void Ganado::Walk(World& world)
{
    switch (step)
    {
    case 0:
        // em10SetWalkMotion for the bare-handed: the walk (8) with one of its five sequences (9..13) by the Ganado's set number
        SetMotion(world, 8, 9 + static_cast<int>(m_walkStyle), 7, Looping);
        m_timer = static_cast<int>(world.Random() % 2);
        m_timer2 = 0;
        m_timer3 = 15;
        m_tmpF2 = 0.0f;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        float a = Muku(world.PlayerPlace(), facing, Pi);
        m_tmpF2 = Clamp(a * 0.3f, 0.15707964f);
        facing = Limit(facing + m_tmpF2);
        Move();
        if (world.PlayerLife() <= 0)
        {
            Set(RWait);
            break;
        }
        if (CatchStartCheck(world))
            break;
        if (m_goAngle > 2.7488937f && m_toPlayer2 > 36000000.0f)
            Set(RTurn180);
        break;
    }
    }
}

void Ganado::Turn180(World& world)
{
    switch (step)
    {
    case 0:
        if (sub != 1)
            SetMotion(world, 0x18, 0x19, 10, m_goDir < 0.0f ? MirroredPlain : Plain);
        else
            SetMotion(world, 0x16, 0x17, 10, m_goDir < 0.0f ? MirroredPlain : Plain);
        m_tmpF = Limit(facing + Pi);
        m_timer = 60;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        Vec3 player = world.PlayerPlace();
        if (motion.keyOld.free & 8)
        {
            float a = Muku(player, m_tmpF, 0.09817477f);
            m_tmpF = Limit(m_tmpF + a);
            facing = Limit(facing + a);
        }
        if (motion.keyOld.free & 4)
            facing = Limit(facing + Muku(player, facing, 0.09817477f));
        if (m_timer)
            m_timer--;
        if (Move())
        {
            if (sub == 1)
            {
                Set(RWait);
                break;
            }
            if (CatchStartCheck(world))
                break;
            Set(RWalk);
        }
        else
        {
            if (world.PlayerLife() <= 0)
            {
                Set(RWait);
                break;
            }
            CatchStartCheck(world);
        }
        break;
    }
    }
}

void Ganado::Catch(World& world)
{
    switch (step)
    {
    case 0:
    {
        // the lunge by where the player is: ahead (0x86), to a side (0x88, mirrored to the left), behind (0x8A)
        float ang = Muku(world.PlayerPlace(), facing, Pi), a = std::fabs(ang);
        if (a < 1.3089969f)
        {
            SetMotion(world, 0x86, 0x87, 10, Plain);
            m_lunge = 0;
        }
        else if (a < 1.9634955f)
        {
            m_lunge = ang < 0.0f ? 1 : 2;
            SetMotion(world, 0x88, 0x89, 10, ang < 0.0f ? MirroredPlain : Plain);
        }
        else
        {
            m_lunge = 3;
            SetMotion(world, 0x8A, 0x8B, 10, ang < 0.0f ? MirroredPlain : Plain);
        }
        static const float Offsets[4] = {0.0f, -HalfPi, HalfPi, Pi};
        m_tmpF = Limit(facing + Offsets[m_lunge]);
        m_tmpF2 = world.GameLevel() <= 3 ? 0.10471976f : 0.31415927f;
        step = 1;
        [[fallthrough]];
    }
    case 1:
        if (motion.keyOld.free & 8)
        {
            float a = Muku(world.PlayerPlace(), m_tmpF, m_tmpF2);
            m_tmpF = Limit(m_tmpF + a);
            facing = Limit(facing + a);
        }
        if (Move())
            WalkSet(world);
        break;
    }
}

void Ganado::NeckHang(World& world)
{
    m_flags |= 0x800;
    switch (step)
    {
    case 0:
        SetMotion(world, 0x28F, NoSequence, 5, Plain);
        HoldPlayer(world, 0.0f, -180.0f, 470.18f, World::HeldMotion::Strangled);
        m_timer = 0xF;
        m_timer2 = 0x28;
        m_lifeAtHold = world.PlayerLife();
        SetAttackWait(world);
        step = 1;
        [[fallthrough]];
    case 1:
    {
        // the player's life drained 10 a frame while he mashes; at the motion's end (or its frame 35) a mash of 10 or more
        // kicks it off, else it throws him down
        world.HurtPlayer(10);
        bool ended = CatchMove(world);
        float frame = motion.shownFrame;
        if (ended || (frame > 34.7f && frame < 35.3f))
        {
            if (world.MashCount() <= 9 || (world.PlayerLife() <= 1 && m_lifeAtHold <= 0xC7))
                step = 2;
            else
                step = 4;
        }
        break;
    }
    case 2:
        SetMotion(world, 0x290, 0x291, 5, Plain);
        world.HoldPlayer(World::HeldMotion::Thrown);
        m_timer = 0x30;
        m_throwHurt = false;
        step = 3;
        [[fallthrough]];
    case 3:
    {
        bool ended;
        if (m_timer)
        {
            m_timer--;
            ended = CatchMove(world);
        }
        else
            ended = Move();
        // plem10_NeckHang's throw: hurt 180 at his motion's frame 37
        if (!m_throwHurt && motion.shownFrame > 36.7f)
        {
            world.HurtPlayer(180);
            m_throwHurt = true;
        }
        if (ended)
        {
            m_flags &= ~0x800u;
            world.ReleasePlayer();
            WalkSet(world);
        }
        break;
    }
    case 4:
    {
        // kicked in the head: 100 damage, 9999 (a critical) on a mash over 30, or over 20 half the time
        SetMotion(world, 0x292, 0x293, 5, Plain);
        world.HoldPlayer(World::HeldMotion::KickOff);
        int damage = 100;
        int mash = world.MashCount();
        if (mash > 0x1E || (mash > 0x14 && (world.Random() & 1)))
            damage = 9999;
        hp -= damage;
        m_flags |= 0x20;
        m_timer = 0x37;
        step = 5;
        [[fallthrough]];
    }
    case 5:
        if (m_timer)
            m_timer--;
        else
            m_flags &= ~0x800u;
        if (Move())
        {
            m_flags &= ~0x800u;
            world.ReleasePlayer();
            SetAttackWait(world);
            // RE4 sends a Ganado killed by the kick to its death routine (setRno(3, ...)); until that is ported it lies down
            Set(RDownWakeWait);
        }
        break;
    }
}

void Ganado::Backhold(World& world)
{
    m_flags |= 0x800;
    switch (step)
    {
    case 0:
        // from behind (the player turned away from it): held for the others, 45 frames
        SetMotion(world, 0x294, NoSequence, 5, Plain);
        HoldPlayer(world, Pi, 178.63f, -190.03f, World::HeldMotion::HeldBehind);
        m_timer2 = 0x2D;
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer2)
            m_timer2--;
        // at 45 frames (or the motion's end) he throws it off; let go sooner when the hold is broken (STA_PL_CATCHHOLD
        // cleared: not yet, nothing here clears it)
        if (CatchMove(world) || m_timer2 == 0)
            step = 2;
        break;
    case 2:
    {
        // he throws it off: an elbow, 100 damage, 9999 on a mash over 40, or over 30 half the time
        SetMotion(world, 0x295, 0x296, 5, Plain);
        world.HoldPlayer(World::HeldMotion::BreakFree);
        int damage = 100;
        int mash = world.MashCount();
        if (mash > 0x28 || (mash > 0x1E && (world.Random() & 1)))
            damage = 9999;
        hp -= damage;
        step = 3;
        [[fallthrough]];
    }
    case 3:
        if (Move())
        {
            m_flags &= ~0x800u;
            world.ReleasePlayer();
            SetAttackWait(world);
            Set(RDownWakeWait);
        }
        break;
    case 4:
        // let go (0x57)
        SetMotion(world, 0x57, 0x58, 5, Plain);
        m_flags &= ~0x800u;
        world.ReleasePlayer();
        step = 5;
        [[fallthrough]];
    case 5:
        if (Move())
        {
            SetAttackWait(world);
            WalkSet(world);
        }
        break;
    }
}

void Ganado::DownWakeWait(World& world)
{
    switch (step)
    {
    case 0:
        m_wakeTimer = static_cast<int>(world.Random() % 60) + 60;
        step = 1;
        [[fallthrough]];
    case 1:
        m_flags |= 0x10 | 0x1000000;
        Move();
        if (m_wakeTimer)
            m_wakeTimer--;
        else
            Set(RDownWake);
        break;
    }
}

void Ganado::DownWake(World& world)
{
    switch (step)
    {
    case 0:
        if (m_flags & 0x20)
            SetMotion(world, 0x6D, 0x6E, 15, Plain);
        else
            SetMotion(world, 0x6F, 0x70, 15, Plain);
        step = 1;
        [[fallthrough]];
    case 1:
        if (motion.keyOld.free & 0x80)
            m_flags |= 0x18 | 0x1000000;
        else
            m_flags &= ~(0x10u | 0x1000000u);
        if (Move())
        {
            m_flags &= ~0x20u;
            WalkSet(world);
        }
        break;
    }
}
}  // namespace re4
