// How our own pages are drawn: pieces of the game's pictures, its letters, and plain boxes, by the same renderer as the game's menus. Places are in the
// dots that the menus count in, 640 across and 448 down, and may lie between two dots. In a wide picture they go on past both sides.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../drawing/lettering.h"

typedef struct Box { float x, y, width, height; } Box;

// A part of a picture on the disc.
typedef struct DiscPiece { const char *file; int16_t number, left, top, width, height; } DiscPiece;

typedef enum { TURNED_NOT, TURNED_ACROSS = 1, TURNED_DOWN = 2, ADDS_LIGHT = 4 } HowDrawn;      // the first two are mirrored that way

enum { WHITE = 0xFFFFFF };

// Everything drawn after this is as solid as this, 0 to 1: how a page comes and goes.
void draw_solidity(float solidity);
// `colour` is what the piece's own colours are multiplied by, 0xRRGGBB; `solid` from 0 to 1.
void draw_piece(const DiscPiece *piece, Box where, uint32_t colour, float solid, HowDrawn how);
void draw_box(Box where, uint32_t colour, float solid);
// From one colour at the left to the other at the right.
void draw_blend(Box where, uint32_t left, float left_solid, uint32_t right, float right_solid);

// Words in the game's letters. A key stands in { }, as in the tables of English lines, and looks as the player has chosen.
typedef struct WordsLook {
    WordStyle style;
    float size;                              // 1: as large as in the game's menus
} WordsLook;
extern const WordsLook PLAIN_WORDS, KEY_WORDS, HEADING_WORDS;
float words_width(const char *text, const WordsLook *look);
// `middle` is the height of the middle of the letters. `x` is their left end, their middle or their right end.
// For names that players give: one that is too long for its `room` ends in "...", or runs through it when `runs_for` steps are given.
void draw_name(const char *text, float x, float middle, float room, int32_t runs_for, const WordsLook *look, uint32_t colour);
void draw_words(const char *text, float x, float middle, WordSide side, const WordsLook *look, uint32_t colour, float solid);
// What players write themselves can be any length: what does not fit into `room` ends in three dots.
void draw_fitted(const char *text, float x, float middle, float room, WordSide side, const WordsLook *look, uint32_t colour);
