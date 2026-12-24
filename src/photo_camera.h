// Photo mode's free camera: where it is, which way it looks, and how one frame of the player's input moves it. Pure: no game
// memory, so it is tested on its own (tests/photo_camera_test.cpp). It uses the Modern camera's geometry (src/modern_camera_rig.h):
// angles are degrees, a yaw is a heading (0 faces +z and grows toward +x), a pitch is positive looking down, and +y is up.
#pragma once

#include "modern_camera_rig.h"

namespace Photo
{
using ModernCamera::Vec3;

// The free camera: its eye, the way it looks, and its vertical field of view in degrees
struct Camera
{
    Vec3 eye;
    float yaw = 0;
    float pitch = 0;
    float fov = 60;
};

// What the player asks of the camera in one frame. Each move is -1 to 1 (a stick's push or a key held); each turn is in degrees
// already (the mouse's motion or a stick's push times the frame's length); zoom is in degrees of field of view, negative zooms in
struct Input
{
    float forward = 0; // along the way the camera looks, on the floor's plane and up or down with the pitch
    float right = 0;   // sideways, to the camera's right
    float rise = 0;    // straight up (+) or down (-)
    float turn = 0;    // yaw, + to the camera's right
    float tilt = 0;    // pitch, + looking down
    float zoom = 0;
};

// How far the camera may look up or down, how narrow and wide its view may go, and how far its eye may leave where it started
constexpr float PitchLimit = 85.0f;
constexpr float FovMin = 15.0f, FovMax = 100.0f;
constexpr float RangeLimit = 2500.0f;

// The camera that looks from `eye` at `look` with field of view `fov`: where photo mode starts, from the game's own camera
Camera FromPose(Vec3 eye, Vec3 look, float fov);

// The point the camera looks at, a fixed way in front of its eye (the game's camera is an eye and a point looked at)
Vec3 LookPoint(const Camera& camera);

// One frame: the camera turned and zoomed by `input`, then moved `distance` (the frame's share of the camera's speed) at a
// full push. The eye stays within RangeLimit of `home` (where photo mode started), so the camera cannot be lost outside the room
void Step(Camera& camera, const Input& input, float distance, Vec3 home);
}
