// The sums run over the bytes as they lie in the PS2's picture memory, not in rows. That memory is cut into blocks of 256 bytes: 16 by 16 dots of 8 bits,
// or 32 by 16 of 4 bits. Which dot stands where in a block is in the PS2's public manual. A texture's blocks come in rows.
//
// Found by trying orders over the player's own disc until sums of 64 bits came out the same as in a pack's names: on all 224 pictures of two packs whose
// dots are on the discs. The colours count in the order of their numbers.
#include "texture_name.h"

#include <stdlib.h>
#include <string.h>

#define XXH_INLINE_ALL
#include "../third_party/xxhash/xxhash.h"
#include "decode.h"

enum { BLOCK = 256, BLOCK_ROWS = 16, MOST_SIZE = 1024 };

// A block is four columns of 64 bytes, each of them 16 words of four bytes for four rows of dots. A word's bytes are spread over two half rows.
static uint32_t place_in_block(int32_t x, int32_t y, bool half_bytes) {
    int32_t column = y / 4, row = y % 4, lower_pair = row / 2;
    int32_t across = x % 8 ^ ((lower_pair ^ (column & 1)) ? 4 : 0);              // every second pair of rows has its halves changed round
    int32_t word = across / 2 * 4 + across % 2 + row % 2 * 2, part = x / 8 * 2 + lower_pair;
    return (uint32_t)(half_bytes ? column * 128 + word * 8 + part : column * 64 + word * 4 + part);
}

static uint32_t power(int32_t size) {
    uint32_t bits = 0;
    while (1 << bits < size)
        bits++;
    return bits;
}

bool texture_name(int32_t format, int32_t width, int32_t height, const uint8_t *dots, const uint8_t *palette, TextureName *name) {
    static uint16_t places[2][BLOCK * 2];                      // in turn the place of each dot of a block, in bytes or half bytes
    static bool ready;
    if (!ready) {
        for (int32_t i = 0; i < BLOCK * 2; i++) {
            places[0][i] = (uint16_t)(i < BLOCK ? place_in_block(i % 16, i / 16, false) : 0);
            places[1][i] = (uint16_t)place_in_block(i % 32, i / 32, true);
        }
        ready = true;
    }
    bool half_bytes = format == FORMAT_4;
    int32_t block_width = half_bytes ? 32 : 16;
    if ((!half_bytes && format != FORMAT_8) || width < block_width || height < BLOCK_ROWS || width > MOST_SIZE || height > MOST_SIZE ||
        width != 1 << power(width) || height != 1 << power(height))
        return false;
    uint32_t size = texture_bytes(format, width, height);
    uint8_t *memory = calloc(size, 1);
    if (!memory)
        return false;
    uint8_t *block = memory;
    for (int32_t top = 0; top < height; top += BLOCK_ROWS)
        for (int32_t left = 0; left < width; left += block_width, block += BLOCK)
            for (int32_t y = 0; y < BLOCK_ROWS; y++)
                for (int32_t x = 0; x < block_width; x++) {
                    int32_t dot = (top + y) * width + left + x, place = places[half_bytes][y * block_width + x];
                    if (half_bytes)
                        block[place / 2] |= (uint8_t)((dots[dot / 2] >> dot % 2 * 4 & 15) << place % 2 * 4);
                    else
                        block[place] = dots[dot];
                }
    uint8_t colours[256][4];
    uint32_t colour_count = half_bytes ? 16 : 256;
    for (uint32_t i = 0; i < colour_count; i++)
        memcpy(colours[i], palette + 4 * (half_bytes ? i : place_in_palette(i)), 4);
    *name = (TextureName){XXH3_64bits(memory, size), XXH3_64bits(colours, 4 * colour_count),
                          (uint32_t)format | power(width) << 6 | power(height) << 10 | 1u << 14};       // the last: it has see-through colours
    free(memory);
    return true;
}

uint64_t texture_sum(const void *bytes, uint32_t count) { return XXH3_64bits(bytes, count); }

static const char *read_number(const char *text, int32_t most_digits, uint64_t *number) {
    int32_t digits = 0;
    for (*number = 0; digits < most_digits; digits++, text++) {
        char c = *text;
        int32_t digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0)
            break;
        *number = *number << 4 | (uint64_t)digit;
    }
    return digits ? text : NULL;
}

bool texture_name_read(const char *text, TextureName *name) {
    uint64_t form;
    if (!(text = read_number(text, 16, &name->dots)) || *text++ != '-' || !(text = read_number(text, 16, &name->colours)) || *text++ != '-' ||
        !(text = read_number(text, 8, &form)) || (*text && *text != '.'))
        return false;
    name->form = (uint32_t)form;
    return true;
}
