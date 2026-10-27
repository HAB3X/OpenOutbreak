// Resident Evil 4's Colmillos (re4_dog.h)
#include "re4_dog.h"

#include "re4_math.h"

#include <algorithm>
#include <cmath>

namespace re4
{
namespace
{
// em22's archive (the decomp's arc/em22.h numbers, as the pack's motions are named)
constexpr int MotionWait = 0x07, MotionRun = 0x09, MotionGrowl = 0x0D, MotionShake = 0x0E, MotionSideStep = 0x0F,
              MotionSmall = 0x10, MotionBlowBack = 0x11, MotionBlowFront = 0x12, MotionBlowSide = 0x13, MotionWakeFront = 0x14,
              MotionWakeBack = 0x15, MotionLeap = 0x16, MotionBiteOn = 0x17, MotionBite = 0x18, MotionBiteOff = 0x19,
              MotionBiteKill = 0x1A, MotionTurn = 0x3E, MotionTurnBack = 0x3F, MotionEscape = 0x40, MotionWaitTurn = 0x44,
              MotionSmall2 = 0x45, MotionLashHit = 0x4F, MotionLash = 0x50;
constexpr int SeqRun = 0x21, SeqGrowl = 0x27, SeqShake = 0x2C, SeqSideStep = 0x2D, SeqBlowBack = 0x2E, SeqBlowFront = 0x2F,
              SeqBlowSide = 0x30, SeqWakeFront = 0x31, SeqWakeBack = 0x32, SeqLeap = 0x33, SeqBiteOff = 0x34, SeqTurn = 0x41,
              SeqTurnBack = 0x42, SeqEscape = 0x43, SeqWaitTurn = 0x46, SeqLash = 0x52;
// Dm_Blow's fall and landing by the side it was hit from (front, back, either side)
constexpr int MotionFall[3] = {0x53, 0x55, 0x57}, MotionLand[3] = {0x54, 0x56, 0x58};
// its sounds (block 8, em22.snd): the leap's bark, the yelp, the landing, the death, the bite's
constexpr int SoundBark = 8, SoundYelp = 0xC, SoundLand = 0x10, SoundBiteEnd = 0x11, SoundBite = 0x12, SoundBiteOn = 0x15,
              SoundDie = 0x1E, SoundGone = 0x26, SoundGrowl = 0x28, SoundLash1 = 0x2C, SoundLash2 = 0x2D, SoundLash3 = 0x2E,
              SoundLashHit = 0x2F, SoundPlayerBitten = 0x21, SoundPlayerFreed = 0x22;
// Guard_r: the placement list's guard radius (x 1000), RE4's list editor's default 10 (t_emlist.cpp)
constexpr float GuardRadius = 10000.0f;
}  // namespace

bool Colmillo::Seen(World& world) const
{
    Vec3 a = place, b = world.PlayerPlace();
    a[1] += 500.0f;
    b[1] += 500.0f;
    return world.LineClear(a, b);
}

bool Colmillo::PlayerFacesIt(World& world, float limit) const
{
    Vec3 player = world.PlayerPlace();
    return std::fabs(Limit(std::atan2(place[0] - player[0], place[2] - player[2]) - world.PlayerFacing())) < limit;
}

bool Colmillo::InBox(World& world, float ahead) const
{
    Vec3 to = Minus(world.PlayerPlace(), place);
    Vec3 v = Turned(to, -facing);
    return v[0] <= 500.0f && v[0] >= -500.0f && v[2] <= ahead && v[2] >= 0.0f && v[1] <= 500.0f && v[1] >= -500.0f;
}

void Colmillo::Look(World& world)
{
    // Em22RouteCk, once in 4 frames (its set number's): him in sight, the way to him (straight: RE4's route finding isn't here),
    // and its target: the escape point while it runs away (straight away from him), else him
    if (hp <= 0 || (m_frames & 3) != (m_setNumber & 3))
        return;
    Vec3 player = world.PlayerPlace();
    m_flags &= ~1u;
    if (Seen(world))
        m_flags |= 1;
    m_routePlace = player;
    m_routeAngle = Muku(player, facing, Pi);
    m_routeAngleAbs = std::fabs(m_routeAngle);
    m_targetAngleAbs = m_routeAngleAbs;
    m_playerDistance = std::sqrt(Length2(Minus(player, place)));
    if (m_escapeTimer)
    {
        Vec3 away = Minus(place, player);
        m_routePlace = Plus(place, away);
        m_targetAngleAbs = std::fabs(Muku(m_routePlace, facing, Pi));
    }
}

void Colmillo::RunMotion(World& world)
{
    // em22SetRunMotion: the run with one of five sequences, by its set number
    SetMotion(world, MotionRun, SeqRun + static_cast<int>(m_setNumber % 5), 10, Looping);
}

void Colmillo::RunTurn()
{
    // em22RunTurn: toward where it runs, slower while stuck
    facing = Limit(facing + Muku(m_routePlace, facing, m_stuckTimer ? 0.058904864f : 0.078539819f));
}

bool Colmillo::ParasiteCheck()
{
    // em22SetParasiteCk: not grown yet and its wait counted down
    if (m_flags & 0x10)
        return false;
    if (m_parasiteWait)
    {
        m_parasiteWait--;
        return false;
    }
    return true;
}

bool Colmillo::PlayerRunsAt(World& world)
{
    // em22PlRunCk2: running, within 45 degrees in front of it, and it within 1500 mm either side of his way
    if (!world.PlayerRunning() || std::fabs(Muku(world.PlayerPlace(), facing, Pi)) > 0.7853982f)
        return false;
    Vec3 v = Turned(Minus(place, world.PlayerPlace()), -world.PlayerFacing());
    return v[0] <= 1500.0f && v[0] >= -1500.0f;
}

void Colmillo::Step(World& world, Vec3& travel)
{
    m_frames++;
    if (!m_started)
    {
        // em22_R0_Init: the parasites' wait (300 to 1199 frames), then Wait (set 0's start)
        m_started = true;
        m_parasiteWait = static_cast<int>(Rnd(world.Random()) % 900) + 300;
        if (group == 1 && routine == 0)
            Set(RWait);
        SetMotion(world, MotionWait, NoSequence, 0, Looping);
    }
    // cEm22::move: stuck counted (it moved less than half of what it meant to), the waits counted down, the frame's flags cleared
    float wanted = std::hypot(m_travelLast[0], m_travelLast[2]);
    float moved = std::hypot(place[0] - m_placeLast[0], place[2] - m_placeLast[2]);
    if (moved < wanted * 0.5f)
    {
        m_stuckTimer = 3;
        m_stuckCount++;
    }
    else
        m_stuckCount = 0;
    m_placeLast = place;
    m_travel = {};
    m_flags &= ~0x2AEu;
    if (m_playerHurtWait)
        m_playerHurtWait--;
    if (world.PlayerHurtNow())
        m_playerHurtWait = 30;
    if (m_stuckTimer)
        m_stuckTimer--;
    if (m_escapeTimer)
        m_escapeTimer--;
    if (world.PlayerLife() <= 0)
        m_escapeTimer = 1;
    Vec3 player = world.PlayerPlace();
    float dx = player[0] - place[0], dz = player[2] - place[2];
    m_toPlayer2 = dx * dx + dz * dz;
    Look(world);
    if (group == 1)
    {
        // the branch checks: br_JumpAtk and br_ParaAtk on the motion's hit key, not while he's hurt (RE4's isDamage, which covers his
        // being held by anyone: here that's asked apart)
        const bool free = (motion.keyOld.free & 1) && !world.PlayerHurtNow() && !world.PlayerHeld();
        if (routine == RJumpAttack && free && (m_flags & 1) && InBox(world, 1200.0f) &&
            world.LineClear(Plus(place, {0, 1500, 0}), Plus(player, {0, 1500, 0})) && Seen(world))
            Set(RJumpAttackHit);
        if (routine == RParaAttack && free && InBox(world, 4000.0f))
            Set(RParaAttackHit);
        switch (routine)
        {
        case RWait: Wait(world); break;
        case RRunAbout: RunAbout(world); break;
        case RRun: Run(world); break;
        case RTurn: Turn(world); break;
        case REscape: Escape(world); break;
        case RThreat: Threat(world); break;
        case RSideStep: SideStep(world); break;
        case RJumpAttack: JumpAttack(world); break;
        case RJumpAttackHit: JumpAttackHit(world); break;
        case RParaAttack: ParaAttack(world); break;
        case RParaAttackHit: ParaAttackHit(world); break;
        case RWakeup: Wakeup(world); break;
        case RParasite: Parasite(world); break;
        default: Set(RWait); break;
        }
    }
    else if (group == 2)
    {
        if (routine == RSmall)
            Small(world);
        else
            Blow(world);
    }
    else if (group == 3)
        Lost(world);
    // a growl now and then while the parasites are out
    if (hp > 0 && (m_flags & 0x10) && (m_frames % 30) == 0)
        world.Sound(8, SoundGrowl, &place);
    travel = m_travelLast = m_travel;
}

void Colmillo::Hit(World& world, const re4::Hit& hit)
{
    // em22DmCk: the yelp; a kill, or a hit while it leaps, blows it away; else by the weapon: the handguns, the knife, the TMP and the
    // like a flinch (not while it gets up or grows its parasites), the rest blown away, a shotgun near (within 6 m) blown away three
    // times in four, far a flinch
    world.Sound(8, SoundYelp, &place);
    if (group == 1 && (routine == RJumpAttackHit || routine == RParaAttackHit))
        world.BreakHold();
    if (hp <= 0 || (m_flags & 8))
    {
        SetIn(2, RBlow);
        m_hit = hit;
        return;
    }
    bool near = hit.distance2 < 36000000.0f;
    m_hit = hit;
    switch (hit.weapon)
    {
    case 0: case 1: case 2: case 3: case 4: case 0xB: case 0xC: case 0x10: case 0x11: case 0x1B: case 0x1D: case 0x26: case 0x27:
    case 0x2B:
        if (m_flags & 0x22)
            return;
        SetIn(2, RSmall);
        break;
    case 7: case 8: case 0x21:
        if (near)
            SetIn(2, (Rnd(world.Random()) & 3) ? RBlow : RSmall);
        else if (!(m_flags & 0x22))
            SetIn(2, RSmall);
        break;
    default:
        SetIn(2, RBlow);
        break;
    }
}

void Colmillo::Wait(World& world)
{
    // Wait: the idle, turning slowly to him when he's off to one side; him seen within its guard radius, or a shot fired within 25 m,
    // sets it running about (the shot: not here)
    m_flags |= 4;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionWait, NoSequence, 30, Looping);
        step++;
        [[fallthrough]];
    case 1:
        Move();
        if (m_routeAngleAbs > 0.7853982f)
            step++;
        break;
    case 2:
        SetMotion(world, MotionWaitTurn, SeqWaitTurn, 10, Looping);
        step++;
        [[fallthrough]];
    case 3:
        facing = Limit(facing + Muku(m_routePlace, facing, 0.049087387f));
        Move();
        if (m_routeAngleAbs < 0.2617994f)
            step = 0;
        break;
    }
    if ((m_flags & 1) && m_toPlayer2 < GuardRadius * GuardRadius)
        Set(RRunAbout);
}

void Colmillo::RunAbout(World& world)
{
    // RunAbout: runs at him for 3 to 5 steps; close and before it, the growl; stuck, a turn; him running far off, the charge; him
    // within 2.5 m, it runs away; its parasites may grow; him behind it, a turn
    m_flags |= 4;
    switch (step)
    {
    case 0:
        sub = 1;
        RunMotion(world);
        m_timer = static_cast<int>(Rnd(world.Random()) % 3) + 3;
        step++;
        [[fallthrough]];
    case 1:
        RunTurn();
        Move();
        if ((m_flags & 1) && m_toPlayer2 < 49000000.0f && m_routeAngleAbs < 0.5235988f)
            Set(RThreat);
        else if (m_stuckCount > 5)
            Set(RTurn);
        else if (world.PlayerRunning() && m_playerDistance > 5000.0f)
            Set(RRun);
        break;
    }
    if (routine != RRunAbout)
        return;
    if (m_toPlayer2 < 6250000.0f)
        Set(REscape);
    else if (ParasiteCheck())
        Set(RParasite);
    else if (m_targetAngleAbs > 2.0943952f)
        Set(RTurn);
}

void Colmillo::Run(World& world)
{
    // Run: the charge; within 4.5 m before it (him not running) or 2 m, the leap half the time when he's in sight and the way clear,
    // else back to running about; him behind it, a turn
    m_flags |= 4;
    switch (step)
    {
    case 0:
        RunMotion(world);
        step++;
        [[fallthrough]];
    case 1:
        RunTurn();
        Move();
        if ((m_toPlayer2 < 20250000.0f && m_routeAngleAbs < 0.5235988f && !world.PlayerRunning()) ||
            (m_toPlayer2 < 4000000.0f && m_routeAngleAbs < 0.5235988f))
        {
            if (m_playerHurtWait == 0 && Seen(world) && (Rnd(world.Random()) % 10) > 4 && (m_flags & 1))
                Set(RJumpAttack);
            else
                Set(RRunAbout);
        }
        break;
    }
    if (routine != RRun)
        return;
    if (ParasiteCheck())
        m_flags |= 0x10;     // em22SetParasite: they grow out (not drawn yet)
    if (m_targetAngleAbs > 2.0943952f)
        Set(RTurn);
}

void Colmillo::Turn(World& world)
{
    // Turn: toward him (a quarter turn's motion either way, or the short one), a tenth of what's left a frame; then by how near he
    // is and whether he runs
    m_flags |= 4;
    switch (step)
    {
    case 0:
    {
        float ang = Limit(std::atan2(m_routePlace[0] - place[0], m_routePlace[2] - place[2]) - facing);
        if (std::fabs(ang) < 0.7853982f)
        {
            SetMotion(world, MotionTurn, SeqTurn, 3, Plain);
            m_delta = 0;
        }
        else if (ang < 0)
        {
            SetMotion(world, MotionTurnBack, SeqTurnBack, 3, MirroredPlain);
            m_delta = -HalfPi;
        }
        else
        {
            SetMotion(world, MotionTurnBack, SeqTurnBack, 3, Plain);
            m_delta = HalfPi;
        }
        m_delta = ang - m_delta;
        step++;
        [[fallthrough]];
    }
    case 1:
    {
        float d = m_delta * 0.1f;
        facing = Limit(facing + d);
        m_delta -= d;
        if (Move())
        {
            if (m_toPlayer2 < 6250000.0f)
                Set(REscape);
            else if (world.PlayerRunning())
            {
                if (m_playerDistance > 5000.0f)
                    Set(RRun);
            }
            else
                Set(m_playerDistance > 7000.0f ? RRunAbout : RThreat);
        }
        break;
    }
    }
}

void Colmillo::Escape(World& world)
{
    // Escape: away from him for 30 to 59 frames (turning about first when the way out is behind it); far enough (7 m) and its time
    // up, running about again; the way out behind it, a turn
    if (m_toPlayer2 < 25000000.0f)
        m_flags |= 4;
    if (step == 0)
    {
        m_escapeTimer = 2;
        Look(world);
        Vec3 away = Plus(place, Minus(place, world.PlayerPlace()));
        m_routePlace = away;
        if (std::fabs(Muku(away, facing, Pi)) > 2.3561945f)
            step = 2;
    }
    m_escapeTimer = 2;
    switch (step)
    {
    case 0:
        RunMotion(world);
        m_timer = static_cast<int>(Rnd(world.Random()) % 30) + 30;
        step++;
        [[fallthrough]];
    case 1:
        RunTurn();
        Move();
        break;
    case 2:
        SetMotion(world, MotionEscape, SeqEscape, 3, Plain);
        step++;
        [[fallthrough]];
    case 3:
        m_timer = static_cast<int>(Rnd(world.Random()) % 30) + 30;
        if (Move())
            step = 0;
        break;
    }
    if (m_timer)
        m_timer--;
    if (m_toPlayer2 > 49000000.0f && m_timer == 0)
    {
        Set(RRunAbout, 0, 1);
        return;
    }
    if (m_targetAngleAbs > 2.0943952f)
        Set(RTurn);
}

void Colmillo::Threat(World& world)
{
    // Threat: the growl at him for 30 to 44 frames while he looks at it, then the charge (or running about while he's hurt); him off
    // to its side, a turn; him running, the charge; within 4 m before it, or running at it within 7 m, the lash when the way is clear;
    // its parasites may grow; aimed at a while, a side step
    m_flags |= 4;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionGrowl, SeqGrowl, 10, Looping);
        m_timer = static_cast<int>(Rnd(world.Random()) % 15) + 30;
        m_lockCount = 0;
        step++;
        [[fallthrough]];
    case 1:
        Move();
        if (PlayerFacesIt(world, 1.0471976f))
        {
            if (m_timer)
                m_timer--;
            else
            {
                Set(m_playerHurtWait == 0 ? RRun : RRunAbout);
                break;
            }
        }
        if (m_routeAngleAbs > HalfPi)
            Set(RTurn);
        else if (world.PlayerRunning())
        {
            if (m_playerDistance > 5000.0f)
                Set(RRun);
        }
        else if (m_toPlayer2 < 16000000.0f && m_routeAngleAbs < 0.5235988f && m_playerHurtWait == 0 && Seen(world))
            Set(RParaAttack);
        else if (PlayerRunsAt(world) && m_toPlayer2 < 49000000.0f && m_playerHurtWait == 0 && Seen(world))
            Set(RParaAttack);
        break;
    }
    if (routine != RThreat)
        return;
    if (ParasiteCheck())
        Set(RParasite);
    // em22LockCk (him aiming at it): not known here, so no side step from it
}

void Colmillo::SideStep(World& world)
{
    // SideStep: to the side that's free (1 m probed either way), then the charge when he faces it, else running about
    m_flags |= 4;
    switch (step)
    {
    case 0:
    {
        bool right = world.Random() & 1;
        Vec3 from = Plus(place, {0, 500, 0});
        Vec3 side = Plus(from, Turned({right ? 1000.0f : -1000.0f, 0, 0}, facing));
        if (!world.LineClear(from, side))
            right = !right;
        SetMotion(world, MotionSideStep, SeqSideStep, 3, right ? MirroredPlain : Plain);
        step++;
        [[fallthrough]];
    }
    case 1:
        if (Move())
        {
            if (PlayerFacesIt(world, 1.0471976f) && m_playerHurtWait == 0)
                Set(RRun);
            else
                Set(RRunAbout, 0, 1);
        }
        break;
    }
}

void Colmillo::JumpAttack(World& world)
{
    // JumpAtk: the leap at him (its bark), turning a little onto him for 10 frames; missed, it runs away
    m_flags |= 4;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionLeap, SeqLeap, 3, Plain);
        world.Sound(8, SoundBark, &place);
        m_timer = 10;
        step++;
        [[fallthrough]];
    case 1:
        m_flags |= 8;
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(m_routePlace, facing, 0.049087387f));
        }
        if (Move())
            Set(REscape);
        break;
    }
}

void Colmillo::JumpAttackHit(World& world)
{
    // JumpAtkHit: on top of him, biting: 10 of his life a frame while he mashes (spared his last), a failed mash (under 15 presses)
    // bitten for 200 more; at 1 or less he's killed, else he throws it off and it gets up
    switch (step)
    {
    case 0:
        SetMotion(world, MotionBiteOn, NoSequence, 0, Plain);
        HoldPlayer(world, 0.0f, -41.59f, 638.16f, World::HeldMotion::DogPinned);
        world.Sound(8, SoundBiteOn, &place);
        step++;
        [[fallthrough]];
    case 1:
        if (CatchMove(world))
            step++;
        break;
    case 2:
    {
        SetMotion(world, MotionBite, NoSequence, 3, Plain);
        m_sounds[0] = world.Sound(8, SoundBite, &place);
        Vec3 player = world.PlayerPlace();
        m_sounds[2] = world.Sound(8, SoundPlayerBitten, &player);
        world.HoldPlayer(World::HeldMotion::DogBitten);
        step++;
        [[fallthrough]];
    }
    case 3:
        LifeDown(world, 10, true);
        if (Move())
        {
            if (world.MashCount() < 15)
                LifeDown(world, 200, false);
            if (world.PlayerLife() <= 1)
            {
                world.SetPlayerLife(0);
                step = 6;
            }
            else
                step = 4;
        }
        break;
    case 4:
        SetMotion(world, MotionBiteOff, SeqBiteOff, 3, Plain);
        world.HoldPlayer(World::HeldMotion::DogKickOff);
        m_timer = 45;
        step++;
        [[fallthrough]];
    case 5:
        if (motion.keyOld.free & 1)
        {
            world.StopSound(m_sounds[0]);
            world.StopSound(m_sounds[1]);
            world.Sound(8, SoundBiteEnd, &place);
            world.StopSound(m_sounds[2]);
            Vec3 player = world.PlayerPlace();
            world.Sound(8, SoundPlayerFreed, &player);
        }
        if (Move())
        {
            world.ReleasePlayer();
            Set(RWakeup);
        }
        break;
    case 6:
        SetMotion(world, MotionBiteKill, NoSequence, 3, Plain);
        world.StopSound(m_sounds[2]);
        world.HoldPlayer(World::HeldMotion::DogDeath);
        step++;
        [[fallthrough]];
    case 7:
        Move();
        break;
    }
}

void Colmillo::ParaAttack(World& world)
{
    // ParaAtk: the parasites lash out of its back at him (their sounds), it turning onto him for 15 frames; missed, it runs away
    m_flags |= 0x204;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionLash, SeqLash, 3, Plain);
        world.Sound(8, SoundLash3, &place);
        world.Sound(8, SoundLash1, &place);
        m_timer2 = 30;
        m_timer = 15;
        step++;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.19634955f));
        }
        if (m_timer2 && --m_timer2 == 0)
            world.Sound(8, SoundLash2, &place);
        if (Move())
            Set(REscape);
        else if (motion.keyOld.free & 0x80)
            m_flags |= 0x10;     // em22SetParasiteAtk, em22SetParasite: out (not drawn yet)
        break;
    }
}

void Colmillo::ParaAttackHit(World& world)
{
    // ParaAtkHit: the lash caught him: his side of it (plem22_ParaAtkHit: 10 of his life a frame for 45 frames), it holding its pose
    // turning onto him; then running about
    m_flags |= 0x204;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionLashHit, NoSequence, 3, Plain);
        world.HoldPlayer(World::HeldMotion::DogLashed);
        world.Sound(8, SoundLashHit, &place);
        m_timer = 45;
        step++;
        [[fallthrough]];
    case 1:
        facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.098174773f));
        if (m_timer)
        {
            m_timer--;
            LifeDown(world, 10, false);
        }
        if (Move())
        {
            world.ReleasePlayer();
            m_playerHurtWait = 30;
            Set(RRunAbout);
        }
        break;
    }
}

void Colmillo::Wakeup(World& world)
{
    // Wakeup: getting up (facing him or turned away), then running about
    switch (step)
    {
    case 0:
    {
        bool mirrored = (motion.flags & Mirrored) != 0;
        if (m_targetAngleAbs < HalfPi)
            SetMotion(world, MotionWakeFront, SeqWakeFront, 3, mirrored ? MirroredPlain : Plain);
        else
            SetMotion(world, MotionWakeBack, SeqWakeBack, 3, mirrored ? MirroredPlain : Plain);
        m_timer = 15;
        step++;
        [[fallthrough]];
    }
    case 1:
        if (m_timer)
        {
            m_timer--;
            m_flags |= 2;
        }
        if (Move())
            Set(RRunAbout);
        break;
    }
}

void Colmillo::Parasite(World& world)
{
    // Parasite: the shake as the parasites burst out of its back, then running about
    m_flags |= 0x20;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionShake, SeqShake, 3, Plain);
        step++;
        [[fallthrough]];
    case 1:
        if (Move())
            Set(RRunAbout);
        else if (motion.keyOld.free & 1)
            m_flags |= 0x10;     // em22SetParasite (not drawn yet)
        break;
    }
}

void Colmillo::Small(World& world)
{
    // Dm_Small: one of four yelps; then by chance it runs away, or charges; one time in four it side steps 8 frames in
    switch (step)
    {
    case 0:
    {
        std::uint32_t pick = world.Random() & 3;
        SetMotion(world, pick < 2 ? MotionSmall : MotionSmall2, NoSequence, 3, (pick & 1) ? MirroredPlain : Plain);
        world.Sound(8, SoundYelp, &place);
        m_lockCount = 0;
        m_timer = 8;
        step++;
        [[fallthrough]];
    }
    case 1:
        if (Move())
        {
            if (Rnd(world.Random()) & 1)
                Set(REscape);
            else
                Set(m_playerHurtWait == 0 ? RRun : RRunAbout);
        }
        else if (m_timer && --m_timer == 0 && (Rnd(world.Random()) & 3) == 0)
            Set(RSideStep);
        break;
    }
}

void Colmillo::Blow(World& world)
{
    // Dm_Blow: blown off its feet away from where the shot came (front, back, either side), flying until it lands (a fall from high
    // up taking 50 of its life a frame of the fall), then dead or getting up
    m_flags |= 2;
    int side = sub;
    switch (step)
    {
    case 0:
    {
        float ang = Muku(m_hit.from, facing, Pi);
        float a = std::fabs(ang);
        side = ang < 0 ? 3 : 2;
        if (a < 0.7853982f)
            side = 0;
        if (a > 2.3561945f)
            side = 1;
        sub = side;
        static const int Motions[4] = {MotionBlowFront, MotionBlowBack, MotionBlowSide, MotionBlowSide};
        static const int Seqs[4] = {SeqBlowFront, SeqBlowBack, SeqBlowSide, SeqBlowSide};
        static const Vec3 Speeds[4] = {{0, -100, -200}, {0, -100, 200}, {-200, -100, 0}, {200, -100, 0}};
        SetMotion(world, Motions[side], Seqs[side], 3, side == 3 ? MirroredPlain : Plain);
        m_blowSpeed = Turned(Speeds[side], facing);
        world.Sound(8, hp <= 0 ? SoundDie : SoundYelp, &place);
        m_timer = 1;
        m_timer2 = 0;
        step++;
        [[fallthrough]];
    }
    case 1:
        if (Move())
        {
            if (hp <= 0)
                SetIn(3, RLost);
            else
                Set(RWakeup);
        }
        else if (motion.keyOld.free & 2)
        {
            float floor;
            if (world.FloorHeight(place, floor) && place[1] <= floor + 1.0f)
                m_timer = 0;
            else
                step = 2;
        }
        break;
    case 2:
        SetMotion(world, MotionFall[side == 3 ? 2 : side], NoSequence, 3, side == 3 ? MirroredPlain : Plain);
        step++;
        [[fallthrough]];
    case 3:
    {
        m_flags |= 0x88;
        m_timer2++;
        m_travel = Plus(m_travel, m_blowSpeed);
        m_blowSpeed[1] -= 20.0f;
        Move();
        float floor;
        if (world.FloorHeight(Plus(place, m_travel), floor) && place[1] + m_travel[1] < floor)
        {
            m_travel[1] = floor - place[1];
            m_blowSpeed = {};
            hp -= m_timer2 * 50;      // LifeDownSet: the landing
            step++;
        }
        break;
    }
    case 4:
        SetMotion(world, MotionLand[side == 3 ? 2 : side], NoSequence, 3, side == 3 ? MirroredPlain : Plain);
        world.Sound(8, SoundLand, &place);
        step++;
        [[fallthrough]];
    case 5:
        if (Move())
        {
            if (hp <= 0)
                SetIn(3, RLost);
            else
                Set(RWakeup);
        }
        break;
    }
}

void Colmillo::Lost(World& world)
{
    // Die_Lost: the corpse; after 30 frames its last sound, then it sinks 3 mm a frame (squashed: not here) for 150 frames and fades
    switch (step)
    {
    case 0:
        m_timer = 30;
        m_timer2 = 150;
        m_scale = 1.0f;
        step++;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            if (--m_timer == 0)
                world.Sound(8, SoundGone, &place);
        }
        else
        {
            m_scale = std::max(0.1f, m_scale - 0.01f);
            m_travel[1] -= 3.0f;
        }
        if (m_timer2)
            m_timer2--;
        else
            step++;
        break;
    }
}
}  // namespace re4
