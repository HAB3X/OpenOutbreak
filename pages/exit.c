// EXIT, the main menu's last row: the word, put together from letters of the menu's other words, and the question before the program ends.
#include <stddef.h>

#include "../platform/player.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "pages.h"
#include "parts.h"
#include "question.h"

void GAME_CALL g_pages_draw_exit(int32_t x, int32_t y, int32_t colour) {
    // E and T of CHARACTER LOG, whose strokes are as thin as those of most words here. X is only in EXTRA and I in COLLECTION, which stand a dot
    // higher; the X is bolder, so it is drawn narrower. A soft edge begins the word and, turned round, ends it.
    static const struct { DiscPiece piece; float width; HowDrawn how; } letters[] = {
        {{"demo_com.tex", 6, 393, 455, 3, 20}, 3, TURNED_NOT}, {{"demo_com.tex", 6, 352, 384, 12, 20}, 12, TURNED_NOT}, {{"demo_com.tex", 6, 408, 455, 14, 20}, 12, TURNED_NOT},
        {{"demo_com.tex", 6, 354, 455, 5, 20}, 5, TURNED_NOT}, {{"demo_com.tex", 6, 339, 384, 12, 20}, 12, TURNED_NOT}, {{"demo_com.tex", 6, 393, 455, 3, 20}, 3, TURNED_ACROSS},
    };
    float at = (float)x;
    for (unsigned i = 0; i < COUNT(letters); i++) {
        draw_piece(&letters[i].piece, (Box){at, (float)y, letters[i].width, letters[i].piece.height}, (uint32_t)colour, 1, letters[i].how);
        at += letters[i].width;
    }
}

// A key and what it does, on a screen of the disc's: as the disc's own rows of keys are written there. `middle`: x is its middle, else its beginning.
// Answers where it begins, in the upper half, and how wide it is.
int32_t GAME_CALL g_pages_draw_hint(int32_t which, int32_t x, int32_t y, int32_t middle) {
    static const KeyHint hints[] = {{"{cross} Back", PAD_CROSS}, {"{square} Daily Challenge", PAD_SQUARE}};
    float wide = part_keys_width(hints[which].text), from = middle ? (float)x - wide / 2 : (float)x;
    part_keys(&hints[which], 1, from + wide / 2, (float)y, wide);
    return (int32_t)from << 16 | (int32_t)wide;
}

static void answered(bool yes) {
    if (yes)
        player_quits();
    else
        pages_leave(PAGES_DONE);
}

static void open(void) {
    static const Question quit = {"Quit to the desktop?", NULL, "Yes", "No", 0, false, answered};
    question_ask(&quit);
}

const Page exit_page = {"exit", MODE_MENU, open, question_press, NULL, question_draw, question_places, question_mark, NULL};
