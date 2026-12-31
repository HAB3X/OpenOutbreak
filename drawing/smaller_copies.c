#include "smaller_copies.h"

#include <stdlib.h>
#include <string.h>

enum { SOLID = 0x80 };

static int32_t half(int32_t length) { return length > 1 ? length / 2 : 1; }

int32_t copies_of(int32_t width, int32_t height) {
    int32_t count = 1;
    for (; width > 1 || height > 1; count++) {
        width = half(width);
        height = half(height);
    }
    return count;
}

static void mix_four(const uint8_t *const from[4], uint8_t *to) {
    uint32_t alpha = 0, sums[3] = {0}, plain[3] = {0};
    for (int i = 0; i < 4; i++) {
        alpha += from[i][3];
        for (int c = 0; c < 3; c++) {
            sums[c] += (uint32_t)from[i][c] * from[i][3];
            plain[c] += from[i][c];
        }
    }
    for (int c = 0; c < 3; c++)
        to[c] = (uint8_t)(alpha ? (sums[c] + alpha / 2) / alpha : (plain[c] + 2) / 4);
    to[3] = (uint8_t)((alpha + 2) / 4);
}

// Clear dots take the mean colour of the dots around that can be seen. They stay clear.
static void colour_clear_dots(uint8_t *to, const uint8_t *from, int32_t width, int32_t height) {
    for (int32_t y = 0; y < height; y++)
        for (int32_t x = 0; x < width; x++) {
            uint8_t *dot = to + (y * width + x) * 4;
            uint32_t sums[3] = {0}, seen = 0;
            for (int32_t n = 0; dot[3] == 0 && n < 9; n++) {
                int32_t beside = x + n % 3 - 1, below = y + n / 3 - 1;
                const uint8_t *other = from + (below * width + beside) * 4;
                if (beside < 0 || below < 0 || beside >= width || below >= height || other[3] == 0)
                    continue;
                seen += other[3];
                for (int c = 0; c < 3; c++)
                    sums[c] += (uint32_t)other[c] * other[3];
            }
            for (int c = 0; seen && c < 3; c++)
                dot[c] = (uint8_t)(sums[c] / seen);
        }
}

uint8_t *with_smaller_copies(const uint8_t *colours, int32_t width, int32_t height, int32_t copies) {
    size_t dots = 0;
    for (int32_t i = 0, w = width, h = height; i < copies; i++, w = half(w), h = half(h))
        dots += (size_t)w * (size_t)h;
    uint8_t *all = malloc(dots * 4);
    if (!all)
        return NULL;
    memcpy(all, colours, (size_t)width * (size_t)height * 4);
    colour_clear_dots(all, colours, width, height);
    uint8_t *from = all;
    for (int32_t i = 1; i < copies; i++) {
        int32_t w = half(width), h = half(height), right = width > 1, below = height > 1;
        uint8_t *to = from + (size_t)width * (size_t)height * 4;
        for (int32_t y = 0; y < h; y++)
            for (int32_t x = 0; x < w; x++) {
                const uint8_t *first = from + (y * (1 + below) * width + x * (1 + right)) * 4, *lower = first + below * width * 4;
                mix_four((const uint8_t *const[4]){first, first + right * 4, lower, lower + right * 4}, to + (y * w + x) * 4);
            }
        from = to;
        width = w;
        height = h;
    }
    return all;
}

bool has_holes(const uint8_t *colours, int32_t width, int32_t height) {
    int32_t dots = width * height, clear = 0, solid = 0;
    for (int32_t i = 0; i < dots; i++) {
        clear += colours[i * 4 + 3] < SOLID / 8;
        solid += colours[i * 4 + 3] >= SOLID * 7 / 8;
    }
    return clear > dots / 256 && solid > dots / 256;
}
