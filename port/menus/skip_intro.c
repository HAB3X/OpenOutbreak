/* The setting skip_intro: no logos at the start, in File 2 no notices and no opening film, and no splash. What the game loads behind them it loads
   all the same. */
#include "task.h"
#include "menus_title_screen_types.h"

void game_run_boot_sequence(Task *t);
void game_run_splash_screen(TitleWork *w);
#ifdef VERSION_F2
extern s16 gBootNoticeScreen[];
enum { CHECKS_DATA = 6 };
#endif
s32 skips_intro(void);                  /* platform/player.c */

enum { FIRST_LOGO = 7, LAST_LOGO = 9, SPLASH_SHOWS = 1 };       /* Task.sub; TitleWork.step */

/* Each logo is at its last picture. All three pass in one step, because the third has a white ground that would flash. */
void run_boot_sequence(Task *t) {
#ifdef VERSION_F2
    if (skips_intro() && t->sub == CHECKS_DATA) {
        gBootNoticeScreen[0] = 0;               /* the warning of violence would only flash by */
    }
#endif
    while (skips_intro() && t->sub >= FIRST_LOGO && t->sub <= LAST_LOGO) {
        t->count = 1;
        game_run_boot_sequence(t);
    }
    game_run_boot_sequence(t);
}

void run_splash_screen(TitleWork *w) {
    if (skips_intro() && w->step == SPLASH_SHOWS) {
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
