#include "adx.h"

#include <math.h>
#include <string.h>

enum { MARK = 0x8000, SAMPLE_BITS = 4, PLAIN_LAYOUT = 3, SCALE_BITS = 0x1FFF, LEAST_RATE = 4000, MOST_RATE = 96000 };

static uint32_t big16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t big32(const uint8_t *p) { return big16(p) << 16 | big16(p + 2); }

// The encoder left out what lies below `lowest` cycles a second, and chose its guess to fit. CRI's library works in these small decimals
// and cuts the results off, so the same is done here: the last digit matters in every sample that follows.
static void find_weights(uint32_t lowest, uint32_t rate, int weights[2]) {
    const float ROOT = sqrtf(2.0f), TURN = 3.14159265f * 2.0f;
    float a = ROOT - cosf(TURN * (float)lowest / (float)rate), b = ROOT - 1.0f;
    float r = (a - sqrtf((a + b) * (a - b))) / b;
    weights[0] = (int)(2.0f * r * 4096.0f);
    weights[1] = (int)(-r * r * 4096.0f);
}

static void read_loop(const uint8_t *start, uint32_t file_size, AdxHeader *h) {
    // Version 4 has 12 bytes more before the loop. A header that ends before it has none.
    uint32_t at = start[0x12] == 4 ? 0x24 : 0x18, block = (uint32_t)(ADX_BLOCK * h->channels);
    if (h->data < at + 20 || big32(start + at) == 0)
        return;
    h->loop_start = big32(start + at + 4);
    h->loop_data = big32(start + at + 8);
    h->loop_end = big32(start + at + 12);
    // Every loop on the discs starts with a block. One that does not make sense is left out, and the sound ends instead.
    h->loops = h->loop_start < h->loop_end && h->loop_end <= h->samples && h->loop_start % ADX_BLOCK_SAMPLES == 0 &&
               h->loop_data >= h->data && h->loop_data < file_size &&
               h->loop_data - h->data == h->loop_start / ADX_BLOCK_SAMPLES * block;
}

const char *adx_read_header(const uint8_t start[ADX_HEADER], uint32_t file_size, AdxHeader *h) {
    memset(h, 0, sizeof *h);
    if (big16(start) != MARK)
        return "it does not start as an ADX sound does";
    if (start[4] != PLAIN_LAYOUT || start[5] != ADX_BLOCK || start[6] != SAMPLE_BITS)
        return "it is another kind of ADX";
    if (start[0x13] != 0)
        return "it is scrambled with a key";
    h->data = big16(start + 2) + 4;
    h->channels = start[7];
    h->rate = big32(start + 8);
    h->samples = big32(start + 12);
    if (h->channels < 1 || h->channels > ADX_MOST_CHANNELS)
        return "it has neither one channel nor two";
    if (h->rate < LEAST_RATE || h->rate > MOST_RATE)
        return "its rate makes no sense";
    if (h->data > file_size)
        return "it ends before its first sample";
    find_weights(big16(start + 16), h->rate, h->weights);
    read_loop(start, file_size, h);
    return NULL;
}

static int in_16_bits(int v) { return v > INT16_MAX ? INT16_MAX : v < INT16_MIN ? INT16_MIN : v; }

bool adx_decode(const AdxHeader *h, AdxHistory *history, const uint8_t *blocks, int16_t out[][ADX_BLOCK_SAMPLES]) {
    for (int c = 0; c < h->channels; c++)
        if (big16(blocks + c * ADX_BLOCK) & MARK)
            return false;
    for (int c = 0; c < h->channels; c++) {
        const uint8_t *block = blocks + c * ADX_BLOCK;
        int scale = (int)(big16(block) & SCALE_BITS) + 1, one = history->before[c][0], two = history->before[c][1];
        for (int i = 0; i < ADX_BLOCK_SAMPLES; i++) {
            int bits = i % 2 ? block[2 + i / 2] & 15 : block[2 + i / 2] >> 4;
            int correction = bits >= 8 ? bits - 16 : bits;
            int sample = in_16_bits(((h->weights[0] * one + h->weights[1] * two) >> 12) + correction * scale);
            out[c][i] = (int16_t)sample;
            two = one;
            one = sample;
        }
        history->before[c][0] = one;
        history->before[c][1] = two;
    }
    return true;
}
