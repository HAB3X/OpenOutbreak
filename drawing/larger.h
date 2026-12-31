// Larger Interface in play: messages, questions, speech and captions. They grow from the edge of the screen that they are near. The inventory, the map, the
// menus before a scenario and puzzles fill the screen as they are, and stay.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../port/drawing/renderer.h"

// Once a step, before anything of it is drawn. `messages`: the screen has nothing but the room and words. `width`: of the picture in the menus' dots.
void larger_new_step(bool messages, float width);
// Something flat: its corners are changed, in dots of a picture `game_width` wide, unless it belongs to the room.
typedef enum { FLAT_PICTURE, FLAT_BOX, FLAT_LETTER } FlatKind;         // FLAT_BOX: without a texture, such as the bar behind a choice
void larger_corners(ShapeCorner *corners, int count, float game_width, FlatKind kind);
// The other way round, for the mouse: from the menus' dots on the screen to where the game thinks it is.
void larger_back(float *x, float *y);
