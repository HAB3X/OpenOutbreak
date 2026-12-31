// How long pictures take, for --time: a step of the game with all its drawing, on the processor and on the graphics card.
#pragma once

#include <stdint.h>

struct Graphics;

// Counts from this step of the game on.
void picture_times_start(uint32_t step);
// Around the work the renderer does for one picture once the game has asked for everything.
void picture_times_begin(void);
void picture_times_end(const struct Graphics *graphics, int32_t width, int32_t height);
// Prints the averages, if any were asked for.
void picture_times_print(const struct Graphics *graphics);
