// Resident Evil 4's Ganado (re4_ganado.h). The routine numbers (r_no_1), motion numbers (the decomp's, in em10's archive) and
// constants are em10.cpp's; distances there are squared millimetres
#include "re4_ganado.h"

#include <cmath>

namespace re4
{
namespace
{
constexpr float Pi = 3.14159265f, HalfPi = 1.5707964f;

// em10's damage routines (r_no_1 with r_no_0 2: Em10_R1_dmg_tbl) and death routines (r_no_0 3: Em10_R1_die_tbl)
enum DamageRoutine
{
    DSmall = 0,
    DHead = 1,
    DBlow = 4,
    DKneeDown = 8,
    DDown = 0xA,
};
enum DieRoutine
{
    XCramp = 0,
    XDown = 1,
    XNormal = 2,
};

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
    RStay = 0x1B,
    RSawStart = 0x0E,
    RSawAttack = 0x2F,
    RSawHit = 0x30,
    RSawCriticalAttack = 0x31,
    RSawCriticalHit = 0x32,
};
constexpr int Chainsaw = 4;        // em10's Wep_type of the chainsaw
constexpr std::uint32_t SawRunning = 0x80000000u;   // Be_flg: the chainsaw started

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
    for (float& v : travel)
        v *= m_travelScale;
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
    if (group == 2)
    {
        Damage(world);
        travel = m_travel;
        return;
    }
    if (group == 3)
    {
        Die(world);
        travel = m_travel;
        return;
    }
    if ((routine == RSawAttack || routine == RSawCriticalAttack) && hp > 0 && (motion.keyOld.free & 1) && weapon.type &&
        SawHitCheck(world))
    {
        // br_C_SawAtk / br_C_SawCriAtk: the saw caught him; the overhead critical takes his head unless he's above or below it
        if (routine == RSawCriticalAttack && std::fabs(world.PlayerPlace()[1] - place[1]) <= 50.0f)
            Set(RSawCriticalHit);
        else
            Set(RSawHit);
    }
    switch (routine)
    {
    case RWait:
        Wait(world);
        break;
    case RStay:
        Stay(world);
        break;
    case RSawStart:
        SawStart(world);
        break;
    case RSawAttack:
        SawAttack(world, false);
        break;
    case RSawCriticalAttack:
        SawAttack(world, true);
        break;
    case RSawHit:
        SawHit(world);
        break;
    case RSawCriticalHit:
        SawCriticalHit(world);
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
    if (weapon.type == Chainsaw && !(m_flags & SawRunning))
    {
        Set(RSawStart);      // em10IgnitionCk: the saw started first
        return;
    }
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
    if (weapon.type == Chainsaw && (m_flags & 0x100) && !(m_flags & SawRunning))
    {
        Set(RSawStart);      // em10IgnitionCk
        return;
    }
    if (world.PlayerLife() <= 0)
    {
        Set(RStay);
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
    if (SawAttackCheck(world))
        return true;
    if (weapon.type != 0 || m_attackWait != 0 || world.PlayerHeld() || world.PlayerLife() <= 0 || !(m_flags & 1))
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
        // em10SetWaitMotion: the idle (5; a chainsaw's 0xE6), started at a random frame
        int number = weapon.type == Chainsaw ? 0xE6 : 5;
        const Motion* idle = world.MotionOf(number);
        int frames = idle ? std::max<int>(1, idle->last) : 1;
        SetMotion(world, number, NoSequence, 10, Looping, static_cast<int>(world.Random() % static_cast<std::uint32_t>(frames)));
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
        if (weapon.type == Chainsaw)    // kind 5: the hunt once it has found him, else the search
            SetMotion(world, (m_flags & 0x100) ? 0xEF : 0xED, (m_flags & 0x100) ? 0xF0 : 0xEE, 7, Looping);
        else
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
            Set(RStay);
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
        if (world.PlayerIsAda())     // em10.cpp's NeckHang places Ada nearer than Leon
            HoldPlayer(world, 0.0f, -172.81f, 428.66f, World::HeldMotion::Strangled);
        else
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
        if (world.PlayerIsAda())     // she is placed again for her kick off (em10.cpp: pl_type 2 only)
            HoldPlayer(world, 0.0f, -280.09f, 364.05f, World::HeldMotion::KickOff);
        else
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
        HoldPlayer(world, Pi, world.PlayerIsAda() ? 178.53f : 178.63f, -190.03f, World::HeldMotion::HeldBehind);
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

// ---- being hit and dying ------------------------------------------------------------------------------------------------

namespace
{
// Em10DmSetWep_tbl: the reaction family of each RE4 weapon id (00 a blow, 02 a bullet, 03 a shotgun, 09 a heavy weapon or
// blast, 23 the flash)
enum class Family
{
    Blow,
    Bullet,
    Shotgun,
    Heavy,
    Flash
};
Family FamilyOf(int weapon)
{
    static const char Table[46] = {0, 2, 2, 2, 2, 9, 9, 3, 3, 2, 2, 2, 2, 9, 2, 9, 2, 2, 9, 9, 0, 2, 2, 23,
                                   2, 2, 2, 2, 9, 2, 2, 2, 2, 3, 0, 0, 0, 0, 2, 2, 2, 9, 23, 2, 9, 9};
    switch (weapon >= 0 && weapon < 46 ? Table[weapon] : 2)
    {
    case 0:
        return Family::Blow;
    case 3:
        return Family::Shotgun;
    case 9:
        return Family::Heavy;
    case 23:
        return Family::Flash;
    default:
        return Family::Bullet;
    }
}
constexpr int Head = 5, Knife = 0x10;
bool Leg(int part) { return part == 0x13 || part == 0x17 || part == 0x14 || part == 0x18; }
}  // namespace

void Ganado::Hit(World& world, const re4::Hit& hit)
{
    // em10DmCk: no hit taken while dying; else the reaction by the weapon's family, and the player found
    // no hit taken while dying, nor while RE4 holds its damage off (dmg.m_Timer set each frame): the saw in the player
    // (C_SawHit, C_SawCriHit) and the ends of the holds (NeckHang's throw and kick off, Backhold's throw off)
    if (group == 3)
        return;
    if (group == 1 && (routine == RSawHit || routine == RSawCriticalHit || (routine == RNeckHang && step >= 2) ||
                       (routine == RBackhold && (step == 2 || step == 3))))
        return;
    m_hit = hit;
    world.Sound(8, 0xC, &place);         // the hit (em10DmSetWep02 and the rest: SndCall(8, 0xC))
    bool holding = (m_flags & 0x800) != 0;
    bool dead = hp <= 0;
    bool near = hit.distance2 < 36000000.0f;      // a shotgun's muzzle within 6 m (part->len)
    switch (FamilyOf(hit.weapon))
    {
    case Family::Blow:
        // em10DmSetWep00: a blow knocks it down (Dm_Blow, r_no_3 1); a killing one takes the head
        if (dead)
        {
            headLost = true;
            SetIn(2, Leg(hit.part) && (m_flags & 0x40) ? 3 : DBlow, 0, 1);
        }
        else if (m_flags & 8)
            m_wakeTimer = 0;
        else if (m_flags & 0x10)
        {
            m_wakeTimer = 0;
            SetIn(2, DDown);
        }
        else
            SetIn(2, DBlow, 0, 1);
        break;
    case Family::Shotgun:
        // em10DmSetWep03: near, blown off its feet (a near kill at the head loses it); far, as a bullet
        if (dead)
        {
            if (m_flags & 0x10)
            {
                headLost = hit.part == Head && near;
                SetIn(3, XDown);
            }
            else
            {
                headLost = hit.part == Head && near;
                SetIn(2, DBlow);
            }
        }
        else if (m_flags & 8)
            m_wakeTimer = 0;
        else if (m_flags & 0x10)
        {
            m_wakeTimer = 0;
            SetIn(2, DDown);
        }
        else if (near)
            SetIn(2, DBlow);
        else
            SetIn(2, DSmall);
        break;
    case Family::Heavy:
    {
        // em10DmSetWep09: blown away; a blast (rocket, grenades, the mine) kills outright (Die_Bomb's gibbing: not yet, it
        // is blown away dead); a killing hit at the head that isn't a blast loses it
        bool blast = hit.weapon == 0xD || hit.weapon == 0x12 || hit.weapon == 0x13 || hit.weapon == 0x29 || hit.weapon == 0x2D;
        if (hit.weapon == 0x2D)
            hp = 0, dead = true;
        if (dead)
        {
            headLost = hit.part == Head && !blast;
            SetIn(2, DBlow);
        }
        else if (m_flags & 8)
            m_wakeTimer = 0;
        else if (m_flags & 0x10)
        {
            m_wakeTimer = 0;
            SetIn(2, DDown);
        }
        else
            SetIn(2, DBlow);
        break;
    }
    case Family::Flash:
        // em10DmSetWep23: the flash stuns (Dm_Flash: not yet; a flinch)
        if (!dead && !(m_flags & 8))
            SetIn(2, DSmall);
        break;
    case Family::Bullet:
        HitByBullet(world, hit, true);
        break;
    }
    if (headLost && !m_headSound)
    {
        world.Sound(8, 7, &place);       // em10LostHead's burst
        m_headSound = true;
    }
    if (weapon.type == Chainsaw && group != 1 && m_sawSound)
    {
        world.StopSound(m_sawSound);     // the saw stops (SndStop(Seid_csaw) in the reactions)
        m_sawSound = 0;
    }
    m_flags |= 0x100;                              // em10FindCk2 / setFindPL: it has found the player
    if (holding && !(group == 1 && (routine == RNeckHang || routine == RBackhold)))
    {
        // the plem10 routines end the player's hold as soon as the Ganado leaves it
        m_flags &= ~0x800u;
        world.BreakHold();
    }
}

void Ganado::HitByBullet(World& world, const re4::Hit& hit, bool react)
{
    // em10DmSetWep02, the plain Ganado's branch
    if (hp <= 0)
    {
        if (m_flags & 0x10)
        {
            headLost = hit.part == Head && hit.weapon != Knife;
            SetIn(3, XDown);
            return;
        }
        if ((m_flags & 0x40) && Leg(hit.part))
        {
            SetIn(2, 3);
            return;
        }
        if (hit.part == Head && hit.weapon != Knife)
        {
            // the head shot off: blown down, or (two times in three, while walking at or grabbing for him) left standing
            // headless to fall (Dm_KnockOut: not yet, it is blown down)
            headLost = true;
            SetIn(2, DBlow);
            return;
        }
        if ((hit.part == 8 || hit.part == 0xE) && world.Random() % 3 != 0)
        {
            SetIn(2, DBlow);
            return;
        }
        SetIn(3, XNormal);
        return;
    }
    if (m_flags & 8)
    {
        m_wakeTimer = 0;
        return;
    }
    if (m_flags & 0x10)
    {
        m_wakeTimer = 0;
        if (react)
            SetIn(2, DDown);
        return;
    }
    if (weapon.type == Chainsaw)
    {
        // EM10_GUARD_CK: a chainsaw Ganado shrugs off a few hits (2 to 4) before each flinch
        if (m_sawGuard)
        {
            m_sawGuard--;
            return;
        }
        m_sawGuard = static_cast<int>(world.Random() % 3) + 2;
    }
    if (hit.part == Head)
    {
        if (react)
            SetIn(2, DHead);
        return;
    }
    if (m_flags & 0x40)
    {
        if (react)
            SetIn(2, Leg(hit.part) ? 3 : 2);
        return;
    }
    if (hit.weapon == Knife && world.Random() % 3 == 0)
        return;
    if (react)
        SetIn(2, DSmall);
}

void Ganado::Damage(World& world)
{
    // em10_R0_Damage: in a damage routine (Be_flg 8)
    m_flags |= 8;
    switch (routine)
    {
    case DSmall:
    case 2:      // Dm_DashUp: not yet, a flinch
        Flinch(world);
        break;
    case DHead:
        HeadHit(world);
        break;
    case DBlow:
    case 3:      // Dm_DashDown: not yet, knocked down
        Blow(world);
        break;
    case DKneeDown:
        KneeDown(world);
        break;
    case DDown:
        DownHit(world);
        break;
    default:
        Flinch(world);
        break;
    }
}

void Ganado::Die(World& world)
{
    switch (routine)
    {
    case XDown:
        DieDown(world);
        break;
    case XNormal:
        DieNormal(world);
        break;
    default:
        DieCramp(world);
        break;
    }
}

void Ganado::Flinch(World& world)
{
    switch (step)
    {
    case 0:
    {
        // em10_R1_Dm_Small: the flinch by where it was hit, from in front or behind
        int part = m_hit.part;
        int type;
        if (std::fabs(Muku(m_hit.from, facing, Pi)) < HalfPi)
        {
            type = part == 8 ? 1 : 0;
            if (part == 9)
                type = 2;
            if (part == 0xE)
                type = 3;
            if (part == 0xF)
                type = 4;
            if (part == 0x13)
                type = 5;
            if (part == 0x17)
                type = 6;
            if (part == 0x14)
                type = 8;
            if (part == 0x18)
                type = 9;
        }
        else
        {
            type = 7;
            if (part == 0x14)
                type = 8;
            if (part == 0x18)
                type = 9;
            if (part == 9)
                type = 0xA;
            if (part == 0xF)
                type = 0xB;
        }
        m_timer = 0;
        m_timer2 = 0;
        m_timer5 = 10;
        int m0 = 0x26, m1 = 0x27;
        std::uint32_t flags = (motion.flags & Mirrored) ? Plain : MirroredPlain;
        auto pick2 = [&](int a0, int a1, int b0, int b1, bool b) {
            m0 = b ? b0 : a0;
            m1 = b ? b1 : a1;
            if (b)
            {
                m_timer = 10;
                m_timer2 = 0x3C;
            }
        };
        switch (type)
        {
        default:
        case 0:
            if (world.Random() % 3 != 0)
                m0 = 0x28, m1 = 0x29;
            if (weapon.type == Chainsaw)
                m0 = 0xF7, m1 = 0xF8;
            break;
        case 1:
            pick2(0x28, 0x29, 0x33, 0x34, world.Random() & 1);
            flags = Plain;
            break;
        case 2:
            pick2(0x32, NoSequence, 0x33, 0x34, world.Random() & 1);
            flags = Plain;
            break;
        case 3:
        {
            bool b = world.Random() & 1;
            pick2(0x2A, 0x2B, 0x33, 0x34, b);
            flags = b ? MirroredPlain : Plain;
            break;
        }
        case 4:
            pick2(0x32, NoSequence, 0x33, 0x34, world.Random() & 1);
            flags = MirroredPlain;
            break;
        case 5:
        case 6:
        {
            std::uint32_t r = world.Random() % 3;
            if (r == 0)
                m0 = 0x35, m1 = 0x36;
            else if (r == 1)
                m0 = 0x37, m1 = 0x38;
            else
            {
                m0 = 0x51, m1 = 0x52;      // down on a knee
                m_flags |= 0x20;
                m_timer = 999;
            }
            m_timer5 = 0;
            flags = type == 5 ? Plain : MirroredPlain;
            break;
        }
        case 7:
            m0 = weapon.type == Chainsaw ? 0xF9 : 0x45, m1 = weapon.type == Chainsaw ? 0xFA : 0x46;
            m_timer5 = 0;
            m_timer = 10;
            break;
        case 8:
        case 9:
            if (world.Random() % 3 != 2)
            {
                m0 = 0x39, m1 = 0x3A;      // stunned: RE4 offers Leon's kick here (not yet)
                m_timer = 10;
            }
            else
            {
                m0 = 0x51, m1 = 0x52;
                m_flags |= 0x20;
                m_timer = 999;
            }
            m_timer5 = 0;
            flags = type == 8 ? Plain : MirroredPlain;
            break;
        case 0xA:
        case 0xB:
            m0 = 0x47, m1 = 0x48;
            m_timer5 = 0;
            flags = type == 0xA ? Plain : MirroredPlain;
            break;
        }
        SetMotion(world, m0, m1, 6, flags);
        step = 1;
        [[fallthrough]];
    }
    case 1:
    {
        if (m_timer)
            m_timer--;
        else
            m_flags &= ~8u;
        if (m_timer2)
        {
            m_timer2--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.09817477f));
        }
        if (motion.keyOld.free & 2)
            m_flags |= 0x40000000;
        bool ended = Move();
        if (ended || (motion.keyOld.free & 4))
        {
            if (motion.keyOld.free & 0x80)
            {
                m_flags |= 0x10 | 0x1000000;
                Set(RDownWakeWait);
            }
            else
                WalkSet(world);
        }
        else if (!(motion.keyOld.free & 0x80) && m_timer5)
            m_timer5--;
        break;
    }
    }
}

void Ganado::HeadHit(World& world)
{
    switch (step)
    {
    case 0:
    {
        // em10_R1_Dm_Head: one of three head flinches from in front, two from behind (RE4 offers Leon's kick here: not yet)
        std::uint32_t flags = (m_flags & 0x1000000) ? MirroredPlain : Plain;
        int m = 0x2C;
        if (std::fabs(Muku(m_hit.from, facing, Pi)) < HalfPi)
        {
            std::uint32_t r = world.Random() % 3;
            m = r == 1 ? 0x2E : r == 2 ? 0x30 : 0x2C;
        }
        else
            m = (world.Random() & 1) ? 0x2E : 0x2C;
        SetMotion(world, m, m + 1, 6, flags);
        m_timer = 15;
        step = 1;
        [[fallthrough]];
    }
    case 1:
        if (m_timer)
            m_timer--;
        else
            m_flags &= ~8u;
        if (Move())
            WalkSet(world);
        break;
    }
}

void Ganado::Blow(World& world)
{
    switch (step)
    {
    case 0:
    {
        // em10_R1_Dm_Blow: blown off its feet, forward or back by where the hit came from (sub 1: a blow, its fall heavier)
        m_timer = sub ? 1 : 0;
        sub = world.Random() & 1;
        std::uint32_t flags = sub ? Plain : MirroredPlain;
        float ang = std::fabs(Muku(m_hit.from, facing, Pi));
        m_travelScale = 1.0f;
        if ((world.Random() % 10) > 6 || hp > 0)
        {
            if (ang < HalfPi)
            {
                bool back = (world.Random() & 1) != 0;
                SetMotion(world, back ? 0x43 : 0x3F, back ? 0x44 : 0x40, 3, flags);
                facing = Limit(facing + Muku(m_hit.from, facing, Pi));
                if (back)
                    m_flags &= ~0x20u;
                else
                    m_flags |= 0x20;
            }
            else
            {
                bool first = (world.Random() & 1) != 0;
                SetMotion(world, first ? 0x4B : 0x4D, first ? 0x4C : 0x4E, 3, flags);
                // facing away from where the hit came from
                facing = Limit(facing + Clamp(Limit(std::atan2(place[0] - m_hit.from[0], place[2] - m_hit.from[2]) - facing), Pi));
                if (first)
                    m_flags |= 0x20;
                else
                    m_flags &= ~0x20u;
            }
        }
        else
        {
            if (ang < HalfPi && (world.Random() % 10) > 6)
            {
                SetMotion(world, 0x41, 0x42, 3, flags);
                m_flags &= ~0x20u;
            }
            else
            {
                SetMotion(world, 0x3B, 0x3C, 3, flags);
                m_flags |= 0x20;
                if (sub == 1)
                    m_travelScale = 2.0f;
            }
            facing = Limit(facing + Muku(m_hit.from, facing, Pi));
        }
        step = 1;
        [[fallthrough]];
    }
    case 1:
        // (RE4 also drops it off a ledge it's blown over, with landing damage: not yet)
        if (motion.keyOld.free & 0x80)
            m_flags |= 0x10 | 0x1000000;
        if (Move())
        {
            m_travelScale = 1.0f;
            if (hp <= 0)
                SetIn(3, XCramp, 0, 1);
            else
                Set(RDownWakeWait);
        }
        break;
    }
}

void Ganado::KneeDown(World& world)
{
    switch (step)
    {
    case 0:
    {
        std::uint32_t flags = (motion.flags & Mirrored) ? MirroredPlain : Plain;
        sub = world.Random() & 1;
        if (std::fabs(Muku(m_hit.from, facing, Pi)) < HalfPi)
        {
            SetMotion(world, 0x3D, 0x3E, 15, flags);
            m_flags |= 0x20;
        }
        else
        {
            SetMotion(world, 0x49, 0x4A, 15, flags);
            m_flags &= ~0x20u;
        }
        step = 1;
        [[fallthrough]];
    }
    case 1:
        if (motion.keyOld.free & 0x80)
            m_flags |= 0x10 | 0x1000000;
        if (Move())
        {
            if (hp <= 0)
                SetIn(3, XCramp);
            else
                Set(RDownWakeWait);
        }
        break;
    }
}

void Ganado::DownHit(World& world)
{
    switch (step)
    {
    case 0:
        SetMotion(world, (m_flags & 0x20) ? 0x4F : 0x50, NoSequence, 5, (motion.flags & Mirrored) ? MirroredPlain : Plain);
        step = 1;
        [[fallthrough]];
    case 1:
        m_flags |= 0x10 | 0x1000000;
        if (Move())
            Set(RDownWake);
        break;
    }
}

void Ganado::DieCramp(World& world)
{
    // dead and still (RE4 later sinks the body away, Die_Lost: not yet)
    (void)world;
    m_flags |= 0x10 | 0x1000000;
    step = 1;
    Move();
}

void Ganado::DieDown(World& world)
{
    m_flags |= 0x10 | 0x1000000;
    switch (step)
    {
    case 0:
        SetMotion(world, (m_flags & 0x20) ? 0x6B : 0x6C, NoSequence, 6, Plain);
        step = 1;
        [[fallthrough]];
    case 1:
        if (Move())
            SetIn(3, XCramp, 0, 1);
        break;
    }
}

void Ganado::DieNormal(World& world)
{
    switch (step)
    {
    case 0:
        SetMotion(world, 0x67, 0x68, 15, Plain);
        m_flags &= ~0x20u;
        step = 1;
        [[fallthrough]];
    case 1:
        if (motion.keyOld.free & 0x80)
            m_flags |= 0x10 | 0x1000000;
        if (Move())
            SetIn(3, XCramp, 0, 1);
        break;
    }
}

// ---- the chainsaw -----------------------------------------------------------------------------------------------------

void Ganado::Stay(World& world)
{
    // Stay: the player dead, it stands its ground (the idle)
    if (step == 0)
    {
        SetMotion(world, weapon.type == Chainsaw ? 0xE6 : 5, NoSequence, 10, Looping);
        step = 1;
    }
    Move();
}

void Ganado::SawStart(World& world)
{
    switch (step)
    {
    case 0:
        SetMotion(world, 0xE7, 0xE8, 10, Plain);
        m_timer = 30;
        step = 1;
        [[fallthrough]];
    case 1:
        if ((motion.keyOld.free & 4) && !(m_flags & SawRunning))
        {
            m_flags |= SawRunning;     // the saw runs (SndCall(6, 0x4C); its effect: not yet)
            world.Sound(6, 0x4C, &place);
        }
        if (m_timer)
            m_timer--;
        if (Move())
            WalkSet(world);
        else if ((motion.keyOld.free & 1) && m_goAngle > 1.9634955f)
            Set(RTurn180);
        break;
    }
}

bool Ganado::SawAttackCheck(World& world)
{
    // em10CsawAtkCk: running at the player in front within 1.5 m (4 m when he runs at it), level with it, nothing between;
    // the swing (C_SawAtk) three times in ten, else the overhead critical (C_SawCriAtk; the US disc: eff_country not 0)
    if (weapon.type != Chainsaw || m_attackWait != 0 || !(m_flags & 1))
        return false;
    if (m_playerAngle > 0.7853982f || std::fabs(place[1] - world.PlayerPlace()[1]) > 500.0f)
        return false;
    if (m_toPlayer2 > 2250000.0f && (!world.PlayerRunning() || m_toPlayer2 > 16000000.0f))
        return false;
    Vec3 a = place, b = world.PlayerPlace();
    a[1] += 1500.0f;
    b[1] += 1500.0f;
    if (!world.LineClear(a, b))
        return false;
    Set(world.Random() % 100 <= 29 ? RSawAttack : RSawCriticalAttack);
    return true;
}

namespace
{
// The squared distance between segments pq and rs
float SegmentDistance2(const Vec3& p, const Vec3& q, const Vec3& r, const Vec3& s)
{
    Vec3 d1{q[0] - p[0], q[1] - p[1], q[2] - p[2]}, d2{s[0] - r[0], s[1] - r[1], s[2] - r[2]}, w{p[0] - r[0], p[1] - r[1], p[2] - r[2]};
    auto dot = [](const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    float a = dot(d1, d1), b = dot(d1, d2), c = dot(d2, d2), d = dot(d1, w), e = dot(d2, w);
    float den = a * c - b * b;
    float sc = den > 1e-6f ? (b * e - c * d) / den : 0.0f;
    sc = sc < 0 ? 0 : sc > 1 ? 1 : sc;
    float tc = c > 1e-6f ? (b * sc + e) / c : 0.0f;
    if (tc < 0)
    {
        tc = 0;
        sc = a > 1e-6f ? -d / a : 0;
    }
    else if (tc > 1)
    {
        tc = 1;
        sc = a > 1e-6f ? (b - d) / a : 0;
    }
    sc = sc < 0 ? 0 : sc > 1 ? 1 : sc;
    Vec3 diff{w[0] + sc * d1[0] - tc * d2[0], w[1] + sc * d1[1] - tc * d2[1], w[2] + sc * d1[2] - tc * d2[2]};
    return dot(diff, diff);
}
}  // namespace

bool Ganado::SawHitCheck(World& world)
{
    // em10CsawHitCk on the swing's hit frames: the blade (from 500 ahead of the saw's origin to 1000 behind it, then from its
    // origin, then from 200 behind) swept by Em10AtkTbl[12]'s 500 mm sphere against the player (taken as his body from 200
    // to 1700 mm up, 250 mm round: Outbreak's characters have no RE4 hit parts), not hurt already, nothing between; a catch
    // leaves him 1 life (the kill is the catch's)
    if (!(motion.keyOld.free & 1) || weapon.type == 0 || pose.size() <= static_cast<std::size_t>(weapon.bone))
        return false;
    if (world.PlayerHurtNow() || world.PlayerLife() <= 0)
        return false;
    const Mat4& hand = pose[static_cast<std::size_t>(weapon.bone)];
    // the saw's frame: the hand's, moved and turned as em10WeaponSet hangs it (Rz * Ry * Rx)
    float sx = std::sin(weapon.turn[0]), cx = std::cos(weapon.turn[0]), sy = std::sin(weapon.turn[1]), cy = std::cos(weapon.turn[1]);
    float sz = std::sin(weapon.turn[2]), cz = std::cos(weapon.turn[2]);
    float r[3][3] = {{cz * cy, cz * sx * sy - sz * cx, cz * cx * sy + sz * sx},
                     {sz * cy, sz * sx * sy + cz * cx, sz * cx * sy - cz * sx},
                     {-sy, cy * sx, cy * cx}};
    auto sawPoint = [&](float z) {
        // the point (0, 0, z) of the saw: in the hand's frame, then the model's, then the room's
        Vec3 h{r[0][2] * z + weapon.offset[0], r[1][2] * z + weapon.offset[1], r[2][2] * z + weapon.offset[2]};
        Vec3 m{hand[0][0] * h[0] + hand[0][1] * h[1] + hand[0][2] * h[2] + hand[0][3],
               hand[1][0] * h[0] + hand[1][1] * h[1] + hand[1][2] * h[2] + hand[1][3],
               hand[2][0] * h[0] + hand[2][1] * h[1] + hand[2][2] * h[2] + hand[2][3]};
        Vec3 t = Turned(m, facing);
        return Vec3{place[0] + t[0], place[1] + t[1], place[2] + t[2]};
    };
    Vec3 player = world.PlayerPlace();
    Vec3 low{player[0], player[1] + 200.0f, player[2]}, high{player[0], player[1] + 1700.0f, player[2]};
    constexpr float Reach = 500.0f + 250.0f;
    for (float from : {500.0f, 0.0f, -200.0f})
    {
        Vec3 a = sawPoint(from), b = sawPoint(-1000.0f);
        if (SegmentDistance2(a, b, low, high) < Reach * Reach && world.LineClear(Vec3{player[0], player[1] + 1000.0f, player[2]}, a))
        {
            world.SetPlayerLife(1);
            return true;
        }
    }
    return false;
}

void Ganado::SawAttack(World& world, bool critical)
{
    switch (step)
    {
    case 0:
        // the swing (0xE9, from its frame 30) or the overhead critical (0xEB); the saw's roar (not yet)
        if (critical)
            SetMotion(world, 0xEB, 0xEC, 10, Plain);
        else
            SetMotion(world, 0xE9, 0xEA, 10, Plain, 0x1E);
        m_timer = 5;
        world.StopSound(m_sawSound);
        m_sawSound = world.Sound(6, 0x50, &place);   // the saw revved, and its roar
        world.Sound(6, 0x3D, &place);
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.09817477f));
        }
        if (Move())
            WalkSet(world);
        break;
    }
}

void Ganado::SawHit(World& world)
{
    m_flags |= 0x800;
    switch (step)
    {
    case 0:
        // the saw in his neck: 19 then 41 frames to mash his way out (over 30 presses), else he dies
        if (world.PlayerIsAda())
            HoldPlayer(world, 0.0f, 8.56f, 520.49f, World::HeldMotion::SawStruggle);
        else
            HoldPlayer(world, 0.0f, -15.17f, 853.48f, World::HeldMotion::SawStruggle);
        SetMotion(world, 0xFB, NoSequence, 5, Plain);
        world.StopSound(m_sawSound);
        m_sawSound = world.Sound(6, 0x4F, &place);   // into his neck
        m_timer = 19;
        m_timer2 = 41;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        if (m_timer)
            m_timer--;
        else if (m_timer2)
            m_timer2--;
        else
            world.SetPlayerLife(0);
        if (world.PlayerLife() <= 0)
        {
            world.StopSound(m_sawSound);
            m_sawSound = world.Sound(6, 0x54, &place);
            step = 4;
            SawHit(world);
            return;
        }
        if (CatchMove(world) || world.MashCount() > 30)
        {
            world.StopSound(m_sawSound);
            m_sawSound = world.Sound(6, 0x54, &place);
            step = 2;
        }
        break;
    }
    case 2:
        SetMotion(world, 0xFE, 0xFF, 5, Plain);
        world.HoldPlayer(World::HeldMotion::SawBreakFree);
        step = 3;
        [[fallthrough]];
    case 3:
        m_flags &= ~0x800u;
        if (Move())
        {
            world.ReleasePlayer();
            int level = world.GameLevel();
            m_attackWait = level <= 1 ? 90 : level <= 3 ? 45 : 15;
            WalkSet(world);
        }
        break;
    case 4:
        // he dies: the saw through his neck, his head off 15 frames into his death
        SetMotion(world, 0xFD, NoSequence, 5, Plain);
        world.HoldPlayer(World::HeldMotion::SawDeath);
        m_timer = 30;
        m_timer3 = 15;
        step = 5;
        [[fallthrough]];
    case 5:
        if (m_timer)
            m_timer--;
        else
            m_flags &= ~0x800u;
        if (m_timer3 && --m_timer3 == 0)
            world.PlayerHeadLost();
        if (Move())
        {
            world.ReleasePlayer();
            Set(RStay);
        }
        break;
    }
}

void Ganado::SawCriticalHit(World& world)
{
    m_flags |= 0x800;
    switch (step)
    {
    case 0:
        // the overhead critical: his head off at once, no escape
        SetMotion(world, 0x100, NoSequence, 5, Plain);
        HoldPlayer(world, 0.0f, 24.27f, 805.87f, World::HeldMotion::SawDecapitated);
        world.StopSound(m_sawSound);
        m_sawSound = world.Sound(6, 0x4F, &place);
        m_timer = 18;
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer && --m_timer == 0)
        {
            world.SetPlayerLife(0);
            world.PlayerHeadLost();
            world.StopSound(m_sawSound);
            m_sawSound = world.Sound(6, 0x54, &place);
        }
        if (CatchMove(world))
        {
            world.ReleasePlayer();
            Set(RStay);
        }
        break;
    }
}
}  // namespace re4
