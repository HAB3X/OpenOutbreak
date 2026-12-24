// Photo mode's free camera (photo_camera.h)
#include "photo_camera.h"

#include <algorithm>
#include <cmath>

namespace Photo
{
namespace
{
// How far in front of the eye the point looked at is put. Any distance gives the same view; this one is about a room's width,
// so the game's own code that reads the point (which parts of the room to draw) sees a point inside the room
constexpr float LookDistance = 500.0f;
}

Camera FromPose(Vec3 eye, Vec3 look, float fov)
{
    Camera camera;
    camera.eye = eye;
    camera.fov = std::clamp(fov, FovMin, FovMax);
    const Vec3 way = look - eye;
    const float onFloor = std::sqrt(way.x * way.x + way.z * way.z);
    if (ModernCamera::Length(way) < 0.001f)
    {
        return camera; // the eye and the point are the same place: no direction to take, so it looks level along +z
    }
    // (the inverse of ModernCamera::LookDirection: x = sin(yaw) cos(pitch), y = -sin(pitch), z = cos(yaw) cos(pitch))
    camera.yaw = std::atan2(way.x, way.z) * ModernCamera::RadToDeg;
    camera.pitch = std::clamp(std::atan2(-way.y, onFloor) * ModernCamera::RadToDeg, -PitchLimit, PitchLimit);
    return camera;
}

Vec3 LookPoint(const Camera& camera)
{
    return camera.eye + ModernCamera::LookDirection(camera.yaw, camera.pitch) * LookDistance;
}

void Step(Camera& camera, const Input& input, float distance, Vec3 home)
{
    // Turn first, so the move goes the way the camera looks after this frame's turn.
    // (a heading grows toward +x, which is the camera's left, so a turn to the right takes the heading down)
    camera.yaw = ModernCamera::AngleWrap(camera.yaw - input.turn);
    camera.pitch = std::clamp(camera.pitch + input.tilt, -PitchLimit, PitchLimit);
    camera.fov = std::clamp(camera.fov + input.zoom, FovMin, FovMax);

    // The three ways it can move: along its look, to its right, and straight up
    const Vec3 forward = ModernCamera::LookDirection(camera.yaw, camera.pitch);
    const Vec3 right = ModernCamera::RightOf(camera.yaw);
    const Vec3 up = {0, 1, 0};
    Vec3 move = forward * input.forward + right * input.right + up * input.rise;
    // Two keys held together (forward and right) must not move it faster than one
    const float push = ModernCamera::Length(move);
    if (push > 1.0f)
    {
        move = move * (1.0f / push);
    }
    camera.eye = camera.eye + move * distance;

    // Kept within reach of where it started: pulled back onto the limit's sphere along the line from home
    const Vec3 fromHome = camera.eye - home;
    const float away = ModernCamera::Length(fromHome);
    if (away > RangeLimit)
    {
        camera.eye = home + fromHome * (RangeLimit / away);
    }
}
}
