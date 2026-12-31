#include "decode.h"

#include <string.h>

enum { FULL_ALPHA = 0x80 };

uint32_t texture_bytes(int32_t format, int32_t width, int32_t height) {
    uint32_t dots = (uint32_t)(width * height);
    switch (format) {
    case FORMAT_32: return dots * 4;
    case FORMAT_24: return dots * 3;
    case FORMAT_16: return dots * 2;
    case FORMAT_8: return dots;
    case FORMAT_4: return dots / 2;
    }
    return 0;
}

bool format_has_palette(int32_t format) { return format == FORMAT_8 || format == FORMAT_4; }

static void decode_colour(int32_t format, const uint8_t *from, uint32_t index, uint8_t *out) {
    if (format == FORMAT_32) {
        memcpy(out, from + index * 4, 4);
    } else if (format == FORMAT_24) {
        memcpy(out, from + index * 3, 3);
        out[3] = FULL_ALPHA;
    } else {
        // Five bits a colour, and one that says whether it is there at all. The PS2 leaves the lowest three bits 0.
        unsigned value = from[index * 2] | (unsigned)from[index * 2 + 1] << 8;
        out[0] = (uint8_t)((value & 31) << 3);
        out[1] = (uint8_t)((value >> 5 & 31) << 3);
        out[2] = (uint8_t)((value >> 10 & 31) << 3);
        out[3] = value >> 15 ? FULL_ALPHA : 0;
    }
}

// A palette of 256 is kept as 16 rows of 16, and in every four rows the PS2 reads the second half row before it moves down: bits
// 3 and 4 of a colour's number change places.
uint32_t place_in_palette(uint32_t number) { return (number & 0xE7) | (number & 8) << 1 | (number & 16) >> 1; }

void decode_texture(int32_t format, const uint8_t *dots, uint32_t count, int32_t palette_format, const uint8_t *palette, uint8_t *out) {
    if (!format_has_palette(format)) {
        for (uint32_t i = 0; i < count; i++)
            decode_colour(format, dots, i, out + i * 4);
        return;
    }
    uint8_t colours[256][4];
    uint32_t size = format == FORMAT_8 ? 256 : 16;
    for (uint32_t i = 0; i < size; i++)
        decode_colour(palette_format, palette, size == 256 ? place_in_palette(i) : i, colours[i]);
    for (uint32_t i = 0; i < count; i++) {
        unsigned number = format == FORMAT_8 ? dots[i] : dots[i / 2] >> (i % 2 * 4) & 15;     // the left dot is in the lower half
        memcpy(out + i * 4, colours[number], 4);
    }
}
