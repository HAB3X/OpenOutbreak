// Turning the player's own camera: the mouse by its motion, the right stick by how far it is pushed.
#pragma once

#include <stdint.h>

typedef struct ViewTurn { int32_t right, down; } ViewTurn;           // 0x10000 is a full turn

// Once a step. `across` and `down` are the mouse's motion in the screen's dots; the stick goes from -1 to 1 each way.
ViewTurn view_turn(float across, float down, float stick_across, float stick_down);
