// CRI's stream players, as the game calls them (streams.c)
#pragma once

#include <stdbool.h>
#include <stdint.h>

// For the jukebox, on the game's player of music: what it plays or played last, and whether it still does; and another file in its place, or none below 0.
bool stream_what_plays(int32_t *archive, int32_t *file);
void stream_play(int32_t archive, int32_t file);
// Once for each screen refresh: reads on in the files that play, and moves the players' states on.
void streams_refresh(void);
