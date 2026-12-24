// A point of the game's room put on the picture, and a point of the picture put back in the room: the arithmetic alone, with no game
// memory read, so tests/world_view_test.cpp can check it. The picture is the game's 640 x 448; the room's y axis points up.
// Used by what draws at a place in the room (health bars, damage numbers, the aim dot: src/comfort_world.h) and by aiming at the mouse
// pointer (src/pointer_aim.h).
#pragma once

namespace WorldView
{
struct Vec
{
    float x, y, z;
};

// A camera ready to project with: where it is, the three directions it sees along, and how many pixels one unit of slope is
struct Camera
{
    Vec eye, forward, right, up;
    float scale; // pixels from the picture's middle to its top edge, divided by the tangent of half the field of view
};

// The camera that stands at `eye`, looks at `target` and sees `fovDegrees` from the top of the picture to the bottom.
// The game keeps its field of view in DEGREES (the Modern camera reads the same number as degrees, File 1 0x306380); the tangent
// needs radians, so it is converted here. False for a field of view no camera has (not between 1 and 179 degrees) or a camera
// looking at itself
bool MakeCamera(Vec eye, Vec target, float fovDegrees, Camera& camera);

// A point of the room on the picture; false when it is behind the camera (or too close in front of it to place)
bool Project(const Camera& camera, Vec point, int& x, int& y);

// The point of the room that is under a place of the picture, on the flat floor at height `floorY`: the line from the camera through
// that place is followed until it meets the floor. False when the line never meets it (the place is at or above the horizon)
bool FloorPoint(const Camera& camera, float pictureX, float pictureY, float floorY, Vec& point);

// The heading, in degrees, of someone at `from` who faces `to` (0 faces +z, 90 faces +x: the game's own heading)
float HeadingTo(Vec from, Vec to);
}
