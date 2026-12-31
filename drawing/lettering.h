// Words in the lettering of the game's own pictures: its letters, with the soft edge the menus give them, and its key plates.
#pragma once

#include <stdbool.h>

#include "disc_pictures.h"

typedef enum { WORDS_LEFT, WORDS_CENTRE, WORDS_RIGHT } WordSide;
typedef enum {
    LETTERS_TEXT,                    // the letters of the menus' text, each as wide as it is
    LETTERS_WIDE,                    // the wide ones of the same font
    LETTERS_SMALL,                   // the game's smallest, 8 dots high
} Letters;

typedef struct WordStyle {
    Letters letters;
    uint8_t colour[4], edge[4];      // red, green, blue, alpha; an edge with alpha 0 is none
    bool short_names, small_prompts; // for prompts where there is little room
} WordStyle;

enum { LINE_HEIGHT = 20, SMALL_LINE_HEIGHT = 10, PLATE_HEIGHT = 16, AFTER_PROMPT = 8, EDGE = 3 };

// A line of words. A prompt stands in { }, as in the tables of lines; it is drawn in the look that the player has chosen. The answer is how
// wide it is, its soft edge not counted. With `to` it is drawn there, its left end at x and the middle of its height at y.
int32_t words_line(Picture *to, int32_t x, int32_t y, const char *text, const WordStyle *style);

// Lays a part of one picture over another, whose colours stay where the part is clear.
void picture_lay(Picture *to, int32_t x, int32_t y, const Picture *from, int32_t left, int32_t top, int32_t width, int32_t height);
void dot_lay(uint8_t *dot, const uint8_t colour[4], int32_t cover);      // cover: 0 to 255
