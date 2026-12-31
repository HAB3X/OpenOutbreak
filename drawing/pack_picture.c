#include "pack_picture.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "smaller_copies.h"

enum { HEAD = 128, BLOCK = 16, DOTS = 16, SOLID = 128 };

static int32_t half(int32_t length) { return length > 1 ? length / 2 : 1; }

static void write32(uint8_t *to, uint32_t value) {
    for (int i = 0; i < 4; i++)
        to[i] = (uint8_t)(value >> 8 * i);
}

static uint32_t to_565(const float colour[3]) {
    static const float most[3] = {31, 63, 31};
    uint32_t parts[3];
    for (int c = 0; c < 3; c++) {
        float part = colour[c] * most[c] / 255 + 0.5f;
        parts[c] = part < 0 ? 0 : part > most[c] ? (uint32_t)most[c] : (uint32_t)part;
    }
    return parts[0] << 11 | parts[1] << 5 | parts[2];
}

static void from_565(uint32_t packed, float colour[3]) {
    uint32_t red = packed >> 11, green = packed >> 5 & 63, blue = packed & 31;
    colour[0] = (float)(red << 3 | red >> 2);
    colour[1] = (float)(green << 2 | green >> 4);
    colour[2] = (float)(blue << 3 | blue >> 2);
}

// The number of the nearest of the four colours for each dot, and how far they are off in all
static float choose(const float dots[DOTS][3], const uint32_t ends[2], uint32_t *numbers) {
    float colours[4][3], off = 0;
    from_565(ends[0], colours[0]);
    from_565(ends[1], colours[1]);
    for (int c = 0; c < 3; c++) {
        colours[2][c] = (2 * colours[0][c] + colours[1][c]) / 3;
        colours[3][c] = (colours[0][c] + 2 * colours[1][c]) / 3;
    }
    *numbers = 0;
    for (uint32_t i = 0; i < DOTS; i++) {
        float nearest = INFINITY;
        uint32_t best = 0;
        for (uint32_t k = 0; k < 4; k++) {
            float red = dots[i][0] - colours[k][0], green = dots[i][1] - colours[k][1], blue = dots[i][2] - colours[k][2];
            float away = red * red + green * green + blue * blue;
            if (away < nearest) {
                nearest = away;
                best = k;
            }
        }
        off += nearest;
        *numbers |= best << 2 * i;
    }
    return off;
}

// The line through the colours of a block along which they differ most
static void main_line(const float dots[DOTS][3], float middle[3], float line[3]) {
    float spread[3][3] = {{0}};
    memset(middle, 0, 3 * sizeof *middle);
    for (int i = 0; i < DOTS; i++)
        for (int c = 0; c < 3; c++)
            middle[c] += dots[i][c] / DOTS;
    for (int i = 0; i < DOTS; i++)
        for (int a = 0; a < 3; a++)
            for (int b = 0; b < 3; b++)
                spread[a][b] += (dots[i][a] - middle[a]) * (dots[i][b] - middle[b]);
    line[0] = line[1] = line[2] = 1;
    for (int turn = 0; turn < 8; turn++) {
        float next[3], length = 0;
        for (int a = 0; a < 3; a++) {
            next[a] = spread[a][0] * line[0] + spread[a][1] * line[1] + spread[a][2] * line[2];
            length = fmaxf(length, fabsf(next[a]));
        }
        if (length < 1e-6f)
            return;
        for (int a = 0; a < 3; a++)
            line[a] = next[a] / length;
    }
}

// The two ends that fit the chosen numbers best (least squares). False when all dots have the same number.
static bool better_ends(const float dots[DOTS][3], uint32_t numbers, float ends[2][3]) {
    static const float share[4] = {1, 0, 2.0f / 3, 1.0f / 3};
    float aa = 0, bb = 0, ab = 0, first[3] = {0}, second[3] = {0};
    for (int i = 0; i < DOTS; i++) {
        float a = share[numbers >> 2 * i & 3], b = 1 - a;
        aa += a * a;
        bb += b * b;
        ab += a * b;
        for (int c = 0; c < 3; c++) {
            first[c] += a * dots[i][c];
            second[c] += b * dots[i][c];
        }
    }
    float whole = aa * bb - ab * ab;
    if (fabsf(whole) < 1e-4f)
        return false;
    for (int c = 0; c < 3; c++) {
        ends[0][c] = (first[c] * bb - second[c] * ab) / whole;
        ends[1][c] = (second[c] * aa - first[c] * ab) / whole;
    }
    return true;
}

static void pack_colours(const float dots[DOTS][3], uint8_t *to) {
    float middle[3], line[3], least = INFINITY, most = -INFINITY, length = 0, ends[2][3];
    main_line(dots, middle, line);
    for (int c = 0; c < 3; c++)
        length += line[c] * line[c];
    for (int i = 0; i < DOTS; i++) {
        float along = 0;
        for (int c = 0; c < 3; c++)
            along += (dots[i][c] - middle[c]) * line[c] / length;
        least = fminf(least, along);
        most = fmaxf(most, along);
    }
    for (int c = 0; c < 3; c++) {
        ends[0][c] = middle[c] + most * line[c];
        ends[1][c] = middle[c] + least * line[c];
    }
    uint32_t best[2] = {to_565(ends[0]), to_565(ends[1])}, numbers, tried;
    float off = choose(dots, best, &numbers);
    for (int turn = 0; turn < 2 && off > 0 && better_ends(dots, numbers, ends); turn++) {
        uint32_t next[2] = {to_565(ends[0]), to_565(ends[1])};
        float now = choose(dots, next, &tried);
        if (now >= off)
            break;
        off = now;
        numbers = tried;
        memcpy(best, next, sizeof best);
    }
    // BC3 always has four colours, whichever end is larger
    write32(to, best[0] | best[1] << 16);
    write32(to + 4, numbers);
}

static void pack_alphas(const uint8_t alphas[DOTS], uint8_t *to) {
    int least = 255, most = 0;
    for (int i = 0; i < DOTS; i++) {
        least = alphas[i] < least ? alphas[i] : least;
        most = alphas[i] > most ? alphas[i] : most;
    }
    uint64_t numbers = 0;
    // The larger end first: then six steps lie between them. Number 1 is the second end, 2 to 7 go from the first to it.
    for (int i = 0; i < DOTS && most > least; i++) {
        int step = ((most - alphas[i]) * 7 + (most - least) / 2) / (most - least);
        numbers |= (uint64_t)(step == 0 ? 0 : step == 7 ? 1 : step + 1) << 3 * i;
    }
    to[0] = (uint8_t)most;
    to[1] = (uint8_t)least;
    for (int i = 0; i < 6; i++)
        to[2 + i] = (uint8_t)(numbers >> 8 * i);
}

static uint8_t *pack_level(const uint8_t *dots, int32_t width, int32_t height, uint8_t *to) {
    for (int32_t top = 0; top < height; top += 4)
        for (int32_t left = 0; left < width; left += 4, to += BLOCK) {
            float colours[DOTS][3];
            uint8_t alphas[DOTS];
            for (int32_t i = 0; i < DOTS; i++) {
                // A copy smaller than a block repeats its last dots
                int32_t x = left + i % 4 < width ? left + i % 4 : width - 1, y = top + i / 4 < height ? top + i / 4 : height - 1;
                const uint8_t *dot = dots + ((size_t)y * (size_t)width + (size_t)x) * 4;
                for (int c = 0; c < 3; c++)
                    colours[i][c] = dot[c];
                alphas[i] = dot[3];
            }
            pack_alphas(alphas, to);
            pack_colours(colours, to + 8);
        }
    return to;
}

uint8_t *pack_picture(const uint8_t *dots, int32_t width, int32_t height, uint32_t *size) {
    if (width <= 0 || height <= 0 || width % 4 || height % 4)
        return NULL;
    size_t count = (size_t)width * (size_t)height;
    int32_t copies = copies_of(width, height);
    uint8_t *plain = malloc(count * 4), *all = NULL, *file = NULL;
    if (plain) {
        memcpy(plain, dots, count * 4);
        for (size_t i = 0; i < count; i++)              // before the smaller copies: in them 255 beside 0 would else come out as solid
            if (plain[4 * i + 3] > SOLID)
                plain[4 * i + 3] = SOLID;
        all = with_smaller_copies(plain, width, height, copies);
        free(plain);
    }
    *size = HEAD;
    for (int32_t i = 0, w = width, h = height; i < copies; i++, w = half(w), h = half(h))
        *size += (uint32_t)((w + 3) / 4) * (uint32_t)((h + 3) / 4) * BLOCK;
    if (all && (file = calloc(*size, 1))) {
        memcpy(file, "DDS ", 4);
        write32(file + 4, HEAD - 4);
        write32(file + 8, 0xA1007);                     // it has a height, a width, a form, smaller copies and a size
        write32(file + 12, (uint32_t)height);
        write32(file + 16, (uint32_t)width);
        write32(file + 20, (uint32_t)count);
        write32(file + 28, (uint32_t)copies);
        write32(file + 76, 32);
        write32(file + 80, 4);
        memcpy(file + 84, "DXT5", 4);
        write32(file + 108, 0x401008);                  // a texture with smaller copies
        uint8_t *to = file + HEAD;
        const uint8_t *from = all;
        for (int32_t i = 0, w = width, h = height; i < copies; i++, w = half(w), h = half(h)) {
            to = pack_level(from, w, h, to);
            from += (size_t)w * (size_t)h * 4;
        }
    }
    free(all);
    return file;
}
