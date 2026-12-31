#include "packed_picture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HEAD = 128, NEWER_HEAD = 148, LARGEST = 16384, MOST_LEVELS = 15, BLOCK_DOTS = 16 };

static int32_t half(int32_t length) { return length > 1 ? length / 2 : 1; }

uint64_t packed_level_bytes(PackedForm form, int32_t width, int32_t height) {
    if (form == PACKED_NOT)
        return (uint64_t)width * (uint64_t)height * 4;
    return (uint64_t)((width + 3) / 4) * (uint64_t)((height + 3) / 4) * (form == PACKED_BC1 ? 8 : 16);
}

static uint32_t read32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

// Where the picture starts in the file, by its form; 0 for one we do not read
static uint32_t find_form(const uint8_t *head, uint64_t size, PackedForm *form) {
    const uint32_t kind = read32(head + 80), FOUR_LETTERS = 4;
    if (kind & FOUR_LETTERS) {
        if (memcmp(head + 84, "DXT1", 4) == 0 || memcmp(head + 84, "DXT5", 4) == 0) {
            *form = head[87] == '1' ? PACKED_BC1 : PACKED_BC3;
            return HEAD;
        }
        if (memcmp(head + 84, "DX10", 4) != 0 || size < NEWER_HEAD)
            return 0;
        switch (read32(head + HEAD)) {                      // Microsoft's numbers; of two forms with the same bytes, the second says "sRGB"
        case 28: case 29: *form = PACKED_NOT; return NEWER_HEAD;
        case 71: case 72: *form = PACKED_BC1; return NEWER_HEAD;
        case 77: case 78: *form = PACKED_BC3; return NEWER_HEAD;
        }
        return 0;
    }
    bool red_first = read32(head + 88) == 32 && read32(head + 92) == 0xFF && read32(head + 96) == 0xFF00 && read32(head + 100) == 0xFF0000;
    *form = PACKED_NOT;
    return red_first ? HEAD : 0;
}

PackedPicture packed_picture_read(const char *path, const char **fault) {
    PackedPicture picture = {0};
    FILE *file = fopen(path, "rb");
    if (!file) {
        *fault = "the file is not there";
        return picture;
    }
    uint8_t head[NEWER_HEAD] = {0};
    long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : 0;
    rewind(file);
    uint32_t start = 0;
    uint64_t needed = 0;
    if (size > HEAD && fread(head, 1, size < NEWER_HEAD ? HEAD : NEWER_HEAD, file) >= HEAD && memcmp(head, "DDS ", 4) == 0)
        start = find_form(head, (uint64_t)size, &picture.form);
    uint32_t height = read32(head + 12), width = read32(head + 16), levels = read32(head + 28);
    if (start && width && height && width <= LARGEST && height <= LARGEST && levels <= MOST_LEVELS) {
        picture.width = (int32_t)width;
        picture.height = (int32_t)height;
        picture.levels = levels ? (int32_t)levels : 1;
        for (int32_t i = 0, w = picture.width, h = picture.height; i < picture.levels; i++, w = half(w), h = half(h)) {
            needed += packed_level_bytes(picture.form, w, h);
            if (w == 1 && h == 1)
                picture.levels = i + 1;
        }
    }
    if (!needed)
        *fault = "no picture in a form this program reads";
    else if (needed + start > (uint64_t)size)
        *fault = "the file is cut off";
    else if (!(picture.file = malloc((size_t)size)))
        *fault = "no memory for it";
    else if (fseek(file, 0, SEEK_SET) != 0 || fread(picture.file, 1, (size_t)size, file) != (size_t)size)
        *fault = "the file cannot be read";
    fclose(file);
    picture.data = picture.file + start;
    if (*fault)
        packed_picture_free(&picture);
    return picture;
}

void packed_picture_free(PackedPicture *picture) {
    free(picture->file);
    *picture = (PackedPicture){0};
}

void packed_picture_drop_largest(PackedPicture *picture) {
    if (picture->levels < 2)
        return;
    picture->data += packed_level_bytes(picture->form, picture->width, picture->height);
    picture->width = half(picture->width);
    picture->height = half(picture->height);
    picture->levels--;
}

// ---- Unpacking, for a card that cannot -----------------------------------------------------------------------------------------------

static void colours_of(const uint8_t *from, bool may_be_clear, uint8_t colours[4][4]) {
    uint32_t ends[2] = {from[0] | (uint32_t)from[1] << 8, from[2] | (uint32_t)from[3] << 8};
    for (int i = 0; i < 2; i++) {
        uint32_t red = ends[i] >> 11, green = ends[i] >> 5 & 63, blue = ends[i] & 31;
        colours[i][0] = (uint8_t)(red << 3 | red >> 2);
        colours[i][1] = (uint8_t)(green << 2 | green >> 4);
        colours[i][2] = (uint8_t)(blue << 3 | blue >> 2);
        colours[i][3] = 255;
    }
    bool three = may_be_clear && ends[0] <= ends[1];
    for (int c = 0; c < 4; c++) {
        int a = colours[0][c], b = colours[1][c];
        colours[2][c] = (uint8_t)(three ? (a + b) / 2 : (2 * a + b) / 3);
        colours[3][c] = (uint8_t)(three ? 0 : (a + 2 * b) / 3);
    }
}

static void unpack_block(PackedForm form, const uint8_t *from, uint8_t dots[BLOCK_DOTS][4]) {
    uint8_t colours[4][4], alphas[8] = {0};
    uint64_t alpha_numbers = 0;
    if (form == PACKED_BC3) {
        alphas[0] = from[0], alphas[1] = from[1];
        bool eight = alphas[0] > alphas[1];
        for (int i = 2; i < 8; i++)
            alphas[i] = (uint8_t)(eight ? ((8 - i) * alphas[0] + (i - 1) * alphas[1]) / 7
                                  : i < 6 ? ((6 - i) * alphas[0] + (i - 1) * alphas[1]) / 5 : i == 6 ? 0 : 255);
        for (int i = 0; i < 6; i++)
            alpha_numbers |= (uint64_t)from[2 + i] << 8 * i;
        from += 8;
    }
    colours_of(from, form == PACKED_BC1, colours);
    uint32_t numbers = read32(from + 4);
    for (int i = 0; i < BLOCK_DOTS; i++) {
        memcpy(dots[i], colours[numbers >> 2 * i & 3], 4);
        if (form == PACKED_BC3)
            dots[i][3] = alphas[alpha_numbers >> 3 * i & 7];
    }
}

static void unpack(PackedForm form, const uint8_t *from, int32_t width, int32_t height, uint8_t *to) {
    for (int32_t top = 0; top < height; top += 4)
        for (int32_t left = 0; left < width; left += 4, from += form == PACKED_BC1 ? 8 : 16) {
            uint8_t dots[BLOCK_DOTS][4];
            unpack_block(form, from, dots);
            for (int32_t i = 0; i < BLOCK_DOTS; i++)
                if (left + i % 4 < width && top + i / 4 < height)
                    memcpy(to + ((top + i / 4) * width + left + i % 4) * 4, dots[i], 4);
        }
}

void packed_picture_dots(const PackedPicture *picture, uint8_t *dots) {
    if (picture->form == PACKED_NOT)
        memcpy(dots, picture->data, (size_t)packed_level_bytes(PACKED_NOT, picture->width, picture->height));
    else
        unpack(picture->form, picture->data, picture->width, picture->height, dots);
}
