#include "mpeg_blocks.h"

#include <string.h>

const uint8_t mpeg_zigzag[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};

static int limited(int value) { return value < -2048 ? -2048 : value > 2047 ? 2047 : value; }

static void set(MpegBlock *block, unsigned place, int value) {
    block->frequency[place / 8][place % 8] = (int16_t)value;
    block->rows |= 1u << place / 8;
    block->columns |= 1u << place % 8;
}

// The frequencies from number `i` on. `twice` is 2 times the level, and 1 more in a block that corrects a prediction (7.4.2).
static bool read_rest(MpegBits *bits, unsigned i, bool intra, const uint8_t weights[64], int scale, int sum, MpegBlock *block) {
    const MpegCoefficientTable *words = intra ? &mpeg_codes()->intra : &mpeg_codes()->inter;
    for (;; i++) {
        int level;
        bool negative;
        MpegCode code = coefficient_take(bits, words);
        if (code.length == 0)
            return false;
        if (code.run == RUN_END)
            break;
        if (code.run == RUN_ESCAPE) {
            i += bits_take(bits, 6);
            level = (int)bits_take(bits, 12);
            negative = level >= 2048;
            level = negative ? 4096 - level : level;
            if (level % 2048 == 0)      // 0 and -2048 are not allowed
                return false;
        } else {
            i += code.run;
            level = code.value;
            negative = bits_take(bits, 1);
        }
        if (i > 63)
            return false;
        unsigned place = mpeg_zigzag[i];
        int twice = 2 * level + !intra, value = twice * weights[place] * scale / 32;
        value = limited(negative ? -value : value);
        set(block, place, value);
        sum += value;
    }
    // The standard's guard against decoders drifting apart: an even sum changes the last frequency's lowest bit (7.4.4).
    if (sum % 2 == 0)
        set(block, 63, block->frequency[7][7] ^ 1);
    return true;
}

bool block_read_intra(MpegBits *bits, const MpegCodeTable *sizes, int *average, const uint8_t weights[64], int scale, MpegBlock *block) {
    memset(block, 0, sizeof *block);
    MpegCode size = code_take(bits, sizes);
    if (size.length == 0)
        return false;
    if (size.value) {
        int change = (int)bits_take(bits, (unsigned)size.value);
        if (change < 1 << (size.value - 1))      // the lower half stands for the negative ones
            change -= (1 << size.value) - 1;
        *average += change;
    }
    if (*average < 0 || *average > 255)
        return false;
    set(block, 0, *average * 8);
    return read_rest(bits, 1, true, weights, scale, *average * 8, block);
}

bool block_read_inter(MpegBits *bits, const uint8_t weights[64], int scale, MpegBlock *block) {
    memset(block, 0, sizeof *block);
    // As the first word there can be no end, so the shortest word, "1", stands for a level of 1 there.
    if (bits_peek(bits, 1)) {
        bits_skip(bits, 1);
        int value = 3 * weights[0] * scale / 32;
        value = limited(bits_take(bits, 1) ? -value : value);
        set(block, 0, value);
        return read_rest(bits, 1, false, weights, scale, value, block);
    }
    return read_rest(bits, 0, false, weights, scale, 0, block);
}

// ---- From frequencies to dots: the inverse cosine transform (annex A), lines and columns one after the other --------------------

// Half the cosine of 1 to 7 sixteenths of a half turn
#define C1 0.49039264f
#define C2 0.46193977f
#define C3 0.41573481f
#define C4 0.35355339f
#define C5 0.27778512f
#define C6 0.19134172f
#define C7 0.09754516f

// How much each frequency adds to the first four dots; the other four mirror them, with the odd frequencies' signs turned.
static const float waves[8][4] = {
    {C4, C4, C4, C4},   {C1, C3, C5, C7},   {C2, C6, -C6, -C2}, {C3, -C7, -C1, -C5},
    {C4, -C4, -C4, C4}, {C5, -C1, C7, C3},  {C6, -C2, C2, -C6}, {C7, -C5, C3, -C1},
};

// Transforms the eight columns at once and turns the block on its side, so that doing it twice does both directions.
static void transform(const float in[8][8], unsigned rows, float out[8][8]) {
#pragma STDC FP_CONTRACT OFF      // the same dots on every processor
    float dots[8][8];
    for (int n = 0; n < 4; n++) {
        float even[8] = {0}, odd[8] = {0};
        for (unsigned k = 0; k < 8; k++) {
            if (!(rows >> k & 1))
                continue;
            float *sum = k % 2 ? odd : even, wave = waves[k][n];
            for (int x = 0; x < 8; x++)
                sum[x] += wave * in[k][x];
        }
        for (int x = 0; x < 8; x++) {
            dots[n][x] = even[x] + odd[x];
            dots[7 - n][x] = even[x] - odd[x];
        }
    }
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            out[x][y] = dots[y][x];
}

static void to_dots(const MpegBlock *block, int16_t out[8][8]) {
#pragma STDC FP_CONTRACT OFF
    float in[8][8], half[8][8], whole[8][8];
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            in[y][x] = block->frequency[y][x];
    transform(in, block->rows, half);
    transform(half, block->columns, whole);
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            float dot = whole[y][x];
            dot = dot < -256 ? -256 : dot > 255 ? 255 : dot;
            out[y][x] = (int16_t)((int)(dot + 256.5f) - 256);       // to the nearest whole number
        }
}

static uint8_t dot_of(int value) { return (uint8_t)(value < 0 ? 0 : value > 255 ? 255 : value); }

void block_put(const MpegBlock *block, uint8_t *to, ptrdiff_t stride) {
    int16_t dots[8][8];
    to_dots(block, dots);
    for (int y = 0; y < 8; y++, to += stride)
        for (int x = 0; x < 8; x++)
            to[x] = dot_of(dots[y][x]);
}

void block_add(const MpegBlock *block, uint8_t *to, ptrdiff_t stride) {
    int16_t dots[8][8];
    to_dots(block, dots);
    for (int y = 0; y < 8; y++, to += stride)
        for (int x = 0; x < 8; x++)
            to[x] = dot_of(to[x] + dots[y][x]);
}
