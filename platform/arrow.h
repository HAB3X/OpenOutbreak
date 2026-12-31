// The mouse pointer's picture: the arrow of the game's own web pages, white, and orange over something that can be clicked. It is read from the
// player's disc.
#pragma once

#include <stdbool.h>
#include <stdint.h>

// The arrow is 32 dots of the game's picture wide and high; its point is 3 dots in, as the game draws it.
enum { ARROW_SIZE = 32, ARROW_POINT = 3 };

bool arrow_load(void);          // false when the disc has none
// Writes the arrow this many dots wide and high: red, green, blue and how solid, a byte each.
void arrow_draw(bool active, int32_t size, uint8_t *out);
