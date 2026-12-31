// What stands between the thread that makes the sound and the sound device. The device asks on a thread of its own and must be answered at
// once, or a crackle is heard. So the sound is made a little ahead, and the device's request only copies it out: no lock, no waiting.
#pragma once

#include "around.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

enum { RING_ROOM = 1 << 13, RING_FADE = 64 };        // in samples, all channels together; the room is a power of two

// One thread writes, one reads.
typedef struct Ring {
    int channels;                            // of what is written and read; set while nobody does either. 0 stands for two
    int16_t samples[RING_ROOM][MOST_CHANNELS];
    _Atomic uint32_t written, read;          // since the start, going round at 2^32
    // The reader's own: a gap fades out and in again, because a jump clicks.
    int16_t last[MOST_CHANNELS];
    int fade_in, fade_out;
    bool started;
    _Atomic uint32_t gaps;                   // requests that found too little
} Ring;

uint32_t ring_filled(const Ring *ring);
// Takes as many as there is room for, and answers how many.
uint32_t ring_write(Ring *ring, const int16_t *samples, uint32_t count);
// Always gives `count`: what is there, then a fade to silence.
void ring_read(Ring *ring, int16_t *samples, uint32_t count);
