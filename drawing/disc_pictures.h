// Pictures and letters straight from the player's disc, for the English words that are put together from them.
#pragma once

#include <stdint.h>

typedef struct Picture {
    int32_t width, height;
    uint8_t *dots;                   // red, green, blue, alpha; alpha 0x80 is full, as the game counts
} Picture;

Picture picture_new(int32_t width, int32_t height);      // all clear
void picture_free(Picture *picture);
static inline uint8_t *picture_dot(const Picture *picture, int32_t x, int32_t y) { return picture->dots + (y * picture->width + x) * 4; }

// A flat picture of the menus by its file (select.tex) and its number there. Read once, then kept.
const Picture *disc_picture(const char *file, int32_t number);
// Our own pages and signs are made for File 1's files. This is the number of the same picture on the disc that is played (port/pictures.tsv).
int32_t number_on_disc(const char *file, int32_t number_in_file_1);
// The letters the menus write with: 20 by 20 dots each, 2 bits a dot.
const uint8_t *disc_letters(void);
