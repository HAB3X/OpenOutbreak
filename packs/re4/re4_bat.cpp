// Resident Evil 4's bats (re4_bat.h)
#include "re4_bat.h"

#include "re4_math.h"

#include <cmath>

namespace re4
{
namespace
{
// em29's archive (the decomp's arc/em29.h numbers, as the pack's motions are named)
constexpr int MotionWait = 0x07, MotionCeiling = 0x08, MotionCeilingDrop = 0x09, MotionLandUp = 0x0A, MotionWalk = 0x0B,
              MotionFly = 0x0C, MotionTurnRight = 0x0D, MotionTurnLeft = 0x0E, MotionTurnBack = 0x0F, MotionRecovery = 0x10,
              MotionDmLand = 0x11, MotionDmAir = 0x15, MotionSpin = 0x16, MotionDown = 0x17;
// its sounds (block 8, em29.snd): a hit's, coming down on the floor; the flaps (6-13), the rush's (4, 5 and 16-20), the
// squeaks (21-26) through the room's ctrl11 slots 8 and 9
constexpr int SoundHit = 0xE, SoundDown = 0xF;
// em29RouteCk's: him within 60 cm (squared) sends it off for 45 frames
constexpr float Shy2 = 360000.0f;
// em29_R1_WaitLand / WaitCeiling: him within 5 m (squared) wakes it
constexpr float Wake2 = 25000000.0f;
// em29DmCk's far shotgun hit: over 4 m (squared)
constexpr float Far2 = 16000000.0f;
// Guard_r: the placement list's guard radius (x 1000), RE4's list editor's default 10 (t_emlist.cpp)
constexpr float GuardRadius = 10000.0f;
// em29ObaHitCk: another bat within 200 mm (squared); the player's collision radius (Leon's atari m_radius2, player.cpp) + 100
constexpr float Apart2 = 40000.0f, PlayerAway = 300.0f;
// the bats killed in a room before the rest fly off
constexpr int Spent = 10;
constexpr int MostKin = 64;
}  // namespace

bool Bat::Ended() { return Move() != 0 || m_looped; }

float Bat::FloorUnder(World& world, const Vec3& at) const
{
    float floor;
    return world.FloorHeight(at, floor) ? floor : -100000.0f;
}

bool Bat::TenDead(World& world) const { return world.RoomCountOf(World::RoomCount::BatsDead) >= Spent; }

bool Bat::FriendAlive(World& world) const
{
    // em29FriendCk: none once ten have died; else whether any bat of the room (itself too) is alive
    if (TenDead(world))
        return false;
    if (hp > 0)
        return true;
    const Enemy* kin[MostKin];
    int count = world.Kin(*this, kin, MostKin);
    for (int i = 0; i < count; i++)
        if (kin[i]->hp > 0)
            return true;
    return false;
}

void Bat::Squeak(World& world, bool rushing)
{
    // em29CallSe: a flap through the room's slot 8 and a squeak through slot 9, each at most every few frames for the room
    Vec3 at = Now();
    if (rushing)
    {
        int flap = static_cast<int>(Rnd(world.Random()) % 2) + 4, squeak = static_cast<int>(Rnd(world.Random()) % 5) + 16;
        world.RoomSound(8, static_cast<int>(Rnd(world.Random()) % 3) + 4, flap, &at);
        world.RoomSound(9, static_cast<int>(Rnd(world.Random()) % 10) + 20, squeak, &at);
    }
    else
    {
        int flap = static_cast<int>(Rnd(world.Random()) & 7) + 6, squeak = static_cast<int>(Rnd(world.Random()) % 6) + 21;
        world.RoomSound(8, static_cast<int>(Rnd(world.Random()) & 3) | 4, flap, &at);
        world.RoomSound(9, static_cast<int>(Rnd(world.Random()) % 10) + 20, squeak, &at);
    }
}

void Bat::Look(World& world)
{
    // em29RouteCk, once in 4 frames (its set number's): the way to him (straight: RE4's route finding isn't here) and its
    // target: him, or its start once beyond its guard radius from it; within 60 cm of him (not rushing) it shies off for 45
    // frames, its target then a point away from him
    if (hp <= 0 || (m_frames & 3) != (m_setNumber & 3))
        return;
    Vec3 player = world.PlayerPlace(), at = Now();
    m_flags |= 1;
    m_routePlace = player;
    m_routeAng = Muku(player, facing, Pi);
    m_routeAngAbs = std::fabs(m_routeAng);
    m_targetPlace = m_routePlace;
    m_targetAng = m_routeAng;
    m_targetAngAbs = m_routeAngAbs;
    m_targetDist = m_toPlayer2;
    float sx = at[0] - m_startPlace[0], sz = at[2] - m_startPlace[2];
    if (sx * sx + sz * sz > GuardRadius * GuardRadius)
    {
        m_targetPlace = m_startPlace;
        m_targetAng = Muku(m_startPlace, facing, Pi);
        m_targetAngAbs = std::fabs(m_targetAng);
        m_targetDist = sx * sx + sz * sz;
    }
    if (!(m_flags & 0x10) && m_toPlayer2 < Shy2)
        m_escTimer = 45;
    m_flags &= ~0x10u;
    if (m_escTimer)
        m_targetPlace = Plus(at, Minus(at, player));
}

void Bat::SetSpeed(World& world, float rate)
{
    // em29SetSPeed: its speed eased toward the target speed by `rate`, moving it along its facing, kept 100 to 2500 over the floor
    for (int i = 0; i < 3; i++)
        m_speed[i] = m_speed[i] * (1.0f - rate) + m_targetSpeed[i] * rate;
    Vec3 v = Turned(m_speed, facing);
    for (int i = 0; i < 3; i++)
        m_travel[i] += v[i];
    Vec3 at = Now();
    float floor = FloorUnder(world, at);
    if (at[1] > floor + 2500.0f)
        m_travel[1] = floor + 2500.0f - place[1];
    if (at[1] < floor + 100.0f)
        m_travel[1] = floor + 100.0f - place[1];
}

void Bat::KeepApart(World& world)
{
    // em29ObaHitCk: out of every other living bat within 200 mm (to 0.9 of the distance + 20 from it), not under 0, then out of
    // the player's way (his collision radius + 100, flat) while within his height
    if (hp <= 0 || !m_inPlay)
        return;
    const Enemy* kin[MostKin];
    int count = world.Kin(*this, kin, MostKin);
    for (int i = 0; i < count; i++)
    {
        if (kin[i]->hp <= 0)
            continue;
        Vec3 d = Minus(Now(), kin[i]->place);
        float len = Length2(d);
        if (len > Apart2 || len <= 0.0f)
            continue;
        float l = std::sqrt(len);
        float to = l * 0.9f + 20.0f;
        Vec3 at = Plus(kin[i]->place, {d[0] / l * to, d[1] / l * to, d[2] / l * to});
        if (at[1] < 0.0f)
            at[1] = 0.0f;
        m_travel = Minus(at, place);
    }
    Vec3 player = world.PlayerPlace(), at = Now();
    if (at[1] > player[1] + 1600.0f || at[1] < player[1] - 200.0f)
        return;
    float dx = at[0] - player[0], dz = at[2] - player[2], len = dx * dx + dz * dz;
    if (len > PlayerAway * PlayerAway || len <= 0.0f)
        return;
    float l = std::sqrt(len);
    m_travel[0] = player[0] + dx / l * PlayerAway - place[0];
    m_travel[2] = player[2] + dz / l * PlayerAway - place[2];
}

void Bat::Start(World& world)
{
    // em29_R0_Init: 1000 hit points, its start kept (Die_Reset's), a random facing, then WaitLand (set 0) or WaitCeiling (set 1)
    if (m_started)
        return;
    m_started = true;
    hp = m_life = 1000;
    m_atkTimer = 180;
    m_startPlace = place;
    facing = Rand11(world.Random()) * Pi;
    m_startFacing = facing;
    SetMotion(world, MotionWait, NoSequence, 0, Plain);
    if (group == 1 && routine == 0 && step == 0)
        Set(set == 1 ? RWaitCeiling : RWaitLand);
}

void Bat::Step(World& world, Vec3& travel)
{
    Start(world);
    hp = m_life;
    m_frames++;
    m_travel = {};
    m_startY = place[1];
    Vec3 player = world.PlayerPlace();
    float dx = player[0] - place[0], dz = player[2] - place[2];
    m_toPlayer2 = dx * dx + dz * dz;
    // cEm29::move: its waits counted down, the frame's flags cleared, its look, the routine, kept apart
    if (m_escTimer)
        m_escTimer--;
    if (m_atkTimer)
        m_atkTimer--;
    m_flags &= ~0x6Fu;
    Look(world);
    switch (group)
    {
    case 1:
        switch (routine)
        {
        case RWaitLand: WaitLand(world); break;
        case RWaitCeiling: WaitCeiling(world); break;
        case RWalk: Walk(world); break;
        case RTurn: Turn(world); break;
        default: break;
        }
        break;
    case 2:
        m_flags |= 8;
        switch (routine)
        {
        case RDmAir: DmAir(world); break;
        case RDmCeiling: DmCeiling(world); break;
        case RDmLand: DmLand(world); break;
        case RDmRecovery: DmRecovery(world); break;
        default: break;
        }
        break;
    case 3:
        m_flags |= 8;
        switch (routine)
        {
        case RDieNormal: DieNormal(world); break;
        case RDieReset: DieReset(world); break;
        case RDieFadeOut: DieFadeOut(world); break;
        default: break;
        }
        break;
    default: break;
    }
    KeepApart(world);
    Vec3 at = Now();
    float floor;
    m_airborne = !world.FloorHeight(at, floor) || at[1] > floor + 1.0f;
    m_life = hp;
    travel = m_travel;
}

void Bat::Hit(World& world, const re4::Hit& hit)
{
    // em29DmCk: a handgun's, the knife's, the TMP's, a rifle's hit or a shotgun's from over 4 m takes 999 or 1000, the mine's
    // none, any other 9999; its blood while it lives, the hit's sound. Killed, it leaves the room's play, counts among the
    // room's dead bats; alive or dead, the reaction by where it was: Dm_Ceiling off the ceiling, Dm_Land on the ground, else
    // Dm_Air
    int damage;
    switch (hit.weapon)
    {
    case 0: case 1: case 2: case 3: case 4: case 9: case 0xA: case 0xB: case 0xC: case 0x10: case 0x11: case 0x14:
    case 0x15: case 0x1B: case 0x1D: case 0x26: case 0x27: case 0x28: case 0x2B:
        damage = static_cast<int>(Rnd(world.Random()) & 1) + 999;
        break;
    case 7: case 8: case 0x21:
        damage = m_toPlayer2 > Far2 ? static_cast<int>(Rnd(world.Random()) & 1) + 999 : 9999;
        break;
    case 0xE: damage = 0; break;
    default: damage = 9999; break;
    }
    Start(world);
    int where = (m_flags & 0x20) ? RDmLand : (m_flags & 0x40) ? RDmCeiling : RDmAir;
    hp = m_life -= damage;
    Vec3 at = place;
    world.Sound(8, SoundHit, &at);
    if (hp <= 0)
    {
        m_inPlay = false;
        world.AddRoomCount(World::RoomCount::BatsDead, 1);
    }
    SetIn(2, where);
}

void Bat::WaitLand(World& world)
{
    // on the ground: him within 5 m wakes it after up to a second, it flaps up 400 mm and flies (Walk); squeaking now and then
    m_flags |= 0x20;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionWait, NoSequence, 0, Looping, static_cast<int>(Rnd(world.Random()) % 20));
        m_timer = static_cast<int>(Rnd(world.Random()) % 30);
        step++;
        [[fallthrough]];
    case 1:
        Move();
        if (m_toPlayer2 < Wake2)
        {
            if (m_timer)
                m_timer--;
            else
                step++;
        }
        break;
    case 2:
        SetMotion(world, MotionLandUp, NoSequence, 0, Looping);
        step++;
        [[fallthrough]];
    case 3:
        if (Ended())
            step++;
        break;
    case 4:
        m_travel[1] += 400.0f;
        SetMotion(world, MotionFly, NoSequence, 0, Looping);
        Move();
        m_atkTimer = 180;
        Set(RWalk);
        m_speed = {0.0f, 80.0f, 100.0f};
        break;
    default: break;
    }
    Vec3 at = Now();
    world.RoomSound(9, static_cast<int>(Rnd(world.Random()) % 30) + 60, static_cast<int>(Rnd(world.Random()) % 6) + 21, &at);
}

void Bat::WaitCeiling(World& world)
{
    // hanging: him within 5 m wakes it after up to a second, it drops and flies (Walk)
    m_flags |= 0x40;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionCeiling, NoSequence, 0, Looping, static_cast<int>(Rnd(world.Random()) % 20));
        m_timer = static_cast<int>(Rnd(world.Random()) % 30);
        step++;
        [[fallthrough]];
    case 1:
        Move();
        if (m_toPlayer2 < Wake2)
        {
            if (m_timer)
                m_timer--;
            else
                step++;
        }
        break;
    case 2:
        SetMotion(world, MotionCeilingDrop, NoSequence, 0, Looping);
        step++;
        [[fallthrough]];
    case 3:
        if (Ended())
        {
            m_atkTimer = 180;
            Set(RWalk);
            m_speed = {0.0f, -50.0f, 100.0f};
        }
        break;
    default: break;
    }
    Vec3 at = Now();
    world.RoomSound(9, static_cast<int>(Rnd(world.Random()) % 30) + 60, static_cast<int>(Rnd(world.Random()) % 6) + 21, &at);
}

void Bat::Walk(World& world)
{
    // flying toward its target for 10 to 20 beats (low over the floor, it climbs), half the time shying off at the start; turned
    // more than a quarter round from it, Turn; ten dead in the room, it flies off and fades (Die_FadeOut)
    switch (step)
    {
    case 0:
    {
        SetMotion(world, (Rnd(world.Random()) & 1) ? MotionWalk : MotionFly, NoSequence, 0, Looping);
        m_targetSpeed = {0.0f, Rand11(world.Random()) * 100.0f, 0.0f};
        if (Now()[1] < FloorUnder(world, Now()) + 500.0f)
            m_targetSpeed[1] = Rand01(world.Random()) * 50.0f + 50.0f;
        m_targetSpeed[2] = Rand11(world.Random()) * 30.0f + 120.0f;
        if (!(Rnd(world.Random()) & 1))
            m_escTimer = 15;
        m_timer = static_cast<int>(Rnd(world.Random()) & 0xA) + 10;
        step++;
        [[fallthrough]];
    }
    case 1:
        facing = Limit(facing + Muku(m_targetPlace, facing, Pi / 32.0f));
        SetSpeed(world, 0.1f);
        Move();
        if (TenDead(world))
        {
            hp = 0;
            SetIn(3, RDieFadeOut);
        }
        else if (m_timer == 0)
            Set(RWalk);
        else
        {
            m_timer--;
            if (m_targetAngAbs > HalfPi)
                Set(RTurn);
        }
        break;
    default: break;
    }
    Squeak(world, false);
}

void Bat::Turn(World& world)
{
    // banking round toward its target (right, left, or about for over two thirds of a half turn), then Walk
    switch (step)
    {
    case 0:
    {
        int turn = m_targetAngAbs > 2.0943952f ? MotionTurnBack : m_targetAng < 0.0f ? MotionTurnLeft : MotionTurnRight;
        SetMotion(world, turn, NoSequence, 0, Plain);
        m_targetSpeed = {0.0f, Rand11(world.Random()) * 100.0f, 0.0f};
        if (Now()[1] < FloorUnder(world, Now()) + 500.0f)
            m_targetSpeed[1] = Rand01(world.Random()) * 50.0f + 50.0f;
        m_targetSpeed[2] = Rand11(world.Random()) * 40.0f + 80.0f;
        step++;
        [[fallthrough]];
    }
    case 1:
        SetSpeed(world, 0.5f);
        if (Ended())
            Set(RWalk);
        if (TenDead(world))
        {
            hp = 0;
            SetIn(3, RDieFadeOut);
        }
        break;
    default: break;
    }
    Squeak(world, false);
}

bool Bat::Fall(World& world, bool spin)
{
    // falling by its own weight (spinning), stopped by the floor between where it was and where it got to (SatMgr.hitCheck down
    // that line: a floor at its height too, as when it lies on one; FloorHeight finds the highest at most 600 over its point)
    if (spin)
        facing = Limit(facing + m_dmRot);
    m_speed[1] -= m_gravity;
    for (int i = 0; i < 3; i++)
        m_travel[i] += m_speed[i];
    Vec3 at = Now();
    float floor, top = m_startY + 1.0f;
    if (world.FloorHeight({at[0], top - 600.0f, at[2]}, floor) && floor >= at[1] && floor <= top)
    {
        m_travel[1] = floor - place[1];
        return true;
    }
    return false;
}

void Bat::DmAir(World& world)
{
    // shot in flight: the fall (mirrored half the time), its spin once the first motion is over; down on the floor its landing,
    // then dead (Die_Normal) or up again (Dm_Recovery)
    std::uint32_t flags = sub ? MirroredPlain : Plain;
    switch (step)
    {
    case 0:
        sub = static_cast<int>(Rnd(world.Random()) & 1);
        flags = sub ? MirroredPlain : Plain;
        SetMotion(world, MotionDmAir, NoSequence, 3, flags);
        m_gravity = Rand01(world.Random()) * 10.0f + 3.0f;
        m_speed = {};
        step++;
        [[fallthrough]];
    case 1:
        if (Fall(world, false))
        {
            Move();
            step = 4;
        }
        else if (Ended())
            step++;
        break;
    case 2:
        SetMotion(world, MotionSpin, NoSequence, 3, flags);
        m_dmRot = Rand01(world.Random()) * 0.31415927f + 0.31415927f;
        if (Rnd(world.Random()) & 1)
            m_dmRot = -m_dmRot;
        step++;
        [[fallthrough]];
    case 3:
        if (Fall(world, true))
            step = 4;
        Move();
        break;
    case 4:
        SetMotion(world, MotionDown, NoSequence, 3, flags);
        if (m_inPlay)
        {
            Vec3 at = Now();
            world.Sound(8, SoundDown, &at);
        }
        step++;
        [[fallthrough]];
    case 5:
        if (Ended())
        {
            if (hp <= 0)
                SetIn(3, RDieNormal);
            else
                SetIn(2, RDmRecovery);
        }
        break;
    default: break;
    }
}

void Bat::DmCeiling(World& world)
{
    // shot off the ceiling: the spinning fall to the floor, its landing, then dead or up again
    std::uint32_t flags = sub ? MirroredPlain : Plain;
    switch (step)
    {
    case 0:
        sub = static_cast<int>(Rnd(world.Random()) & 1);
        flags = sub ? MirroredPlain : Plain;
        m_speed = {};
        SetMotion(world, MotionSpin, NoSequence, 3, flags);
        m_gravity = Rand01(world.Random()) * 10.0f + 3.0f;
        m_dmRot = Rand01(world.Random()) * 0.31415927f + 0.31415927f;
        if (Rnd(world.Random()) & 1)
            m_dmRot = -m_dmRot;
        step++;
        [[fallthrough]];
    case 1:
        if (Fall(world, true))
        {
            Move();
            step++;
        }
        else
            Move();
        break;
    case 2:
        SetMotion(world, MotionDown, NoSequence, 3, flags);
        if (m_inPlay)
        {
            Vec3 at = Now();
            world.Sound(8, SoundDown, &at);
        }
        step++;
        [[fallthrough]];
    case 3:
        if (Ended())
        {
            if (hp <= 0)
                SetIn(3, RDieNormal);
            else
                SetIn(2, RDmRecovery);
        }
        break;
    default: break;
    }
}

void Bat::DmLand(World& world)
{
    // shot on the ground: the flinch, then dead or up again
    switch (step)
    {
    case 0:
        SetMotion(world, MotionDmLand, NoSequence, 3, Plain);
        step++;
        [[fallthrough]];
    case 1:
        if (Ended())
        {
            if (hp <= 0)
                SetIn(3, RDieNormal);
            else
                SetIn(2, RDmRecovery);
        }
        break;
    default: break;
    }
}

void Bat::DmRecovery(World& world)
{
    // getting up, then waiting on the ground again (WaitLand)
    switch (step)
    {
    case 0:
        SetMotion(world, MotionRecovery, NoSequence, 3, Plain);
        step++;
        [[fallthrough]];
    case 1:
        if (Ended())
            Set(RWaitLand);
        break;
    default: break;
    }
}

void Bat::DieNormal(World& world)
{
    // dead: lying a second or two, then fading out; while another bat lives (and no blast killed it), it comes back (Die_Reset)
    switch (step)
    {
    case 0:
        m_timer = static_cast<int>(Rnd(world.Random()) % 30) + 30;
        step++;
        [[fallthrough]];
    case 1:
        if (m_timer)
            m_timer--;
        else
        {
            m_visible -= 0.02f;
            if (m_visible < 0.0f)
            {
                m_visible = 0.0f;
                m_inPlay = false;
                if (FriendAlive(world) && !(m_flags & 0x80))
                    SetIn(3, RDieReset);
                else
                    step++;
            }
        }
        break;
    default: break;
    }
}

void Bat::DieReset(World& world)
{
    // back at its start with 1000 hit points, fading in, then flying (Walk)
    switch (step)
    {
    case 0:
        m_travel = Minus(m_startPlace, place);
        facing = m_startFacing;
        SetMotion(world, MotionFly, NoSequence, 0, Plain);
        Move();
        hp = 1000;
        m_visible = 0.0f;
        m_inPlay = true;
        step++;
        [[fallthrough]];
    case 1:
        m_visible += 0.1f;
        if (m_visible > 1.0f)
        {
            m_visible = 1.0f;
            m_speed = {};
            m_targetSpeed = {};
            Set(RWalk);
        }
        break;
    default: break;
    }
}

void Bat::DieFadeOut(World& world)
{
    // the room's bats spent: flying off and fading away for good
    switch (step)
    {
    case 0:
        SetMotion(world, MotionFly, NoSequence, 0, Looping);
        m_targetSpeed = {0.0f, Rand11(world.Random()) * 100.0f, Rand11(world.Random()) * 25.0f + 75.0f};
        if (Now()[1] < 1600.0f)
            m_targetSpeed[1] = Rand01(world.Random()) * 50.0f + 50.0f;
        m_escTimer = 100;
        m_timer = static_cast<int>(Rnd(world.Random()) & 0xA) + 10;
        hp = 0;
        step++;
        [[fallthrough]];
    case 1:
        facing = Limit(facing + Muku(m_targetPlace, facing, Pi / 32.0f));
        SetSpeed(world, 0.1f);
        Move();
        m_visible -= 0.1f;
        if (m_visible < 0.0f)
        {
            m_visible = 0.0f;
            m_inPlay = false;
            step++;
        }
        break;
    default: break;
    }
}
}  // namespace re4
