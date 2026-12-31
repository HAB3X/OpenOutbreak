/* The mouse on the results after a scenario (results_f1.c). The places are those of the game's own pictures. */
#include "game.h"
#include "sgltext.h"
#include "result_work.h"
#include "port/menus/menus.h"
#include "port/play/play.h"

enum { PHASE_RESULTS = 13, STEP_PAGES = 2, STEP_SAVES = 7, STEP_SAVES_ONLINE = 6 };         /* GameState.state and .step */
enum { ONLINE = 1 };                                                            /* get_session_mode_byte */
s32 get_session_mode_byte(void);
extern ResultWork *gResultWork;
enum { PAGES = 1, NOTES };                                                      /* SglText.state */

s32 results_are_up(void) {
    return play_runs() && gGame.state == PHASE_RESULTS && gGame.step == STEP_PAGES && gSglText != NULL;
}

/* After the results the game offers to save. After an online match its steps are others (GamePhase_ShowResultsOnline). */
s32 results_are_saved(void) {
    return play_runs() && gGame.state == PHASE_RESULTS && gGame.step == (get_session_mode_byte() == ONLINE ? STEP_SAVES_ONLINE : STEP_SAVES);
}

/* An online match has results of its own, with the other players on the first of three pages (results_players_f1.c). */
static s32 find_online_results(void) {
    enum { PAGES_RUN = 1, WORDS_Y = 398, WORDS_HEIGHT = 20 };

    if (!play_runs() || gGame.state != PHASE_RESULTS || gGame.step != STEP_PAGES || get_session_mode_byte() != ONLINE || gResultWork == NULL) {
        return 0;
    }
    point_menu(RESULTS, gResultWork->step == PAGES_RUN && gResultWork->holdFrames <= 0 ? MENU_READY : MENU_BUSY, PAD_UP, PAD_DOWN, 0);
    point_words(46, WORDS_Y, 127, WORDS_HEIGHT, POINT_BUTTON, PAD_TRIANGLE);
    point_place(0, 437, 398, 150, 29, POINT_BUTTON, PAD_CIRCLE, 1);             /* EXIT(SAVE) */
    return 1;
}

s32 find_results(void) {
    enum { SHOWN = 5, WORDS_Y = 398, WORDS_HEIGHT = 20 };

    if (find_online_results()) {
        return 1;
    }
    if (!results_are_up()) {
        return 0;
    }
    if (gSglText->state == NOTES) {
        point_menu(RESULTS, gSglText->step == 1 ? MENU_READY : MENU_BUSY, 0, 0, 0);
        point_place(0, 126, 64, 388, 304, POINT_BUTTON, PAD_CIRCLE, 1);         /* the note */
        return 1;
    }
    point_menu(RESULTS, gSglText->state == PAGES && gSglText->sub == 0 && gSglText->wait <= 0 ? MENU_READY : MENU_BUSY, PAD_UP, PAD_DOWN, 0);
    if (gSglText->step == 0) {
        point_words(46, WORDS_Y, 193, WORDS_HEIGHT, POINT_BUTTON, PAD_TRIANGLE);
        point_words(254, WORDS_Y, 74, WORDS_HEIGHT, POINT_BUTTON, PAD_CIRCLE);
    } else {
        point_words(46, WORDS_Y, 127, WORDS_HEIGHT, POINT_BUTTON, PAD_TRIANGLE);
        point_words(190, WORDS_Y, 74, WORDS_HEIGHT, POINT_BUTTON, PAD_CIRCLE);
        if (gSglText->nitems > SHOWN) {
            point_place(0, 566, 96, 32, 24, POINT_HELD, PAD_UP, 1);
            point_place(0, 566, 232, 32, 24, POINT_HELD, PAD_DOWN, 1);
        }
    }
    point_place(0, 437, 398, 150, 29, POINT_BUTTON, PAD_CIRCLE, 1);             /* EXIT(SAVE) */
    return 1;
}
