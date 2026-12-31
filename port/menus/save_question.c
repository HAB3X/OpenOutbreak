/* The memory card's screens: their question, Yes or No, and their messages (save_screens.c). */
#include "task.h"
#include "menus_title_screen_types.h"
#include "menus_collection_f1_decls.h"
#include "src/engine/memory_cards/save_work.h"
#include "mcjob.h"
#include "port/menus/menus.h"
#include "port/menus/select_work.h"
#include "port/play/play.h"

#define gTitleWork D_0023BE34
extern TitleWork *gTitleWork;
extern DemoScreenWork *gDemoWork;
void Title_RunTaskStep(Task *t);
void run_boot_task(Task *t);

enum { LETTER = 20, LINE = 22, YES = 4, NO = 5, SLASH = 6, LABELS_GROUP = CARD_MSG_MENU_LABELS };
enum { BESIDE = 6, ABOVE = 4, SELECT_LEAVES = 12 };
#ifdef VERSION_F2
#define SAVED_OPTIONS_PAGE gDemoWork->data              /* SAVE/LOAD, and the list it belongs to */
#define OPTIONS_LIST_WORK gDemoWork->optionMenu
enum { BOOT_CARD_CHECK = 3 };
#else
#define SAVED_OPTIONS_PAGE gDemoWork->settings
#define OPTIONS_LIST_WORK gDemoWork->option
enum { BOOT_CARD_CHECK = 4 };
#endif

/* The card's screens run inside others and leave their record behind, so the screen around them says whether they are up. */
s32 save_screen_runs(void) {
    TitleWork *w = gTitleWork;
    SelectWork *select = gSelectWork;

    if (results_are_saved()) {
        return 1;
    }
    if (tcb_w[4].state == TASK_FREE) {
        return tcb_w[0].state != TASK_FREE && tcb_w[0].fn == run_boot_task && tcb_w[0].step == 1 && tcb_w[0].sub == BOOT_CARD_CHECK;
    }
    if (tcb_w[4].fn != Title_RunTaskStep || w == NULL || w->state != 2) {
        return 0;
    }
    switch (w->chosenEntry) {
    case 0:
#ifdef VERSION_F2
        return w->sub == 5 && w->step == 1 && w->savedChoice == 1 && select->state == 2;         /* CONTINUE */
    case 2:
        return collection_saves() || convert_uses_save();
#else
        return w->sub == 5 && w->step == 1 && (select->state == 2 || select->state == 4);
    case 2:
        return w->sub == 2 && gCollectionMenuState[1] == 9;
#endif
    case 4:
        return w->sub == 3 || (w->sub == 1 && OPTIONS_LIST_WORK.step == 5 && OPTIONS_LIST_WORK.cursor == 4 &&
                               (SAVED_OPTIONS_PAGE.step == 5 || SAVED_OPTIONS_PAGE.step == 7));
    }
    return 0;
}

s32 save_screen_asks(void) { return gSaveScreenWork->yesNo && gSaveScreenWork->msg != 0; }

s32 find_save_question(void) {
    SaveScreenWork *w = gSaveScreenWork;
    char **line;
    char **labels;
    s32 x;
    s32 y;
    s32 middle;
    s32 end;

    if (!save_screen_runs()) {
        return 0;
    }
    if (!save_screen_asks()) {
        /* A message, which any button ends */
        point_menu(CARD_MESSAGES + w->msg, MENU_READY, 0, 0, PAD_CIRCLE);
        return 1;
    }
    /* The words follow the message's last line, one letter on. */
    y = w->y - LINE;
    x = w->x;
    for (line = get_card_message_group(w->msg); *line != NULL; line++) {
        x = w->x + text_width(*line, LETTER);
        y += LINE;
    }
    labels = get_card_message_group(LABELS_GROUP);
    x += LETTER;
    middle = x + text_width(labels[YES], LETTER) + text_width(labels[SLASH], LETTER) / 2;
    end = middle + text_width(labels[SLASH], LETTER) / 2 + text_width(labels[NO], LETTER);
    point_menu(CARD_MESSAGES + w->msg, MENU_READY, 0, 0, 0);
    point_question(1, w->cursor);
    point_place(0, x - BESIDE, y - ABOVE, middle - x + BESIDE, LETTER + 2 * ABOVE, POINT_ROW, PAD_CIRCLE, 1);
    point_place(1, middle, y - ABOVE, end - middle + BESIDE, LETTER + 2 * ABOVE, POINT_ROW, PAD_CIRCLE, 1);
    return 1;
}

void mark_save_question(s32 item) {
    if (gSaveScreenWork->cursor != item) {
        gSaveScreenWork->cursor = item;
        Sound_PlayCursor();
    }
}

/* Going back from a question leads to the page it came from, and asks nothing more. The game itself goes on from No with another question,
   "leave without saving?", and from No there with the first again. */
s32 back_from_save_question(void) {
    TitleWork *w = gTitleWork;

    if (!save_screen_asks() || tcb_w[4].state == TASK_FREE || play_runs()) {
        mark_save_question(1);                          /* the check at the start and the results have no page to go back to */
        return PAD_CIRCLE;
    }
    gSaveScreenWork->yesNo = 0;
    switch (w->chosenEntry) {
    case 0:
        gSelectWork->state = SELECT_LEAVES;              /* from loading before a scenario, to the main menu */
        break;
    case 4:
        if (w->sub == 3) {
            w->sub = 1;                                 /* from saving on the way out of OPTIONS, to its list */
            OPTIONS_LIST_WORK.step = 0;
        } else {
            SAVED_OPTIONS_PAGE.step = 2;                /* to SAVE/LOAD */
        }
        break;
    default:
        mark_save_question(1);
        return PAD_CIRCLE;
    }
    Sound_PlayCursor();
    return 0;
}

/* For the testers' lists: one of the save screens' questions, while a message of theirs is up. */
void port_ask_save_question(s32 message) {
    if (save_screen_runs()) {
        gSaveScreenWork->msg = message;
        gSaveScreenWork->question = 0;
        gSaveScreenWork->yesNo = 1;
        gSaveScreenWork->cursor = 1;
    }
}
