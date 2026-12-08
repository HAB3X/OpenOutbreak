// The Modern camera's geometry: the over-the-shoulder shot from a place, a view angle and a framing, the look-angle boom, the
// sideways lag, the heading of travel and the boom kept clear of what the game's collision finds. Pure: no game memory, so it
// is tested on its own (tests/modern_camera_rig_test.cpp). Angles are degrees. A heading is the game's atan2(x, z) of a
// direction on the floor (the same as a character's heading, 0x10000 to a turn): 0 faces +z, and it grows toward +x.
#pragma once

#include <cstdint>

namespace ModernCamera
{
constexpr float Pi = 3.14159265358979f;
constexpr float DegToRad = Pi / 180.0f;
constexpr float RadToDeg = 180.0f / Pi;

struct Vec3
{
    float x = 0, y = 0, z = 0;
};

Vec3 operator+(Vec3 a, Vec3 b);
Vec3 operator-(Vec3 a, Vec3 b);
Vec3 operator*(Vec3 a, float s);
float Length(Vec3 a);
float Dot(Vec3 a, Vec3 b);

// One framing (the main one, the aim one, the alternate view)
struct Rig
{
    float distance = 300;  // how far behind the head the eye sits
    float shoulder = 50;   // sideways, + over her right shoulder
    float height = 130;    // above her feet: where the boom starts; the eye and the look point rise with it
    float fovDeg = 60;     // vertical field of view (0: the room's own)
    float lookDrop = 0;    // how far below the eye's height the camera looks
    float pitchTrim = 0;   // a constant tilt added to the view's pitch
};

float AngleWrap(float degrees);          // into [-180, 180)
float AngleDelta(float from, float to);  // the shortest signed turn from `from` to `to`
float Lerp(float a, float b, float t);
// The share of the way to go in a frame of dt seconds so that `perFrame` of it is covered in a 60th of a second, whatever dt is
float Share(float perFrame, float dt);
// `value` moved toward `target` by at most `step`
float Approach(float value, float target, float step);
Rig BlendRig(const Rig& a, const Rig& b, float t);

// The direction a view looks along (a unit vector) and its right-hand side on the floor. Pitch is positive looking down
Vec3 LookDirection(float yaw, float pitch);
Vec3 RightOf(float yaw);

// The shot: the head the boom starts from, and the eye and the point looked at before any wall is considered
struct Shot
{
    Vec3 head, eye, look;
};
Shot ShotFor(Vec3 feet, float yaw, float pitch, const Rig& rig, float shoulderSide);

// The rig as the view's pitch bends it: looking down raises the eye and pulls it back, looking up lowers it, each eased from
// level to its full value at an anchor angle; `strength` scales the change (0: the rig as it is)
Rig BoomForPitch(const Rig& rig, float pitch, float strength);

// The camera's pivot lagging sideways only (in the view's frame): steps toward and away from the camera and up and down show
// at once, sideways ones reach it slowly. Add the offset to the eye and the look point
class SideLag
{
public:
    void Reset() { m_have = false; }
    Vec3 Offset(Vec3 pivot, float yaw, float dt, float share);

private:
    bool m_have = false;
    Vec3 m_pivot, m_lag;
};

// The heading to sit behind: the way she travels, kept for `hold` seconds after she stops
class Travel
{
public:
    void Reset() { m_have = false; m_since = 1e9f; }
    // True while she is moving; *heading the last direction of travel (unchanged before the first)
    bool Update(Vec3 feet, float dt, float hold, float* heading);

private:
    bool m_have = false;
    Vec3 m_last;
    float m_since = 1e9f;
};

// How far along the boom (0 to 1) the eye may sit given where the collision hit each probe ray: hits[i] is the fraction at
// which ray i was blocked (1: not at all), `length` the boom's length and `margin` how far short of a wall to stop. The
// result never goes below `floorLength` over `length`
float ClearFraction(const float* hits, int count, float length, float margin, float floorLength);

// The boom's length followed over time: a shorter one at once, a longer one after `hold` seconds, easing out
class BoomFollow
{
public:
    void Reset() { m_have = false; }
    float Update(float wanted, float dt, float hold, float recover);

private:
    bool m_have = false;
    float m_length = 0;
    float m_held = 0;
};
}
