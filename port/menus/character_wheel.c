/* The wheel where a character is chosen. On the disc it turns for eight steps, and only then the next character is there and the next press counts. Here the
   game turns it all the way at the press, and the small figures slide after it: a press while they slide counts at once. In original mode it is the disc's. */
#include "menus_title_screen_types.h"
#include "ctrl_bits.h"

#ifdef VERSION_F2
#define RUN_CHARACTER_STEP run_character_stepF2
#define GAME_RUN_CHARACTER_STEP game_run_character_stepF2
#else
#define RUN_CHARACTER_STEP run_character_step
#define GAME_RUN_CHARACTER_STEP game_run_character_step
#endif
void GAME_RUN_CHARACTER_STEP(TitleWork *w, SelectWork *s);
s32 our_pages_open(void);                       /* platform/player.c: not in original mode, nor for a script */

enum { OPENS = 0, READY = 1, TURNS = 2, LONGEST_TURN = 20, HELD_SPACING = 4 };          /* SelectWork.sel; steps */
enum { FIRST_HIGHLIGHT = 128, FIRST_FIGURE = 137, FIGURES = 9, LEFT_OF_SCREEN = -40, RIGHT_OF_SCREEN = 680, HALF_WAY = 320 };
#define CLOSE_ENOUGH 1.0f
#define STAYS_A_STEP 0.55f
#define SIDEWAYS (CTRL_MENU_LEFT | CTRL_MENU_RIGHT)

static f32 behind[FIGURES];                     /* how far each figure still is from its place */
static s16 moved[2 * FIGURES];                  /* what was added for the picture: the highlights, then the figures */
static s32 since_turn;

static void take_back(SelectWork *s) {
    s32 i;

    for (i = 0; i < 2 * FIGURES; i++) {
        s->elems[FIRST_HIGHLIGHT + i].bx -= moved[i];
        moved[i] = 0;
    }
}

/* One that leaves at a side comes in at the other. */
static f32 way_from(s32 before, s32 now) {
    if (before - now > HALF_WAY) {
        return LEFT_OF_SCREEN - now;
    }
    return now - before > HALF_WAY ? RIGHT_OF_SCREEN - now : before - now;
}

static void move(SelectWork *s, s32 i, f32 by) {
    moved[i] = by;
    s->elems[FIRST_HIGHLIGHT + i].bx += moved[i];
}

void RUN_CHARACTER_STEP(TitleWork *w, SelectWork *s) {
    s16 before[FIGURES];
    s32 was = s->sel;
    u16 nav = s->nav;
    s32 i;

    if (!our_pages_open()) {
        GAME_RUN_CHARACTER_STEP(w, s);
        return;
    }
    if (was == OPENS) {
        for (i = 0; i < FIGURES; i++) {
            behind[i] = moved[i] = moved[FIGURES + i] = 0;
        }
    }
    for (i = 0; i < FIGURES; i++) {
        before[i] = s->elems[FIRST_FIGURE + i].bx;
    }
    take_back(s);
    /* A held direction goes on by itself, but no faster than one can follow. */
    if (++since_turn < HELD_SPACING && !(s->pressed & SIDEWAYS)) {
        s->nav &= ~SIDEWAYS;
    }
    GAME_RUN_CHARACTER_STEP(w, s);
    if (was == READY && s->sel == TURNS) {
        s16 blink = s->blink;

        for (i = 0; i < LONGEST_TURN && s->sel == TURNS; i++) {
            GAME_RUN_CHARACTER_STEP(w, s);
        }
        s->blink = blink;
        since_turn = 0;
        for (i = 0; i < FIGURES; i++) {
            behind[i] = way_from(before[i], s->elems[FIRST_FIGURE + i].bx);
        }
    }
    s->nav = nav;
    for (i = 0; i < FIGURES; i++) {
        behind[i] *= STAYS_A_STEP;
        if (behind[i] < CLOSE_ENOUGH && behind[i] > -CLOSE_ENOUGH) {
            behind[i] = 0;
        }
        move(s, FIGURES + i, behind[i]);
    }
    if (w->cursor >= 0 && w->cursor < FIGURES) {        /* the blue figure behind the chosen one goes with it */
        move(s, w->cursor, behind[w->cursor]);
    }
}
