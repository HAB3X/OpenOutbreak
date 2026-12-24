// The game's world on the picture, shared by the options that draw things at a place in the room (health bars, damage numbers, the
// aim dot): a point of the world put on the 640 x 448 picture from the game's camera (its eye, its target and its field of view).
#pragma once

#include "world_view.h"

#include "ps2/recomp.h"

#include <cstdint>

namespace Comfort
{
// The arithmetic is src/world_view.h's (a point on the picture from a camera); here the camera is read from the game
using WorldView::Camera;
using WorldView::Project;
using WorldView::Vec;

float F32(uint32_t address);
Vec ReadVec(uint32_t address);
// The camera now; false when the game has no valid one up
bool ReadCamera(Camera& camera);
// The enemies' records (the partners' AI's layout for this game)
uint32_t EnemyRecord(int n);
constexpr int EnemyCount = 50;
}
