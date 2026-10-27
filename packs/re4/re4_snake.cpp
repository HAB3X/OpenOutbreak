// Resident Evil 4's snake (re4_snake.h)
#include "re4_snake.h"

#include <cmath>

namespace re4
{
namespace
{
// em24's archive (the decomp's arc/em24.h numbers, as the pack's motions are named)
constexpr int MotionFree[2] = {0x07, 0x08}, MotionPause[2] = {0x09, 0x0A};
constexpr int MotionCoiled = 0x0F, MotionSpring = 0x11, MotionDie = 0x13, MotionInBox = 0x17;
constexpr int SeqSpring = 0x18;
// its sounds (block 8, em24.snd): the spring's, a hit's, the death's
constexpr int SoundSpring = 4, SoundHit = 8, SoundGone = 0xF;
// em24_atk_tbl[0]: the bite's sphere, its power (its flag 4: LifeDownSet2 leaves him 1)
constexpr float BiteRadius = 500.0f;
constexpr int BitePower = 100;
constexpr int Head = 5;     // its head's part (getPartsPtr(5))
}  // namespace

Vec3 Snake::PartPlace(int bone) const
{
    const Mat4& m = pose[static_cast<size_t>(bone)];
    return Plus(place, Turned({m[0][3] * m_scale, m[1][3] * m_scale, m[2][3] * m_scale}, facing));
}

void Snake::Start(World& world)
{
    // em24_R0_Init: its size, then coiled, in its box (set 0) or free
    if (m_started)
        return;
    m_started = true;
    m_life = hp;
    m_scale = static_cast<float>(Rnd(world.Random())) * 0.15f * (1.0f / 256.0f) + 1.1f;
    SetMotion(world, MotionCoiled, NoSequence, 0, Looping);
    Move();
    if (group == 1 && routine == 0 && step == 0)
        Set(set == 0 ? RBoxWait : RFree);
}

void Snake::Bite(World& world)
{
    // em24AtkCk: its head's way since the frame before against him, once a spring; 100 off his life, never the last of it
    if (m_bit || !m_headKnown)
        return;
    if (world.PlayerLife() <= 0 || !PlayerInSweep(m_headLast, m_head, BiteRadius, world.PlayerPlace()))
        return;
    m_bit = true;
    LifeDown(world, BitePower, true);
}

void Snake::Step(World& world, Vec3& travel)
{
    Start(world);
    hp = m_life;
    m_travel = {};
    // its head as last posed (part 5's world, and the frame before's world_old)
    if (pose.size() > static_cast<size_t>(Head))
    {
        m_headLast = m_headKnown ? m_head : PartPlace(Head);
        m_head = PartPlace(Head);
        m_headKnown = true;
    }
    // cEm24::move's HoseiCnt: it moved under half of what it meant to last frame
    float wanted = std::hypot(m_travelLast[0], m_travelLast[2]);
    float moved = std::hypot(place[0] - m_placeLast[0], place[2] - m_placeLast[2]);
    if (wanted > 0.0f && moved < wanted * 0.5f)
        m_held++;
    else
        m_held = 0;
    m_placeLast = place;
    m_inBox = false;
    if (group == 3)
        Die(world);
    else if (routine == RBoxWait)
        BoxWait(world);
    else
        Free(world);
    m_life = hp;
    travel = m_travelLast = m_travel;
}

void Snake::Hit(World& world, const re4::Hit& hit)
{
    // em24DmCk: the mine's, the flash's and 0x14, 0x16 and 0x2A do nothing; any other hit kills it (its sound, then dying)
    Start(world);
    hp = m_life;
    if (hp <= 0 || m_noHits)
        return;
    int w = hit.weapon;
    if (w == 0x14 || w == 0x16 || w == 0x17 || w == 0x2A || w == 0xE)
        return;
    Vec3 at = place;
    world.Sound(8, SoundHit, &at);
    hp = m_life = 0;
    group = 3;
    routine = 0;
    step = 0;
    sub = 0;
}

void Snake::BoxWait(World& world)
{
    // in its box (off the floor's hold), facing the player, no hits until its box is opened; then 45 frames, and the spring:
    // its sound, moved by its speed (200 forward, falling) on the motion's moving keys, its head biting on its biting keys,
    // until it lands and its motion is over, free
    m_inBox = true;
    switch (step)
    {
    case 0:
        SetMotion(world, MotionInBox, NoSequence, 0, Looping);
        m_timer = 45;
        step++;
        [[fallthrough]];
    case 1:
        facing = Limit(facing + Muku(world.PlayerPlace(), facing, Pi));
        Move();
        m_noHits = !(flag & 1);
        if (m_noHits)
            break;
        if (m_timer)
            m_timer--;
        else
            step++;
        break;
    case 2:
    {
        SetMotion(world, MotionSpring, SeqSpring, 3, Plain);
        m_speed = {0.0f, -100.0f, 200.0f};
        m_motionEnded = 0;
        m_bit = false;
        Vec3 at = place;
        world.Sound(8, SoundSpring, &at);
        step++;
        [[fallthrough]];
    }
    case 3:
        m_noHits = true;
        if (motion.keyOld.free & 1)
            Bite(world);
        if (!(motion.keyOld.free & 0x80))
        {
            Vec3 v = Turned({m_speed[0] * m_scale, m_speed[1] * m_scale, m_speed[2] * m_scale}, facing);
            for (int i = 0; i < 3; i++)
                m_travel[i] += v[i];
            m_speed[1] -= 20.0f;
            Vec3 at = Now();
            float floor;
            if (world.FloorHeight(at, floor) && at[1] < floor)
            {
                m_travel[1] = floor - place[1];
                m_speed[1] = 0.0f;
                if (Move() || m_looped)
                    m_motionEnded = 1;
                if (m_motionEnded)
                {
                    m_noHits = false;
                    Set(RFree);
                    break;
                }
            }
        }
        if (Move() || m_looped)
            m_motionEnded = 1;
        break;
    default: break;
    }
}

void Snake::Free(World& world)
{
    // slithering about away from the player (a quarter turn either side of away, a new heading every half second or so),
    // pausing when it has been held back
    m_noHits = false;
    switch (step)
    {
    case 0:
    {
        SetMotion(world, MotionFree[Rnd(world.Random()) & 1], NoSequence, 3, Looping);
        m_motionEnded = static_cast<int>(Rnd(world.Random()) % 3);
        Vec3 player = world.PlayerPlace();
        m_targetDir = Limit(std::atan2(place[0] - player[0], place[2] - player[2]) + Rand11(world.Random()) * HalfPi);
        m_timer = static_cast<int>(Rnd(world.Random()) % 3) + 3;
        m_timer2 = static_cast<int>(Rnd(world.Random()) % 30) + 30;
        m_held = 0;
        step++;
        [[fallthrough]];
    }
    case 1:
        if (m_timer2)
            m_timer2--;
        else
        {
            m_timer2 = static_cast<int>(Rnd(world.Random()) % 15) + 15;
            m_targetDir = Limit(m_targetDir + Rand11(world.Random()) * (Pi / 4.0f));
        }
        facing = Limit(facing + Muku2(facing, m_targetDir, Pi / 128.0f));
        if ((Move() || m_looped) && m_held > 1)
            step++;
        break;
    case 2:
        SetMotion(world, MotionPause[Rnd(world.Random()) & 1], NoSequence, 3, Plain);
        step++;
        [[fallthrough]];
    case 3:
        if (Move())
            step = 0;
        break;
    default: break;
    }
}

void Snake::Die(World& world)
{
    // em24_R0_Die (its steps in r_no_1): the death motion, its sound, then sinking 2 mm a frame and fading away for good
    m_noHits = true;
    switch (routine)
    {
    case 0:
        SetMotion(world, MotionDie, NoSequence, 3, Plain);
        routine++;
        [[fallthrough]];
    case 1:
        if (Move())
            routine++;
        break;
    case 2:
    {
        m_timer = 60;
        Vec3 at = place;
        world.Sound(8, SoundGone, &at);
        routine++;
        [[fallthrough]];
    }
    case 3:
        m_travel[1] -= 2.0f;
        if (m_timer)
        {
            m_visible -= 0.05f;
            if (m_visible < 0.0f)
            {
                m_visible = 0.0f;
                routine++;
                break;
            }
        }
        Move();
        break;
    default: break;
    }
}
}  // namespace re4
