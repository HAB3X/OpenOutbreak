// The game an RE4 enemy's brain runs in (re4_world.h): the attacks' common rules
#include "re4_world.h"

namespace re4
{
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

bool PlayerInSweep(const Vec3& from, const Vec3& to, float radius, const Vec3& player)
{
    Vec3 low{player[0], player[1] + PlayerBodyLow, player[2]}, high{player[0], player[1] + PlayerBodyHigh, player[2]};
    float reach = radius + PlayerBodyRadius;
    return SegmentDistance2(from, to, low, high) < reach * reach;
}


void LifeDown(World& world, int power, bool spare)
{
    int level = world.GameLevel();
    int damage = static_cast<int>(static_cast<float>(power) * (static_cast<float>(level) * 0.1f + 0.5f));
    int life = world.PlayerLife();
    spare = spare || (life > 300 && (level <= 2 || (world.Random() & 3) == 0));
    world.HurtPlayer(damage);
    if (spare && world.PlayerLife() <= 0)
        world.SetPlayerLife(1);
}

}  // namespace re4
