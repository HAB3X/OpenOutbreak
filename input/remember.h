// A press that comes a moment too early is not lost. The game opens the inventory and the map only while the character stands, and takes a
// shot only once the last is over; it begins to load only while the character stands. So such a press is kept for a moment and given to the game at the first step at which it takes it. The
// game's own times stay as they are.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "character.h"
#include "pad.h"

// Changes what the game reads in this step. `character`: CHARACTER_ bits. `fire`: the button that attacks, which is not the same with every controller setting.
void remember_step(PadInput *pad, int32_t character, uint16_t fire);
// While something holds the character, every press helps it to get free. A player with a controller uses both thumbs, on the stick and four buttons
// at once; one with a keyboard hammers a single key. So one press of a key counts as two of the button. The game takes one in two steps at
// most, which is about what a controller comes to. `presses`: keys that went down in this step. Call it only while the character is held.
void struggle_step(PadInput *pad, int presses, uint16_t button);
void remember_nothing(void);     // play has ended or a menu is open
