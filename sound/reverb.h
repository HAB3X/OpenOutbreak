// The echo of a room, as the PlayStation's sound chips make it: walls that throw the sound back to its own side and to the other, four
// taps of what comes back, and two filters that smear it, 24,000 times a second. The sums and the order of the settings are in the
// published descriptions of the PlayStation's chip. The settings of each kind of room come from the player's own disc.
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { REVERB_SETTINGS = 32, REVERB_TAPS = 39, REVERB_ROOM = 1 << 17 };        // room: samples, more than the largest kind needs

typedef struct Reverb {
    float volume[REVERB_SETTINGS];
    uint32_t place[REVERB_SETTINGS];
    float gain, gain_now;                    // how loud the echo comes back
    float *memory;                           // null while no room was ever set
    uint32_t now;                            // where in the memory this moment is
    float in[2][REVERB_TAPS], out[2][REVERB_TAPS];     // the latest samples at 48,000 a second, going round
    int at;
    bool half;                               // whether this sample is one of those the room works at
} Reverb;

// A new room starts empty. False when there is no memory for it.
bool reverb_set_room(Reverb *reverb, const int16_t settings[REVERB_SETTINGS]);
void reverb_close(Reverb *reverb);
// Adds the echo of `in` to `out`, `count` samples left and right.
void reverb_mix(Reverb *reverb, const float *in, float *out, int count);
