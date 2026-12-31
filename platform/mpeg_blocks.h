// One block of 8 by 8 dots: from code words to frequencies, and from frequencies to dots.
#pragma once

#include <stdbool.h>

#include "mpeg_codes.h"

// The frequencies of one block, by line and column. `rows` and `columns` have a bit for each that is not all 0.
typedef struct MpegBlock {
    int16_t frequency[8][8];
    unsigned rows, columns;
} MpegBlock;

// The order in which frequencies, and the tables of their weights, are written: low ones first, in zigzag.
extern const uint8_t mpeg_zigzag[64];

// Reads a block that stands alone: `average` is the last one's average and becomes this one's. False when the bits are damaged.
bool block_read_intra(MpegBits *bits, const MpegCodeTable *sizes, int *average, const uint8_t weights[64], int scale, MpegBlock *block);
// Reads a block that corrects a prediction.
bool block_read_inter(MpegBits *bits, const uint8_t weights[64], int scale, MpegBlock *block);

// Turns the block into dots: puts them at `to`, or adds them to what is there.
void block_put(const MpegBlock *block, uint8_t *to, ptrdiff_t stride);
void block_add(const MpegBlock *block, uint8_t *to, ptrdiff_t stride);
