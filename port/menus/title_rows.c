/* The intro, the main menu and the two rows behind SINGLE PLAY, in File 2 behind COLLECTION too (title.c). */
#include "task.h"
#include "title_decls.h"
#include "port/menus/menus.h"

#define gTitleWork D_0023BE34
extern TitleWork *gTitleWork;
void request_bank_twelve_sound_by_event(s32 id);
void Title_SettleHighlight(TitleWork *w);

enum { TITLE_INTRO, TITLE_MAIN_MENU, TITLE_ENTRY };     /* TitleWork.state */
#ifdef VERSION_F2                                      /* TitleWork.sub in the intro: PRESS START; the others are films and the splash */
enum { INTRO_PRESS_START = 1 };
#else
enum { INTRO_PRESS_START = 2 };
#endif
enum { ENTRY_SINGLE_PLAY = 0, ENTRY_COLLECTION = 2 };   /* TitleWork.chosenEntry */
enum { MAIN_MENU_CHOOSING = 5, SINGLE_PLAY_CHOOSING = 2, FIRST_ROW = 4 };
enum { BESIDE = 12, ABOVE = 2 };                        /* how far a row reaches past its word: the rows meet */

static void give_rows(s32 name, s32 state, s32 count) {
    s32 i;

    point_menu(name, state, 0, 0, 0);
    for (i = 0; i < count; i++) {
        Sprite2D *word = &gTitleWork->items[FIRST_ROW + i];

        point_place(i, word->x - BESIDE, word->y - ABOVE, word->w + 2 * BESIDE, word->h + 2 * ABOVE, POINT_ROW, PAD_CIRCLE, 1);
    }
}

/* The splash with the logo, and the films that play when nobody touches a button. PRESS START is no film: there Escape has nothing to skip. */
s32 shows_film(void) {
    return gTitleWork->state == TITLE_INTRO && gTitleWork->sub != INTRO_PRESS_START;
}

/* The logos, the title's movies and PRESS START: a click anywhere is START. */
s32 find_intro(void) {
    if (gTitleWork->state != TITLE_INTRO) {
        return 0;
    }
    point_menu(INTRO, MENU_READY, 0, 0, PAD_START);
    return 1;
}

s32 find_title_rows(void) {
    TitleWork *w = gTitleWork;

    if (w->state == TITLE_MAIN_MENU && w->sub <= MAIN_MENU_CHOOSING) {
        give_rows(MAIN_MENU, w->sub == MAIN_MENU_CHOOSING ? MENU_READY : MENU_BUSY, w->entryCount);
        return 1;
    }
    if (w->state == TITLE_ENTRY && w->chosenEntry == ENTRY_SINGLE_PLAY && w->sub <= SINGLE_PLAY_CHOOSING) {
        give_rows(SINGLE_PLAY, w->sub == SINGLE_PLAY_CHOOSING ? MENU_READY : MENU_BUSY, 2);
        return 1;
    }
#ifdef VERSION_F2
    if (w->state == TITLE_ENTRY && w->chosenEntry == ENTRY_COLLECTION && w->sub <= SINGLE_PLAY_CHOOSING) {
        give_rows(COLLECTION_CHOICE, w->sub == SINGLE_PLAY_CHOOSING ? MENU_READY : MENU_BUSY, 2);
        return 1;
    }
#endif
    return 0;
}

void mark_title_row(s32 item) {
    TitleWork *w = gTitleWork;

    w->timer = 0;               /* the menu goes back by itself after a minute without a button */
    if (w->cursor == item) {
        return;
    }
#ifndef VERSION_F2                                      /* there the light follows the cursor by itself */
    if (w->state == TITLE_MAIN_MENU) {
        Title_SettleHighlight(w);
    }
#endif
    w->cursor = item;
    request_bank_twelve_sound_by_event(SOUND_MOVE);
}
