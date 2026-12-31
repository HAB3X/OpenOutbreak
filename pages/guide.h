// The guide on the page CONTROLS: the moves everybody has, and what each of the eight can do besides. It has two sheets; nothing on them can be changed.
#pragma once

#include <stdint.h>

#include "draw.h"

enum { GUIDE_MOVES, GUIDE_CHARACTERS, GUIDE_SHEETS };
void guide_open(void);                           // begins with the character in play
void guide_turn(int32_t by);                     // to another character
void guide_draw(int32_t sheet, Box where);
void guide_places(int32_t sheet, Box where);
