// The RE4 brains' shared arithmetic (re4_enemy.h): the angles and vectors their routines use, as RE4's math_sub.cpp has them
#pragma once

#include "re4_motion_player.h"

#include <cmath>
#include <cstdint>

namespace re4
{
constexpr float Pi = 3.14159265f, HalfPi = 1.5707964f;

// MotionSetCore's flags as RE4's enemies pass them (5 a looping move, 1 a move, 0x41 a mirrored one)
constexpr std::uint32_t Plain = MoveByRoot, Looping = MoveByRoot | Loop, MirroredPlain = MoveByRoot | Mirrored;
constexpr int NoSequence = -1;

inline float Limit(float a) { return std::remainder(a, 2.0f * Pi); }   // LIMIT_ANGLE
// Rnd: RE4's random byte (0-255: rnd.cpp's u8) of a World::Random draw; `Rnd() % 300` in RE4 never reaches 256
inline std::uint32_t Rnd(std::uint32_t random) { return random & 0xFF; }
// fRand0_1 and fRand1_1 of a World::Random draw (its 15 bits)
inline float Rand01(std::uint32_t random) { return static_cast<float>(random & 0x7FFF) / 32768.0f; }
inline float Rand11(std::uint32_t random) { return Rand01(random) * 2.0f - 1.0f; }
inline float Clamp(float a, float limit) { return a > limit ? limit : a < -limit ? -limit : a; }
inline float Muku2(float from, float to, float limit) { return Clamp(Limit(to - from), limit); }

// A vector in a model's frame turned by its facing into the room's (RotMatrix of ang.y)
inline Vec3 Turned(const Vec3& v, float facing)
{
    float c = std::cos(facing), s = std::sin(facing);
    return {c * v[0] + s * v[2], v[1], -s * v[0] + c * v[2]};
}

inline Vec3 Minus(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline Vec3 Plus(const Vec3& a, const Vec3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
inline float Length2(const Vec3& v) { return v[0] * v[0] + v[1] * v[1] + v[2] * v[2]; }

// 4x4 matrices (rows; the place in column 3) as RE4's Mtx: the identity, a product (a after b), a matrix applied to a point
inline Mat4 IdentityMat()
{
    Mat4 m{};
    m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.0f;
    return m;
}
inline Mat4 Product(const Mat4& a, const Mat4& b)
{
    Mat4 m{};
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            m[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c] + a[r][3] * b[3][c];
    return m;
}
inline Vec3 MatApply(const Mat4& m, const Vec3& v)
{
    return {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2] + m[0][3], m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2] + m[1][3],
            m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2] + m[2][3]};
}
}  // namespace re4
