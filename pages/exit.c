// EXIT, the main menu's last row: the word, put together from letters of the menu's other words, and the question before the program ends.
#include <stddef.h>

#include "../platform/player.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "pages.h"
#include "parts.h"
#include "question.h"

void GAME_CALL g_pages_draw_exit(int32_t x, int32_t y, int32_t colour) {
    // E, X and T of EXTRA, and between them the I of COLLECTION
    static const DiscPiece letters[] = {{"demo_com.tex", 6, 390, 456, 18, 20}, {"demo_com.tex", 6, 408, 456, 14, 20}, {"demo_com.tex", 6, 354, 456, 5, 20}, {"demo_com.tex", 6, 422, 456, 13, 20}},
                       before_e = {"demo_com.tex", 6, 390, 456, 5, 20};       // the soft edge where the word begins; turned round it ends the word
    float at = (float)x;
    for (unsigned i = 0; i < COUNT(letters); i++) {
        draw_piece(&letters[i], (Box){at, (float)y, letters[i].width, letters[i].height}, (uint32_t)colour, 1, TURNED_NOT);
        at += (float)letters[i].width;
    }
    draw_piece(&before_e, (Box){at, (float)y, before_e.width, before_e.height}, (uint32_t)colour, 1, TURNED_ACROSS);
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
