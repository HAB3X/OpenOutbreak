/* DATA CONVERT, the second row behind COLLECTION. What is unlocked in one game's collection comes to the other: from OUTBREAK to FILE 2, or from FILE 2 to
   OUTBREAK. Both only add. File 1's save is found by itself, beside File 2's (platform/card_folder.c). The way to OUTBREAK writes into it, so between the
   player's Yes and the writing all of File 1's saves are copied into its back-ups. Without a whole copy nothing is written. */
#include "menus_title_screen_types.h"
#include "collection.h"
#include "mcjob.h"
#include "src/engine/memory_cards/save_work.h"
#include "port/menus/menus.h"

#define gTitleWork D_0023BE34
extern TitleWork *gTitleWork;
s32 other_saves_are_copied(void);                       /* platform/memory_card.c */
s32 game_SaveScreen_Rewrite(SaveScreenWork *w);
void request_bank_twelve_sound_by_event(s32 id);
void McActStopSet(s32 result);

extern MenuText2 gToFile1Picture[], gToFile2Picture[];  /* the two choices, with the names of both games */

enum { TO_FILE_1, TO_FILE_2 };                          /* CollectionWork.sel */
enum { CONVERT_CHOOSING = 2, CARD_READS = 4, CARD_SAVES };         /* TitleWork.step */
enum { SCREEN_RUNS = 5, ROW_COLLECTION = 0 };           /* TitleWork.sub and .cursor */
enum { ASKS_TO_OVERWRITE = 2, WRITES };                 /* SaveScreenWork.step of the way to OUTBREAK */

static s32 convert_is_open(void) {
    return gTitleWork->state == 2 && gTitleWork->chosenEntry == 2 && gTitleWork->sub == SCREEN_RUNS && gTitleWork->cursor != ROW_COLLECTION;
}

/* The step after Yes has only ordered the writing; it begins later. */
s32 SaveScreen_Rewrite(SaveScreenWork *w) {
    s32 asked = w->step == ASKS_TO_OVERWRITE;
    s32 runs = game_SaveScreen_Rewrite(w);

    if (asked && w->step == WRITES && !other_saves_are_copied()) {
        McActStopSet(0);
        w->msg = CARD_MSG_SAVE_FAILED;
        w->step = SAVE_STEP_ERROR;
        w->error = 1;
    }
    return runs;
}

s32 convert_uses_save(void) {
    return convert_is_open() && (gTitleWork->step == CARD_READS || gTitleWork->step == CARD_SAVES);
}

static void give_choice(s32 item, MenuText2 *picture) {
    point_place(item, picture->x, picture->y, picture->w, picture->h, POINT_ROW, PAD_CIRCLE, 1);
}

s32 find_convert(void) {
    if (!convert_is_open()) {
        return 0;
    }
    point_menu(DATA_CONVERT, gTitleWork->step == CONVERT_CHOOSING ? MENU_READY : MENU_BUSY, 0, 0, 0);
    give_choice(TO_FILE_1, gToFile1Picture);
    give_choice(TO_FILE_2, gToFile2Picture);
    return 1;
}

void mark_convert(s32 item) {
    if (gCollectionWork->sel != item) {
        gCollectionWork->sel = item;
        request_bank_twelve_sound_by_event(SOUND_MOVE);
    }
}
