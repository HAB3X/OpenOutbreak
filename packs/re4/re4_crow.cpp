// Resident Evil 4's crow (re4_crow.h)
#include "re4_crow.h"

#include "re4_math.h"

#include <cmath>

namespace re4
{
namespace
{
// em23's archive (the decomp's arc/em23.h numbers, as the pack's motions are named)
constexpr int MotionWait[4] = {0x09, 0x0A, 0x0B, 0x0C}, SeqWait[4] = {NoSequence, NoSequence, 0x1C, 0x1D};
constexpr int MotionGlide = 0x0D, MotionTakeoff = 0x0E, MotionDieNormal = 0x14, MotionDmAirUp = 0x15, MotionDmAir = 0x16,
              MotionTurn = 0x17;
constexpr int SeqGlide = 0x23, SeqTakeoff = 0x24, SeqDmAir = 0x2A;
// Turn's glides by its sub-routine (r_no_3): 0 the straight one, 1-5 the banking ones
constexpr int SeqTurn[6] = {SeqGlide, 0x22, 0x21, 0x20, 0x1F, 0x1E};
// its sounds (block 8, em23.snd): the wing beat, the take-off's flap (through the room's ctrl11 slot 0xB, at most every 10
// frames), the landing after a fall, the death cry, a hit's
constexpr int SoundWing = 0xB, SoundFlap = 10, SoundDown = 9, SoundDie = 8, SoundHit = 0xF;
constexpr int FlapSlot = 0xB, FlapWait = 10;
// EM23_PL_NEAR's distances, squared: 5 m (and 2.5 m, ToCorpse's and Eat's, not ported)
constexpr float Near5m = 25000000.0f, Far10m = 100000000.0f;
// em23DmCk's "near" shotgun hit: within 6 m, squared
constexpr float SixMetres2 = 36000000.0f;
}  // namespace

bool Crow::Ended() { return Move() != 0 || m_looped; }

bool Crow::PlayerNear(World& world, float near2) const { return m_toPlayer2 < near2 || (world.PlayerFired() && m_toPlayer2 < Far10m); }

void Crow::WaitMotion(World& world)
{
    int which = static_cast<int>(Rnd(world.Random()) & 3);
    SetMotion(world, MotionWait[which], SeqWait[which], 5, Looping);
}

void Crow::TakeoffMotion(World& world) { SetMotion(world, MotionTakeoff, SeqTakeoff + static_cast<int>(m_setNumber % 5), 5, Plain); }

void Crow::TakeoffStart(World& world)
{
    TakeoffMotion(world);
    m_speed = {};
    m_stateTimer = static_cast<int>(Rnd(world.Random()) % 300) + 150;
    m_targetAng = Limit(facing + Rand11(world.Random()) * HalfPi);
    m_timer = 7;
}

bool Crow::AddSpeedAir(World& world, float ang)
{
    // its speed turned by `ang` moves it; coming down, the floor between its height last frame + 500 and where it got to stops
    // it (SatMgr.hitCheck down that line), its fall halved
    Vec3 v = Turned(m_speed, ang);
    for (int i = 0; i < 3; i++)
        m_travel[i] += v[i];
    if (v[1] >= 0.0f)
        return false;
    Vec3 at = Plus(place, m_travel);
    float top = m_startY + 500.0f, floor;
    // FloorHeight: the highest floor at most 600 over its point, so asked from 600 under the line's top
    if (world.FloorHeight({at[0], top - 600.0f, at[2]}, floor) && floor > at[1])
    {
        m_travel[1] = floor - place[1];
        m_speed[1] *= 0.5f;
        return true;
    }
    if (at[1] < -100000.0f)
    {
        m_travel[1] = -100000.0f - place[1];
        return true;
    }
    return false;
}

void Crow::FlyMove(World& world)
{
    // em23FlyMove: faster forward up to 150, climbing up to 50 under its height over the player and levelling off over it
    m_speed[2] = std::fmin(m_speed[2] + 10.0f, 150.0f);
    if (place[1] < world.PlayerPlace()[1] + m_flyHeight)
        m_speed[1] = std::fmin(m_speed[1] + 10.0f, 50.0f);
    else
        m_speed[1] = std::fmax(m_speed[1] - 10.0f, 0.0f);
    AddSpeedAir(world, facing);
}

void Crow::Step(World& world, Vec3& travel)
{
    m_travel = {};
    m_startY = place[1];
    Vec3 player = world.PlayerPlace();
    float dx = player[0] - place[0], dz = player[2] - place[2];
    m_toPlayer2 = dx * dx + dz * dz;
    if (m_started)
        hp = m_life;
    else
    {
        // em23_R0_Init: its height over the player by its set number, the folded wings, the start by its placement's set: 1 the
        // crow on the ground of room 20A (R20ALanding), else Wait
        m_started = true;
        m_flyHeight = static_cast<float>(m_setNumber % 5) * 1000.0f + 8000.0f;
        m_scale = Rand11(world.Random()) * 0.1f + 1.0f;
        m_stateTimer = static_cast<int>(Rnd(world.Random()) % 300) + 150;
        SetWing(1);
        SetMotion(world, MotionWait[0], NoSequence, 0, Looping);
        if (group == 1 && routine == 0 && step == 0)
            Set(set == 1 ? RR20ALanding : RWait);
    }
    if (m_moveTimer)
        m_moveTimer--;
    if (m_stateTimer)
        m_stateTimer--;
    switch (group)
    {
    case 1:
        switch (routine)
        {
        case RR20ALanding: R20ALanding(world); break;
        case RWait: Wait(world); break;
        case RTakeoff: Takeoff(world); break;
        case RTurn: Turn(world); break;
        default: break;
        }
        break;
    case 2: DmAir(world); break;
    case 3: DieNormal(world); break;
    default: break;
    }
    // moved over the floor this frame: moveTimer (10 frames)
    if (m_travel[0] != 0.0f || m_travel[2] != 0.0f)
        m_moveTimer = 10;
    // its wing beat's key: the sound while it is within 3 m over him
    if ((motion.keyOld.free & 0x80) && place[1] + m_travel[1] - player[1] < 3000.0f)
        world.Sound(8, SoundWing, &place);
    // off the floor: the game leaves its height as it is
    Vec3 at = Plus(place, m_travel);
    float floor;
    m_airborne = !world.FloorHeight(at, floor) || at[1] > floor + 1.0f;
    m_life = hp;
    travel = m_travel;
}

void Crow::Hit(World& world, const re4::Hit& hit)
{
    // em23DmCk: a handgun's, the knife's, the TMP's hit or a shotgun's from over 6 m takes 900 to 1099, the mine's none, any
    // other 9999; blood, its cry, then shot down (Dm_Air), wherever it was
    if (m_started)
        hp = m_life;
    if (m_noHits || hp <= 0)
        return;
    int damage;
    switch (hit.weapon)
    {
    case 0:
    case 2:
    case 0xB:
    case 0x10: damage = static_cast<int>(Rnd(world.Random()) % 200) + 900; break;
    case 7:
    case 8:
    case 0x21: damage = hit.distance2 < SixMetres2 ? 9999 : static_cast<int>(Rnd(world.Random()) % 200) + 900; break;
    case 0xE: damage = 0; break;
    default: damage = 9999; break;
    }
    hp -= damage;
    m_life = hp;
    world.Sound(8, SoundHit, &place);
    SetIn(2, RDmAir);
}

void Crow::R20ALanding(World& world)
{
    // the crow of room 20A: on the ground with 1 hit point until the player comes within 5 m, then the take-off and the glide up
    // to its height, and Turn
    switch (step)
    {
    case 0:
        WaitMotion(world);
        hp = 1;
        SetWing(1);
        step++;
        [[fallthrough]];
    case 1:
        if (Ended())
            step = 0;
        if (PlayerNear(world, Near5m))
            step++;
        break;
    case 2:
        TakeoffStart(world);
        step++;
        [[fallthrough]];
    case 3:
        if (motion.keyOld.free & 1)
        {
            SetWing(0);
            world.RoomSound(FlapSlot, FlapWait, SoundFlap, &place);
        }
        if (Ended())
        {
            step++;
            m_speed = {0.0f, 20.0f, 30.0f};
        }
        break;
    case 4:
        SetMotion(world, MotionGlide, SeqGlide, 5, Looping);
        m_noHits = true;     // atari off
        m_timer = 20;
        step++;
        [[fallthrough]];
    case 5:
        if (Ended())
        {
            if (m_timer)
                m_timer--;
            else
            {
                m_noHits = false;
                Set(RTurn);
            }
        }
        break;
    default: break;
    }
    if (step > 3)
        FlyMove(world);
}

void Crow::Wait(World& world)
{
    // pecking about on the ground until the player comes within 5 m, then Takeoff
    switch (step)
    {
    case 0:
        WaitMotion(world);
        SetWing(1);
        step++;
        [[fallthrough]];
    case 1:
        if (Ended())
            step = 0;
        if (PlayerNear(world, Near5m))
            Set(RTakeoff);
        break;
    default: break;
    }
}

void Crow::Takeoff(World& world)
{
    // the take-off's flap turning to a heading up to a quarter turn either side, its wings spread on the flap, then Turn
    switch (step)
    {
    case 0:
        TakeoffStart(world);
        step++;
        [[fallthrough]];
    case 1:
        facing = Limit(facing + Muku2(facing, m_targetAng, Pi / 16.0f));
        if (motion.keyOld.free & 1)
        {
            SetWing(0);
            world.RoomSound(FlapSlot, FlapWait, SoundFlap, &place);
        }
        if (Ended())
        {
            Set(RTurn);
            m_speed = {0.0f, 20.0f, 30.0f};
        }
        break;
    default: break;
    }
}

void Crow::Turn(World& world)
{
    // circling over the player at its height: a glide (each in turn, ending on the steepest bank), turning toward him (a
    // degree, or 0.7 of one, a frame, by its turn direction, which flips every 2 to 4 seconds; 5.6 degrees while it moves)
    switch (step)
    {
    case 0:
        if (sub < 6)
            SetMotion(world, MotionGlide, SeqTurn[sub], 5, Looping);
        else if (Rnd(world.Random()) & 1)
            SetMotion(world, MotionTurn, NoSequence, 5, Looping);
        else
            SetMotion(world, MotionGlide, SeqTurn[5], 5, Looping);
        m_timer = 5;
        m_turnTimer = static_cast<int>(Rnd(world.Random()) % 120) + 120;
        m_turnDir = static_cast<int>(Rnd(world.Random()) & 1);
        step++;
        [[fallthrough]];
    case 1:
    {
        if (m_turnTimer && --m_turnTimer == 0)
        {
            m_turnDir ^= 1;
            m_turnTimer = static_cast<int>(Rnd(world.Random()) % 120) + 120;
        }
        float turn = m_turnDir ? Pi / 256.0f : 0.017453292f;
        if (m_moveTimer)
            turn = Pi / 32.0f;
        facing = Limit(facing + Muku(world.PlayerPlace(), facing, turn));
        if (Ended())
        {
            if (m_timer)
                m_timer--;
            else
            {
                sub = sub + 1 > 5 ? 5 : sub + 1;
                step = 0;
            }
        }
        break;
    }
    default: break;
    }
    FlyMove(world);
}

void Crow::DmAir(World& world)
{
    // shot: tumbling down spinning (no more hits) until it comes down on the floor, its cry; dead, Die_Normal, else it flaps
    // up (its spin slowing) and takes off again
    switch (step)
    {
    case 0:
        m_noHits = true;
        SetMotion(world, MotionDmAir, SeqDmAir, 5, Looping);
        m_dmRotSpeed = (Rnd(world.Random()) & 1) ? Pi / 20.0f : -Pi / 20.0f;
        m_dmAng = facing;
        m_targetAng = place[1];
        step++;
        [[fallthrough]];
    case 1:
        facing = Limit(facing + m_dmRotSpeed);
        m_speed[1] -= 10.0f;
        m_speed[2] *= 0.95f;
        if (AddSpeedAir(world, m_dmAng) && place[1] + m_travel[1] >= m_targetAng - 10.0f)
        {
            world.Sound(8, SoundDown, &place);
            if (hp > 0)
                step++;
            else
            {
                SetIn(3, RDieNormal);
                break;
            }
        }
        else
        {
            m_targetAng = place[1] + m_travel[1];
            Move();
        }
        break;
    case 2:
        SetMotion(world, MotionDmAirUp, NoSequence, 5, Looping);
        m_speed[1] = 0.0f;
        m_noHits = false;
        step++;
        [[fallthrough]];
    case 3:
        m_dmRotSpeed *= 0.9f;
        facing = Limit(facing + m_dmRotSpeed);
        m_speed[2] *= 0.85f;
        AddSpeedAir(world, m_dmAng);
        if (Ended())
            Set(RTakeoff);
        break;
    default: break;
    }
    SetWing(0);
}

void Crow::DieNormal(World& world)
{
    // its death: the motion, its cry, then left lying
    switch (step)
    {
    case 0:
        SetMotion(world, MotionDieNormal, NoSequence, 5, Plain);
        m_noHits = true;
        world.Sound(8, SoundDie, &place);
        step++;
        [[fallthrough]];
    case 1:
        if (Ended())
            step++;
        break;
    default: break;
    }
    SetWing(0);
}
}  // namespace re4
