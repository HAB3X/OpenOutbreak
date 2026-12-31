#include "movie_colours.h"

static uint8_t limited(int value) { return (uint8_t)(value < 0 ? 0 : value > 255 ? 255 : value); }

// The whole-number sums of the PS2's movie chip, from the EE User's Manual. One pair of colour parts serves a square of four dots.
void movie_colours(const MoviePicture *picture, uint8_t *out) {
    for (int32_t y = 0; y < picture->height; y++) {
        const uint8_t *bright = picture->planes[0] + (int64_t)y * picture->strides[0];
        const uint8_t *blue = picture->planes[1] + (int64_t)(y / 2) * picture->strides[1];
        const uint8_t *red = picture->planes[2] + (int64_t)(y / 2) * picture->strides[2];
        for (int32_t x = 0; x < picture->width; x++, out += 4) {
            int light = bright[x] > 16 ? (0x95 * (bright[x] - 16)) >> 6 : 0, b = blue[x / 2] - 128, r = red[x / 2] - 128;
            out[0] = limited((light + ((0xCC * r) >> 6) + 1) >> 1);
            out[1] = limited((light + ((-0x68 * r) >> 6) + ((-0x32 * b) >> 6) + 1) >> 1);
            out[2] = limited((light + ((0x102 * b) >> 6) + 1) >> 1);
            out[3] = 0x80;
        }
    }
}
