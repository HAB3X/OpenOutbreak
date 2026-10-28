// Resident Evil 4's small spider (re4_spider.h)
#include "re4_spider.h"

#include <algorithm>
#include <cmath>

namespace re4
{
namespace
{
constexpr int SoundSquash = 4;           // em2e.snd

Vec3 Normalized(const Vec3& v)
{
    float l = std::sqrt(Length2(v));
    return l > 1e-6f ? Vec3{v[0] / l, v[1] / l, v[2] / l} : Vec3{0.0f, 1.0f, 0.0f};
}

// v turned about the unit `axis` by `angle`
Vec3 TurnedAbout(const Vec3& v, const Vec3& axis, float angle)
{
    float c = std::cos(angle), s = std::sin(angle), d = axis[0] * v[0] + axis[1] * v[1] + axis[2] * v[2];
    Vec3 cross = {axis[1] * v[2] - axis[2] * v[1], axis[2] * v[0] - axis[0] * v[2], axis[0] * v[1] - axis[1] * v[0]};
    return {v[0] * c + cross[0] * s + axis[0] * d * (1 - c), v[1] * c + cross[1] * s + axis[1] * d * (1 - c),
            v[2] * c + cross[2] * s + axis[2] * d * (1 - c)};
}
}  // namespace

Vec3 Spider::Ahead(float by) const
{
    // its matrix's z (on a wall its own frame's, else its facing's) times `by`
    const Vec3 z = (m_flags & 2) ? m_z : Turned({0.0f, 0.0f, 1.0f}, facing);
    return {z[0] * by, z[1] * by, z[2] * by};
}

void Spider::Legs()
{
    // em2eFootMove: footAng swung between -pi/16 and pi/16, pi/64 a frame
    if (m_flags & 1)
    {
        m_foot += Pi / 64.0f;
        if (m_foot >= Pi / 16.0f)
        {
            m_foot = Pi / 16.0f;
            m_flags &= ~1u;
        }
    }
    else
    {
        m_foot -= Pi / 64.0f;
        if (m_foot <= -Pi / 16.0f)
        {
            m_foot = -Pi / 16.0f;
            m_flags |= 1;
        }
    }
}

void Spider::OnWall(World& world)
{
    // em2eSetWallMatrix: onto the surface along its normal (500 mm out to 2 m in), its up turned all the way to it
    Vec3 now = Plus(place, m_travel), at, normal;
    Vec3 a = Plus(now, {m_normal[0] * 500.0f, m_normal[1] * 500.0f, m_normal[2] * 500.0f});
    Vec3 b = Plus(now, {m_normal[0] * -2000.0f, m_normal[1] * -2000.0f, m_normal[2] * -2000.0f});
    if (world.SceneryHit(a, b, at, normal))
    {
        m_travel = Minus(at, place);
        m_normal = normal;
    }
    Vec3 up = Normalized(m_y);
    Vec3 axis = {up[1] * m_normal[2] - up[2] * m_normal[1], up[2] * m_normal[0] - up[0] * m_normal[2], up[0] * m_normal[1] - up[1] * m_normal[0]};
    float angle = std::acos(std::clamp(up[0] * m_normal[0] + up[1] * m_normal[1] + up[2] * m_normal[2], -1.0f, 1.0f));
    if (angle > 0.001f && Length2(axis) > 1e-12f)
    {
        axis = Normalized(axis);
        m_x = TurnedAbout(m_x, axis, angle);
        m_y = TurnedAbout(m_y, axis, angle);
        m_z = TurnedAbout(m_z, axis, angle);
    }
    if (std::fabs(m_z[0]) + std::fabs(m_z[2]) > 0.01f)
        facing = std::atan2(m_z[0], m_z[2]);
}

void Spider::Squash(World& world)
{
    hp = 0;
    world.Sound(8, SoundSquash, &place);
    group = 3;
    routine = step = sub = 0;
}

void Spider::Step(World& world, Vec3& travel)
{
    m_travel = {};
    const Vec3 player = world.PlayerPlace();
    if (!m_started)
    {
        // em2e_R0_Init: 1 hit point; set 0 on the floor (Wait); any other stuck to the surface 2 m ahead of it (W_Wait)
        m_started = true;
        hp = 1;
        m_x = Turned({1.0f, 0.0f, 0.0f}, facing);
        m_z = Turned({0.0f, 0.0f, 1.0f}, facing);
        if (set == 0)
            Set(RWait);
        else
        {
            Vec3 at, normal;
            if (world.SceneryHit(place, Plus(place, Turned({0.0f, 0.0f, 2000.0f}, facing)), at, normal))
            {
                m_travel = Minus(at, place);
                m_normal = normal;
            }
            Set(RWallWait);
        }
    }
    // em2eDmCk: on the floor, his step within 40 cm squashes it
    const bool stepped = m_playerKnown && Length2(Minus(player, m_playerLast)) > 1.0f;
    m_playerLast = player;
    m_playerKnown = true;
    if (hp > 0 && stepped && !(m_flags & 2) && Length2(Minus(player, place)) < 160000.0f)
        Squash(world);
    if (group == 1)
    {
        switch (routine)
        {
        case RWait:
        case RWallWait:
            // Wait (60-149 frames, then on or round half the time); W_Wait (then round)
            if (step == 0)
            {
                m_timer = static_cast<int>(Rnd(world.Random()) % 90) + 60;
                step++;
            }
            if (m_timer)
                m_timer--;
            else if (routine == RWallWait)
                Set(RWallTurn);
            else
                Set((Rnd(world.Random()) & 1) ? RWait : RTurn);
            break;
        case RWalk:
        case RWallWalk:
            // Walk (30-89 frames), W_Walk (15): 10 mm a frame ahead, its legs going; then a wait, or round one time in four
            if (step == 0)
            {
                m_timer = routine == RWallWalk ? 15 : static_cast<int>(Rnd(world.Random()) % 60) + 30;
                step++;
            }
            m_travel = Plus(m_travel, Ahead(10.0f));
            Legs();
            if (m_timer)
                m_timer--;
            else if (Rnd(world.Random()) & 3)
                Set(routine == RWallWalk ? RWallWait : RWait);
            else
                Set(routine == RWallWalk ? RWallTurn : RTurn);
            break;
        default:
            // Turn (15-59 frames, a random side), W_Turn (15, the side its set number's): pi/64 a frame, its legs going; then a
            // wait or on
            if (step == 0)
            {
                m_timer = routine == RWallTurn ? 15 : static_cast<int>(Rnd(world.Random()) % 45) + 15;
                m_left = routine == RWallTurn ? (m_setNumber & 1) != 0 : (Rnd(world.Random()) & 1) != 0;
                step++;
            }
            if (routine == RWallTurn)
            {
                const float a = m_left ? Pi / 64.0f : -Pi / 64.0f;
                m_x = TurnedAbout(m_x, Normalized(m_y), a);
                m_z = TurnedAbout(m_z, Normalized(m_y), a);
            }
            else
                facing = Limit(facing + (m_left ? Pi / 64.0f : -Pi / 64.0f));
            Legs();
            if (m_timer)
                m_timer--;
            else if (routine == RWallTurn)
                Set(RWallWalk);
            else
                Set((Rnd(world.Random()) & 3) ? RWait : RWalk);
            break;
        }
        if (routine >= RWallWait)
        {
            m_flags |= 2;
            OnWall(world);
        }
    }
    travel = m_travel;
}

void Spider::Hit(World& world, const re4::Hit& hit)
{
    // em2eDmCk: any hit kills it
    (void)hit;
    if (hp > 0 || group != 3)
        Squash(world);
}

bool Spider::BodyTurn(Mat4& turn) const
{
    if (!(m_flags & 2))
        return false;
    const Vec3 cols[3] = {Turned(m_x, -facing), Turned(m_y, -facing), Turned(m_z, -facing)};
    turn = IdentityMat();
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            turn[r][c] = cols[c][r];
    return true;
}

void Spider::Repose(std::vector<Mat4>& pose) const
{
    // parts 2 and 3 turned about their own up by footAng and -footAng
    for (size_t bone : {size_t{2}, size_t{3}})
    {
        if (bone >= pose.size())
            continue;
        const float a = bone == 2 ? m_foot : -m_foot, c = std::cos(a), s = std::sin(a);
        Mat4& m = pose[bone];
        Mat4 turned = m;
        for (int r = 0; r < 3; r++)
        {
            turned[r][0] = m[r][0] * c - m[r][2] * s;
            turned[r][2] = m[r][0] * s + m[r][2] * c;
        }
        m = turned;
    }
}
}  // namespace re4
