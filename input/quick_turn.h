// One key for the game's own quick turn, which on a controller is the run button pressed while the direction button
// down is held. The stick does not do it: its ways are the camera's, and the character turns to them.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pad.h"

// Who keeps a direction held walks or runs on the new way until the keys change. Changes what the game reads in this step. `pressed`: the key went down. `character`: CHARACTER_ bits. `run`: the button that runs, which is
// not the same with every controller setting.
void quick_turn_step(PadInput *pad, bool pressed, int32_t character, uint16_t run);
void quick_turn_forget(void);          // play has ended, a menu is open or something holds the character
