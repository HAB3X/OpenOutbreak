#include "adpcm.h"

void adpcm_decode(const uint8_t block[ADPCM_BLOCK], int before[2], int16_t out[ADPCM_SAMPLES]) {
    static const int weights[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};      // in 1/64
    int shift = block[0] & 15, way = block[0] >> 4;
    // The chip knows no other numbers; no sound on the discs has one. 9 is what the chip does for a scale over 12.
    if (shift > 12)
        shift = 9;
    if (way > 4)
        way = 0;
    for (int i = 0; i < ADPCM_SAMPLES; i++) {
        int bits = i % 2 ? block[2 + i / 2] >> 4 : block[2 + i / 2] & 15;
        int correction = (int16_t)(bits << 12) >> shift;
        int sample = correction + ((weights[way][0] * before[0] + weights[way][1] * before[1] + 32) >> 6);
        sample = sample > INT16_MAX ? INT16_MAX : sample < INT16_MIN ? INT16_MIN : sample;
        out[i] = (int16_t)sample;
        before[1] = before[0];
        before[0] = sample;
    }
}
