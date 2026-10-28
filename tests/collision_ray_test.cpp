// A ray against a room's collision triangles (src/collision_ray.h): no disc needed. The triangles are six of File 1's bar's
// walls (r001.afs w0010100.bin, as tools/bh_collision.py reads them: corners, normal, d), the room's west side by the doors:
// a wall at x 7861.8 (z 12921 to 12986.4) between two slanted ones, each from y -50 to 300
#include "collision_ray.h"

#include <cmath>
#include <cstdio>
#include <vector>

using CollisionRay::Hit;
using CollisionRay::Triangle;

namespace
{
int g_failed = 0;

void Check(bool ok, const char* what)
{
    if (!ok)
    {
        std::printf("FAILED: %s\n", what);
        g_failed++;
    }
}

bool Close(float a, float b, float tolerance = 0.05f) { return std::fabs(a - b) <= tolerance; }

const std::vector<Triangle> Bar = {
    {{{7797.8f, 300.0f, 12859.5f}, {7861.8f, 300.0f, 12921.0f}, {7797.8f, -50.0f, 12859.5f}}, {0.693f, 0.0f, -0.721f}, 3871.9f},
    {{{7861.8f, 300.0f, 12921.0f}, {7861.8f, -50.0f, 12921.0f}, {7797.8f, -50.0f, 12859.5f}}, {0.693f, 0.0f, -0.721f}, 3871.9f},
    {{{7861.8f, 300.0f, 12986.4f}, {7801.4f, 300.0f, 13027.8f}, {7861.8f, -50.0f, 12986.4f}}, {0.565f, 0.0f, 0.825f}, -15157.4f},
    {{{7801.4f, 300.0f, 13027.8f}, {7801.4f, -50.0f, 13027.8f}, {7861.8f, -50.0f, 12986.4f}}, {0.565f, 0.0f, 0.825f}, -15157.4f},
    {{{7861.8f, 300.0f, 12921.0f}, {7861.8f, 300.0f, 12986.4f}, {7861.8f, -50.0f, 12921.0f}}, {1.0f, 0.0f, 0.0f}, -7861.8f},
    {{{7861.8f, 300.0f, 12986.4f}, {7861.8f, -50.0f, 12986.4f}, {7861.8f, -50.0f, 12921.0f}}, {1.0f, 0.0f, 0.0f}, -7861.8f},
};

bool CastBar(const float (&a)[3], const float (&b)[3], Hit& hit)
{
    return CollisionRay::Cast(a, b, static_cast<int>(Bar.size()), [](int i, Triangle& t) { t = Bar[static_cast<size_t>(i)]; return true; },
                              hit);
}

void IntoTheWall()
{
    Hit hit;
    const float a[3] = {8000.0f, 100.0f, 12950.0f}, b[3] = {7700.0f, 100.0f, 12950.0f};
    Check(CastBar(a, b, hit), "a level ray from the room into the x 7861.8 wall hits it");
    Check(Close(hit.at[0], 7861.8f) && Close(hit.at[1], 100.0f) && Close(hit.at[2], 12950.0f), "it hits where the wall stands");
    Check(Close(hit.along, (8000.0f - 7861.8f) / 300.0f, 1e-3f), "the part of the way along is the wall's");
    Check(Close(hit.normal[0], 1.0f) && Close(hit.normal[1], 0.0f) && Close(hit.normal[2], 0.0f), "the normal faces the room");
    Check(hit.triangle == 4 || hit.triangle == 5, "the triangle hit is one of the wall's two");
}

void FromBehind()
{
    Hit hit;
    const float a[3] = {7700.0f, 100.0f, 12950.0f}, b[3] = {8000.0f, 100.0f, 12950.0f};
    Check(CastBar(a, b, hit), "the same wall from behind is hit");
    Check(Close(hit.normal[0], -1.0f), "its normal turned to face the ray");
}

void OverAndPast()
{
    Hit hit;
    const float over[3] = {8000.0f, 350.0f, 12950.0f}, overEnd[3] = {7700.0f, 350.0f, 12950.0f};
    Check(!CastBar(over, overEnd, hit), "a ray over the walls' top (300) hits nothing");
    const float gap[3] = {8000.0f, 100.0f, 13100.0f}, gapEnd[3] = {7700.0f, 100.0f, 13100.0f};
    Check(!CastBar(gap, gapEnd, hit), "a ray past the six triangles' ends hits nothing");
    const float shortA[3] = {8000.0f, 100.0f, 12950.0f}, shortB[3] = {7900.0f, 100.0f, 12950.0f};
    Check(!CastBar(shortA, shortB, hit), "a ray stopping short of the wall hits nothing");
}

void Nearest()
{
    // along z at x 7830, through the slanted wall (z about 12890) and then the other (about 13008): the first is the nearer
    Hit hit;
    const float a[3] = {7830.0f, 0.0f, 12700.0f}, b[3] = {7830.0f, 0.0f, 13200.0f};
    Check(CastBar(a, b, hit), "a ray along the corner hits");
    Check(hit.triangle == 0 || hit.triangle == 1, "the nearer wall is the one hit");
    Check(hit.at[2] < 12921.0f && hit.normal[2] < 0.0f, "on the nearer one, its normal facing the ray's start");
}
}  // namespace

int main()
{
    IntoTheWall();
    FromBehind();
    OverAndPast();
    Nearest();
    if (g_failed == 0)
    {
        std::printf("collision_ray: all passed\n");
    }
    return g_failed == 0 ? 0 : 1;
}
