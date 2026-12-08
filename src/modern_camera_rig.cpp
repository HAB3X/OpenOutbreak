#include "modern_camera_rig.h"

#include <algorithm>
#include <cmath>

namespace ModernCamera
{
Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float Length(Vec3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

float AngleWrap(float degrees)
{
    float d = std::fmod(degrees + 180.0f, 360.0f);
    if (d < 0)
    {
        d += 360.0f;
    }
    return d - 180.0f;
}

float AngleDelta(float from, float to) { return AngleWrap(to - from); }

float Lerp(float a, float b, float t) { return a + (b - a) * t; }

float Share(float perFrame, float dt)
{
    perFrame = std::clamp(perFrame, 0.0f, 1.0f);
    return 1.0f - std::pow(1.0f - perFrame, std::max(dt, 0.0f) * 60.0f);
}

float Approach(float value, float target, float step)
{
    float d = target - value;
    return std::fabs(d) <= step ? target : value + (d > 0 ? step : -step);
}

Rig BlendRig(const Rig& a, const Rig& b, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    Rig r;
    r.distance = Lerp(a.distance, b.distance, t);
    r.shoulder = Lerp(a.shoulder, b.shoulder, t);
    r.height = Lerp(a.height, b.height, t);
    r.fovDeg = Lerp(a.fovDeg, b.fovDeg, t);
    r.lookDrop = Lerp(a.lookDrop, b.lookDrop, t);
    r.pitchTrim = Lerp(a.pitchTrim, b.pitchTrim, t);
    return r;
}

Vec3 LookDirection(float yaw, float pitch)
{
    float y = yaw * DegToRad, p = pitch * DegToRad;
    return {std::sin(y) * std::cos(p), -std::sin(p), std::cos(y) * std::cos(p)};
}

// Heading 0 faces +z and the heading grows toward +x, so +x is on her left: her right is -x at heading 0
Vec3 RightOf(float yaw)
{
    float y = yaw * DegToRad;
    return {-std::cos(y), 0, std::sin(y)};
}

Shot ShotFor(Vec3 feet, float yaw, float pitch, const Rig& rig, float shoulderSide)
{
    Shot s;
    s.head = feet + Vec3{0, rig.height, 0};
    Vec3 forward = LookDirection(yaw, pitch + rig.pitchTrim);
    s.eye = s.head - forward * rig.distance + RightOf(yaw) * (rig.shoulder * shoulderSide);
    // The point looked at lies far along the view from the eye (the game takes the view's angle from the eye and this point),
    // dropped by lookDrop
    s.look = s.eye + forward * 1000.0f + Vec3{0, -rig.lookDrop, 0};
    return s;
}

namespace
{
float Smooth(float edge0, float edge1, float x)
{
    float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
}

Rig BoomForPitch(const Rig& rig, float pitch, float strength)
{
    constexpr float RaiseAt = 50, RaiseBy = 60, PullBackBy = 45; // looking down 50 degrees
    constexpr float LowerAt = -30, LowerBy = 12;                 // looking up 30 degrees
    Rig r = rig;
    if (pitch > 0)
    {
        float t = Smooth(0, RaiseAt, pitch) * strength;
        r.height += RaiseBy * t;
        r.distance += PullBackBy * t;
    }
    else
    {
        r.height -= LowerBy * Smooth(0, -LowerAt, -pitch) * strength;
    }
    return r;
}

Vec3 SideLag::Offset(Vec3 pivot, float yaw, float dt, float share)
{
    if (!m_have)
    {
        m_have = true;
        m_pivot = pivot;
        m_lag = {};
        return m_lag;
    }
    // Her sideways move since the last frame is the part the camera trails her by; what it trails by falls each frame
    Vec3 right = RightOf(yaw);
    float side = Dot(pivot - m_pivot, right);
    m_pivot = pivot;
    float lag = Dot(m_lag, right) - side;
    lag *= 1.0f - Share(share, dt);
    m_lag = right * lag;
    return m_lag;
}

bool Travel::Update(Vec3 feet, float dt, float hold, float* heading)
{
    bool moved = false;
    if (m_have && dt > 0)
    {
        float dx = feet.x - m_last.x, dz = feet.z - m_last.z;
        float speed = std::sqrt(dx * dx + dz * dz) / dt;
        // A walk is some 100 units a second; a much faster change of place is a jump, not a walk
        if (speed > 30.0f && speed < 2000.0f)
        {
            *heading = std::atan2(dx, dz) * RadToDeg;
            moved = true;
        }
    }
    m_have = true;
    m_last = feet;
    m_since = moved ? 0.0f : m_since + dt;
    return m_since < hold;
}

float ClearFraction(const float* hits, int count, float length, float margin, float floorLength)
{
    float t = 1.0f;
    for (int i = 0; i < count; i++)
    {
        t = std::min(t, hits[i]);
    }
    if (t >= 1.0f || length <= 0)
    {
        return 1.0f;
    }
    return std::clamp(t - margin / length, std::min(floorLength / length, 1.0f), 1.0f);
}

float BoomFollow::Update(float wanted, float dt, float hold, float recover)
{
    if (!m_have)
    {
        m_have = true;
        m_length = wanted;
        m_held = 0;
        return m_length;
    }
    if (wanted < m_length)
    {
        m_length = wanted;
        m_held = hold;
    }
    else if (m_held > 0)
    {
        m_held -= dt;
    }
    else
    {
        m_length = Lerp(m_length, wanted, Share(recover, dt));
    }
    return m_length;
}
}
