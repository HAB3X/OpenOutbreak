// A ray (a segment) against a room's collision triangles, as the walls (w0NNMM00.bin) and ground (g0NNMM00.bin) files lay them
// out (tools/bh_collision.py): the nearest crossing, its point and the triangle's normal turned to face where the ray came from.
// RE4's SatMgr.hitCheck answers the same for its rooms (a hit point and a normal); this is what an RE4 enemy walking a wall asks.
#pragma once

#include <cstdint>
#include <functional>

namespace CollisionRay
{
// A triangle as the files hold one: three corners (x, y, z), the plane's normal and offset (n . p + d = 0)
struct Triangle
{
    float corner[3][3];
    float normal[3];
    float d;
};

struct Hit
{
    float along = 2.0f;        // how far along a -> b (0-1); over 1 none
    float at[3] = {};          // the crossing point
    float normal[3] = {};      // the triangle's normal, facing a
    int triangle = -1;
};

// The nearest of `count` triangles (`triangle(i, out)`; false skips one) the segment a -> b crosses: false for none
bool Cast(const float (&a)[3], const float (&b)[3], int count, const std::function<bool(int, Triangle&)>& triangle, Hit& hit);
}  // namespace CollisionRay
