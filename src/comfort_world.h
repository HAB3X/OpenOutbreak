// The game's world on the picture, shared by the options that draw things at a place in the room (health bars, damage numbers, the
// aim dot): a point of the world put on the 640 x 448 picture from the game's camera (its eye, its target and its field of view).
#pragma once

#include "ps2/recomp.h"

#include <cstdint>

namespace Comfort
{
struct Vec
{
    float x, y, z;
};

struct Camera
{
    Vec eye, forward, right, up;
    float scale; // pixels across the picture's height per unit of tan
};

float F32(uint32_t address);
Vec ReadVec(uint32_t address);
// The camera now; false when the game has no valid one up
bool ReadCamera(Camera& camera);
// A point of the world on the picture; false when it is behind the camera
bool Project(const Camera& camera, Vec point, int& x, int& y);
// The enemies' records (the partners' AI's layout for this game)
uint32_t EnemyRecord(int n);
constexpr int EnemyCount = 50;
}
