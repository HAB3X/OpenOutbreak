// 60 fps animation's halfway placements (sixty_fps_blend.h)
#include "sixty_fps_blend.h"

#include <cmath>

namespace SixtyFps
{
namespace
{
constexpr float AxisTurnCosine = -0.5f;  // 120 degrees
constexpr float ViewTurnCosine = 0.7071f; // 45 degrees

float Length(const float* v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

bool Near(const float* a, const float* b)
{
    const float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    // (false for a NaN too)
    return Dot(d, d) <= JumpDistance * JumpDistance;
}
}

bool Halfway(const Matrix& before, const Matrix& now, Matrix& out)
{
    if (!Near(&before.m[12], &now.m[12]))
    {
        return false;
    }
    Matrix r = now;
    for (int row = 0; row < 3; row++)
    {
        const float* a = &before.m[4 * row];
        const float* b = &now.m[4 * row];
        const float la = Length(a), lb = Length(b);
        if (!(la > 1e-6f && lb > 1e-6f) || Dot(a, b) / (la * lb) < AxisTurnCosine)
        {
            return false;
        }
        const float h[3] = {(a[0] + b[0]) * 0.5f, (a[1] + b[1]) * 0.5f, (a[2] + b[2]) * 0.5f};
        const float scale = (la + lb) * 0.5f / Length(h);
        for (int i = 0; i < 3; i++)
        {
            r.m[4 * row + i] = h[i] * scale;
        }
    }
    for (int i = 12; i < 15; i++)
    {
        r.m[i] = (before.m[i] + now.m[i]) * 0.5f;
    }
    out = r;
    return true;
}

bool Halfway(const Camera& before, const Camera& now, Camera& out)
{
    if (!Near(before.eye, now.eye) || !Near(before.target, now.target))
    {
        return false;
    }
    float a[3], b[3];
    for (int i = 0; i < 3; i++)
    {
        a[i] = before.target[i] - before.eye[i];
        b[i] = now.target[i] - now.eye[i];
    }
    const float la = Length(a), lb = Length(b);
    if (!(la > 1e-3f && lb > 1e-3f) || Dot(a, b) / (la * lb) < ViewTurnCosine)
    {
        return false;
    }
    for (int i = 0; i < 3; i++)
    {
        out.eye[i] = (before.eye[i] + now.eye[i]) * 0.5f;
        out.target[i] = (before.target[i] + now.target[i]) * 0.5f;
    }
    out.fov = (before.fov + now.fov) * 0.5f;
    return true;
}
}
