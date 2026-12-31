// The words in the game's pictures, in English, put together from the disc's own letters and signs. A picture is known by its dots;
// english/file1/pictures.toml says what changes. There are two ways:
// an edit changes the picture itself; a sign takes the place of one part of it as it is drawn, and may be wider than that part.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lettering.h"

typedef struct PictureBox { int16_t left, top, right, bottom; } PictureBox;       // the right column and the bottom row are outside

// What was under the words of the disc
typedef enum { GROUND_KEPT, GROUND_CLEAR, GROUND_PLAIN, GROUND_SAME } Ground;     // same: the ground at another place of this picture

typedef struct PicturePiece { const char *file; int16_t number; PictureBox box; } PicturePiece;      // a part of a picture on the disc

// What is written: words, or pieces one after another.
typedef struct PictureWords {
    const char *text;                // may have prompts in { }; a sign's may have several lines
    const PicturePiece *pieces;
    int16_t piece_count;
    WordStyle style;
    WordSide side;
} PictureWords;

typedef struct PictureEdit {
    PictureBox box;
    Ground ground;
    uint8_t plain[4];
    int16_t same_left, same_top;
    PictureWords words;
} PictureEdit;

// What the map or the open file has now, so that its row leaves no hole for a sign that is not there. The game's side says it (port/play/map_layout.c, file_keys.c).
enum { ROW_FLOORS = 1, ROW_LEVELS = 2, ROW_PAGES = 4 };
extern uint32_t row_has;

typedef struct PictureSign {
    PictureBox box;                  // the part of the picture that is drawn
    int16_t at;                      // only where it is drawn this far from the left, in the menus' 640; -1: everywhere
    int16_t place;                   // the edge that `side` names is put here instead; -1: it stays at the part's own
    int16_t room;                    // the most it may be wide, when it does not stand in a row of its own
    int16_t japanese[2];             // `place` and `room` for the Japanese words, which are longer; -1, -1: no other ones
    int16_t line;                    // not -1: it is added to the part, with the middle of its first line at this height of the screen
    int16_t down;                    // lower than the part by so much
    bool english_only;               // in Japanese the disc's part stays
    bool keys_only;                  // only while the keyboard and mouse are used; a controller sees the disc's part
    int16_t disc_words[2];           // where in the part the disc's own words begin and end, behind its button: in Japanese they stand after our
                                     // sign. 0, 0: they are English. -1, -1: there are none, or the sign shows in English only when it has any
    const char *own_japanese;        // or null: the whole sign in Japanese, in our letters, where the disc has no words that fit
    const char *also;                // or null: a second key for the same words in Japanese, where the player has a keyboard
    int16_t row;                     // the row it stands in, or -1. The signs of a row have one size
    uint8_t when;                    // 0: always. Else one of ROW_*: only then it has a place in its row
    PictureWords words;
} PictureSign;

// A row at the bottom of a screen. When it is all signs, they share the room between two places, with the same space between them.
typedef struct PictureRow {
    int16_t left, right;             // -1: other words of the game stand between; each sign has its place
    int16_t least;                   // the least space between two signs
} PictureRow;

typedef struct EnglishPicture {
    uint64_t key;                    // line_key of its dots, without the palette
    int32_t width, height;
    const char *file;                // on the disc, and which picture in it
    int32_t number;
    const PictureEdit *edits;
    const PictureSign *signs;
    const PictureRow *rows;
    int32_t edit_count, sign_count;
} EnglishPicture;
extern const EnglishPicture english_picture_list[];
extern const int32_t english_picture_count;

// What we know of the words in the picture with these dots, or null; null as well in original mode.
const EnglishPicture *english_picture_find(const uint8_t *dots, uint32_t size, int32_t width, int32_t height);
void english_picture_edit(const EnglishPicture *picture, Picture *colours);

// Whether the sign can show in this language: in Japanese only one that has a key and stands in the place of its part.
bool english_sign_can_show(const PictureSign *sign);
// The sign for a part of the picture that is drawn at `x`, or null.
const PictureSign *english_sign_find(const EnglishPicture *picture, const float from[2], const float to[2], float x);

// How a sign stands on the screen as the prompts are now, in the menus' 640 dots.
typedef struct SignLayout {
    WordStyle style;
    float x;                         // its left end; less than 0: the caller knows from the part's own place
    int32_t width;
    bool fits;
} SignLayout;
SignLayout english_sign_layout(const EnglishPicture *picture, const PictureSign *sign);
// Its picture. SIGN_EDGE dots of it on each side are only the letters' soft edge; one of them stays clear, for the smoothing at the sides.
enum { SIGN_EDGE = EDGE + 1 };
// `first` is where the middle of its first line is.
Picture english_sign_draw(const EnglishPicture *picture, const PictureSign *sign, const SignLayout *layout, int32_t *first);
