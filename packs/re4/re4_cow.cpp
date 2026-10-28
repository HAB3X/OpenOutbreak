// Resident Evil 4's cow (re4_cow.h)
#include "re4_cow.h"

#include <algorithm>
#include <cmath>

namespace re4
{
namespace
{
// em26's archive (the decomp's arc/em26.h numbers, as the pack's motions are named)
constexpr int MotionChew = 0x08, MotionLow = 0x09, MotionFlinchBody = 0x0A, MotionFlinchHead = 0x0B, MotionFlinchTail = 0x0C,
              MotionDie = 0x0D, MotionButtLeft = 0x0E, MotionButtRight = 0x0F, MotionFlinchHead2 = 0x10;
constexpr int SeqDie[5] = {0x11, 0x12, 0x13, 0x14, 0x15}, SeqButtLeft = 0x16, SeqButtRight = 0x17;
// em26.snd: its low, its breath, its pain, a hit
constexpr int SoundLow = 4, SoundBreath = 6, SoundPain = 8, SoundHit = 0xA;
constexpr int Head = 4;                  // its head's part (getPartsPtr(4)): the butt's
constexpr float ButtRadius = 600.0f;     // em26_atk_info
constexpr int ButtPower = 0x12C;
}  // namespace

Vec3 Cow::PartPlace(int bone) const
{
    if (pose.size() <= static_cast<size_t>(bone))
        return place;
    const Mat4& m = pose[static_cast<size_t>(bone)];
    return Plus(place, Turned({m[0][3], m[1][3], m[2][3]}, facing));
}

void Cow::Breath(World& world)
{
    if (m_breath)
        m_breath--;
    else
    {
        m_breath = static_cast<int>(Rnd(world.Random()) % 60) + 30;
        world.StopSound(m_voice);
        m_voice = world.Sound(8, SoundBreath, &place);
    }
}

void Cow::Step(World& world, Vec3& travel)
{
    m_travel = {};
    if (!m_started)
    {
        // em26_R0_Init: half the herd mirrored, its breath's wait, chewing
        m_started = true;
        m_life = hp;
        m_mirrored = Rnd(world.Random()) & 1;
        m_breath = static_cast<int>(Rnd(world.Random()) % 60) + 30;
        SetIn(1, RWait);
        SetMotion(world, MotionChew, NoSequence, 0, Flags(Plain));
        Move();
    }
    else
        hp = m_life;
    m_headLast = m_headKnown ? m_head : PartPlace(Head);
    m_head = PartPlace(Head);
    m_headKnown = pose.size() > static_cast<size_t>(Head);
    if (group == 1)
    {
        if (routine == RAttack)
            Attack(world);
        else
            Wait(world);
    }
    else if (group == 2)
        Small(world);
    else
        Die(world);
    m_life = hp;
    travel = m_travel;
}

void Cow::Hit(World& world, const re4::Hit& hit)
{
    // em26DmCk: some weapons nothing; else its damage (the game's), its sound; dead: Die_Normal; a hit on its head or its tail, or
    // one in five: the flinch
    if (!m_started || group == 3)
    {
        hp = m_life;
        return;
    }
    const int w = hit.weapon;
    if (w == 0x14 || w == 0x16 || w == 0x17 || w == 0x2A || w == 0xE)
    {
        hp = m_life;
        return;
    }
    const int damage = std::max(m_life - hp, 0);
    m_damageTotal += damage;
    m_life = hp;
    m_hitPart = hit.part;
    world.Sound(8, SoundHit, &place);
    if (hp <= 0)
        SetIn(3, RDie);
    else if (hit.part == 5 || hit.part == 0x18 || Rnd(world.Random()) % 5 == 0)
        SetIn(2, RSmall);
}

void Cow::Wait(World& world)
{
    // Wait: chewing (a loop; its breath), one time in four at a loop's end a low (its voice); once it has taken over 500 and he
    // stands within 1 m of its head, level with it: the butt
    switch (step)
    {
    case 0:
        SetMotion(world, MotionChew, NoSequence, 0, Flags(Looping));
        step++;
        [[fallthrough]];
    case 1:
        Move();
        if (m_looped && (Rnd(world.Random()) & 3) == 0)
            step++;
        else
        {
            Breath(world);
            break;
        }
        [[fallthrough]];
    case 2:
        SetMotion(world, MotionLow, NoSequence, 0, Flags(Plain));
        world.StopSound(m_voice);
        m_voice = world.Sound(8, SoundLow, &place);
        step = 3;
        break;
    case 3:
        if (Move())
            step = 0;
        break;
    }
    if (m_damageTotal > 500)
    {
        const Vec3 player = world.PlayerPlace();
        float dx = m_head[0] - player[0], dz = m_head[2] - player[2];
        if (dx * dx + dz * dz < 1000000.0f && std::fabs(place[1] - player[1]) < 500.0f)
            SetIn(1, RAttack);
    }
}

void Cow::Attack(World& world)
{
    // Atk: the butt to his side, its head's sweep on him on its keys (once), then Wait (what it took is never forgotten: it
    // butts again whenever he is beside its head)
    switch (step)
    {
    case 0:
        if (Muku(world.PlayerPlace(), facing, Pi) < 0.0f)
            SetMotion(world, MotionButtLeft, SeqButtLeft, 0, Flags(Plain));
        else
            SetMotion(world, MotionButtRight, SeqButtRight, 0, Flags(Plain));
        m_hitPlayer = false;
        step++;
        [[fallthrough]];
    case 1:
        if ((motion.keyOld.free & 1) && !m_hitPlayer && m_headKnown && world.PlayerLife() > 0 && !world.PlayerHurtNow() &&
            PlayerInSweep(m_headLast, m_head, ButtRadius, world.PlayerPlace()))
        {
            m_hitPlayer = true;
            LifeDown(world, ButtPower, true);
        }
        if (Move())
            SetIn(1, RWait);
        break;
    }
}

void Cow::Small(World& world)
{
    // Dm_Small: its pain voice, the flinch by where it was hit (its head one of two, its tail, its body), then Wait
    switch (step)
    {
    case 0:
    {
        world.StopSound(m_voice);
        m_voice = world.Sound(8, SoundPain, &place);
        int number = m_hitPart == 5 ? ((Rnd(world.Random()) & 1) ? MotionFlinchHead : MotionFlinchHead2)
                     : m_hitPart == 0x18 ? MotionFlinchTail
                                         : MotionFlinchBody;
        SetMotion(world, number, NoSequence, 0, Flags(Plain));
        step++;
        [[fallthrough]];
    }
    case 1:
        if (Move())
            SetIn(1, RWait);
        break;
    }
}

void Cow::Die(World& world)
{
    // Die_Normal: its item, the collapse (its sequence by its set number), its pain voice; the corpse stays
    switch (step)
    {
    case 0:
        if (item >= 0)
            world.DropItem(item, std::max(itemCount, 1), place);
        SetMotion(world, MotionDie, SeqDie[m_setNumber % 5], 0, Flags(Plain));
        world.StopSound(m_voice);
        m_voice = world.Sound(8, SoundPain, &place);
        step++;
        [[fallthrough]];
    case 1:
        if (Move())
            step++;
        break;
    default: break;
    }
}
}  // namespace re4
