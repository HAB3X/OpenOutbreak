// The way out of a step of the game that does not end. In a match its numbers come from others too, so somebody could make a loop of it that never ends.
// A watcher sees that; the step is left, the match is over, and the game goes back to its menus. Alone the game is never left.
#pragma once

#include <stdbool.h>
#include <stdint.h>

_Noreturn void way_out_play(uint32_t arguments);      // plays the game, whose main is given these; ends by end_run only
void way_out_close(void);               // the watcher ends

// For faults.c: whether this thread plays the game in a match, and where it goes on when the game used memory that is not there.
bool way_out_is_open(void);
void way_out_after_fault(void);
