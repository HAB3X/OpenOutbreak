// 60 fps animation's halfway placements (src/sixty_fps.h): pure arithmetic on the game's matrices and camera, tested without
// a disc (tests/sixty_fps_blend_test.cpp)
#pragma once

namespace SixtyFps
{
// A matrix as the game keeps one (a skeleton node's world matrix, a room object's): rows x, y, z (where its axes point, their
// lengths its scale, w 0) and its place (w 1)
struct Matrix
{
    float m[16];
};

// A step that moves a thing further than this (the game's units are millimetres: running is about 130 a step) is a jump (a
// door, a scene putting it somewhere new): it's drawn where it is now, not halfway
constexpr float JumpDistance = 1500.0f;

// Halfway between two placements of one thing: each axis halfway in direction (the two averaged, then given the length halfway
// between theirs, so its scale is kept), the place halfway, the rest this step's. False (`out` untouched) when the step was a
// jump, an axis turned more than 120 degrees (halfway it would shrink towards nothing) or an axis is degenerate
bool Halfway(const Matrix& before, const Matrix& now, Matrix& out);

// The camera the game draws from: its eye, the point it looks at, its vertical field of view (degrees)
struct Camera
{
    float eye[3], target[3], fov;
};

// The camera halfway between two steps, false when it cut instead of moving on: the eye or the point looked at jumped, or the
// view turned more than 45 degrees in a step (a scene's cut to another angle)
bool Halfway(const Camera& before, const Camera& now, Camera& out);
}
