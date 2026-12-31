/* Two questions of the save screens make no sense on a PC: whether to format the memory card, and whether to create the save data that the
   player has just asked to save. Outside original mode the game gets the answer Yes and shows neither. Every other question is shown, and waits.

   The message on the screen tells which question it is. SaveScreenWork.question does not: only some of the questions set it, and the others leave
   what stood there before.

   The save folder never needs formatting (platform/memory_card.c), so that question comes only when the folder cannot be written. */
#include "common.h"
#include "mcjob.h"
#include "menu_ver.h"
#include "src/engine/memory_cards/save_work.h"
#include "port/menus/pointer.h"

s32 game_decide_button_pressed(SaveScreenWork *w);
s32 shows_as_on_disc(void);             /* platform/player.c */

static s32 is_answered(SaveScreenWork *w) {
    return w->yesNo && (w->msg == CARD_MSG_ASK_FORMAT || w->msg == CARD_MSG_ASK_CREATE) && !shows_as_on_disc();
}

s32 decide_button_pressed(SaveScreenWork *w) {
    if (is_answered(w)) {
        w->cursor = 0;
        return 1;
    }
    return game_decide_button_pressed(w);
}

#ifdef VERSION_F2       /* its drawings are not handed the record, and its page of options never saves by itself */
void game_draw_card_screen_message(void);
void game_draw_save_yes_no_choice(void);

void draw_card_screen_message(void) {
    if (!is_answered(gSaveScreenWork)) {
        game_draw_card_screen_message();
    }
}

void draw_save_yes_no_choice(void) {
    if (!is_answered(gSaveScreenWork)) {
        game_draw_save_yes_no_choice();
    }
}
#else
void game_draw_card_message(SaveScreenWork *w);
void game_draw_yes_no_choice(SaveScreenWork *w);
s32 game_SaveScreen_EnableAutoSave(SaveScreenWork *w);

/* This screen reads the button itself. */
s32 SaveScreen_EnableAutoSave(SaveScreenWork *w) {
    if (is_answered(w)) {
        w->cursor = 0;
        w->pressed |= PAD_OK;
    }
    return game_SaveScreen_EnableAutoSave(w);
}

void draw_card_message(SaveScreenWork *w) {
    if (!is_answered(w)) {
        game_draw_card_message(w);
    }
}

void draw_yes_no_choice(SaveScreenWork *w) {
    if (!is_answered(w)) {
        game_draw_yes_no_choice(w);
    }
}
#endif
