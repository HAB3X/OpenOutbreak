// CRI's ADX sound, as the game's music and speech have it: 4 bits a sample, each a correction to a guess made from the two samples
// before. The numbers of a file have their high byte first. Damaged data gives wrong sound, never a wrong memory access.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    ADX_BLOCK = 18,                  // bytes: 2 of scale, then two samples a byte
    ADX_BLOCK_SAMPLES = 32,
    ADX_HEADER = 0x38,               // the bytes adx_read_header looks at; a shorter file is given with zeros after it
    ADX_MOST_CHANNELS = 2,
};

typedef struct AdxHeader {
    uint32_t data;                   // where the first block is
    int channels;
    uint32_t rate, samples;          // samples of one channel
    int weights[2];                  // of the two samples before, in 1/4096
    bool loops;                      // at sample loop_end, go on with sample loop_start, which is in the block at byte loop_data
    uint32_t loop_start, loop_end, loop_data;
} AdxHeader;

// Answers null, or why this is not a sound we can play.
const char *adx_read_header(const uint8_t start[ADX_HEADER], uint32_t file_size, AdxHeader *header);

typedef struct AdxHistory {
    int before[ADX_MOST_CHANNELS][2];        // the latest sample first
} AdxHistory;

// One block of each channel. Answers false, and gives nothing, at the mark after the last block.
bool adx_decode(const AdxHeader *header, AdxHistory *history, const uint8_t *blocks, int16_t out[][ADX_BLOCK_SAMPLES]);
