// How many pictures a second there are, and how long the last ones took, for the counter on the screen.
#pragma once

#include <stdint.h>

void picture_rate_note(void);                    // a picture has just been drawn
int32_t picture_rate(void);                      // of the last half second
// The time from one picture to the next in thousandths of a second, the oldest first. Answers how many there are, at most `most`.
int32_t picture_rate_times(float *to, int32_t most);
