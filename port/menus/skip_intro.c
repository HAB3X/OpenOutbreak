/* The screens at the start: a press ends the logo or the splash that shows, and the setting skip_intro leaves out all of them, in File 2 the notices and
   the opening film too. What the game loads behind them it loads all the same. */
#include "task.h"
#include "menus_title_screen_types.h"

extern u32 gCtrl[];                     /* what is pressed this step */
void game_run_boot_sequence(Task *t);
void game_run_splash_screen(TitleWork *w);
#ifdef VERSION_F2
extern s16 gBootNoticeScreen[];
enum { CHECKS_DATA = 6 };
#endif
s32 skips_intro(void);                  /* platform/player.c, as the next: not in original mode, nor for a script */
s32 our_pages_open(void);

enum { FIRST_LOGO = 7, LAST_LOGO = 9, SPLASH_SHOWS = 1, ANY_BUTTON = 0xFFFF };       /* Task.sub; TitleWork.step */

static s32 is_pressed(void) { return our_pages_open() && (gCtrl[0] & ANY_BUTTON) != 0; }
static s32 logo_shows(const Task *t) { return t->sub >= FIRST_LOGO && t->sub <= LAST_LOGO; }

/* A logo whose count is 1 is at its last picture. With the setting all three pass in one step, because the third has a white ground that would flash. */
void run_boot_sequence(Task *t) {
#ifdef VERSION_F2
    if (skips_intro() && t->sub == CHECKS_DATA) {
        gBootNoticeScreen[0] = 0;               /* the warning of violence would only flash by */
    }
#endif
    while (skips_intro() && logo_shows(t)) {
        t->count = 1;
        game_run_boot_sequence(t);
    }
    if (logo_shows(t) && is_pressed()) {
        t->count = 1;
    }
    game_run_boot_sequence(t);
}

void run_splash_screen(TitleWork *w) {
    if (w->step == SPLASH_SHOWS && (skips_intro() || is_pressed())) {
        w->timer = 1;
    }
    game_run_splash_screen(w);
}

#ifdef VERSION_F2
void game_run_opening_film(TitleWork *w);
void Title_RestartAtSub1F2(TitleWork *w);

/* The film is over before it has begun: on to PRESS START. */
void run_opening_film(TitleWork *w) {
    if (skips_intro()) {
        Title_RestartAtSub1F2(w);
    } else {
        game_run_opening_film(w);
    }
}
#endif
