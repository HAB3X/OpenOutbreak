// The PS2 sound chip's samples: blocks of 16 bytes, each 28 samples of 4 bits. A block's first byte has the scale and one of five ways
// to guess a sample from the two before it, its second byte what happens at its end. The format is the PlayStation's, long published.
#pragma once

#include <stdint.h>

enum { ADPCM_BLOCK = 16, ADPCM_SAMPLES = 28 };
enum {                               // the second byte
    ADPCM_LAST = 1,                  // the sound ends with this block, or goes round when ADPCM_REPEAT is there too
    ADPCM_REPEAT = 2,
    ADPCM_REPEAT_FROM = 4,           // a repeat comes back to this block
};

// `before` has the two samples before, the latest first; it is left ready for the next block.
void adpcm_decode(const uint8_t block[ADPCM_BLOCK], int before[2], int16_t out[ADPCM_SAMPLES]);
