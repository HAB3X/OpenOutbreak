// The game's music, for the jukebox: each tune with its name and length, played from the player's disc.
#pragma once

#include <stdint.h>

typedef struct Tune {
    char name[32];
    int32_t seconds;
} Tune;

int32_t tunes_count(void);                   // the first call reads the lengths from the disc
const Tune *tune_at(int32_t tune);
void tune_play(int32_t tune);                // in the place of the music that plays
int32_t tune_playing(void);                  // or -1
void tune_stop(void);
void tunes_leave(void);                      // the music that played before begins again
