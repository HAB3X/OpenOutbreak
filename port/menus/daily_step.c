/* DAILY CHALLENGE, behind a key of SCENARIO SELECT. Our page (pages/daily.c) says what the day brings. When the player starts it, the menus' record is filled
   as the steps after this one would have done, and the screen leaves as it does after DIFFICULTY. The card was read before this screen, so what is
   earned has its place. */
#include "title_decls.h"
#include "ctrl_bits.h"
#include "port/menus/menus.h"
#include "port/menus/select_work.h"

enum { WHEEL_READY = 1, DAY_PARTNERS = 2 };             /* SelectWork.sel */
enum { FADE_AWAY = 7, FADE_FRAMES = 0x14, FILM_FRAMES = 5, SOUND_OK = 4 };
#define SQUARE 0x100                                    /* in SelectWork.pressed */
static enum { NOT_LEAVING, FADES, FILM_ENDS } leaving;
static s32 frames;

void request_bank_twelve_sound_by_event(s32 id);
void configure_stream_channel_level_ramp(s32 channel, s32 level, s32 frames);
void AreaFade_Start(s32 kind);
void Fade_ResetAll(void);
void Movie_Destroy(void);
void Frame_RunSystemFrames(s32 count);
void Title_LeaveSelectScreen(TitleWork *w);
s32 func_0034B080(s32 scenario);                        /* its place in the game's own list */
s32 our_pages_open(void);                               /* platform/player.c */

/* pages/daily.c. 0: the player's own character, then the partners */
s32 daily_scenario(void);
s32 daily_character(s32 i);
s32 daily_difficulty(void);

#ifdef VERSION_F2
#define scenario_step run_scenario_stepF2
#define game_scenario_step game_run_scenario_stepF2
void draw_scenario_stepF2(void);
void game_draw_scenario_stepF2(void);
#else
#define scenario_step run_scenario_step
#define game_scenario_step game_run_scenario_step
void draw_scenario_step(SelectWork *s);
void game_draw_scenario_step(SelectWork *s);
#endif
void game_scenario_step(TitleWork *w, SelectWork *s);

s32 daily_is_offered(void) {
    return our_pages_open() && gSelectWork->sel == WHEEL_READY && gSelectWork->timer2 == 0 && leaving == NOT_LEAVING;
}

static void fill_record(void) {
    s32 i;

    memset(&gBootInfo, 0, sizeof(gBootInfo));
    gBootInfo.scenario = daily_scenario();
    gBootInfo.file = func_0034B080(gBootInfo.scenario);
    gBootInfo.difficulty = daily_difficulty();
    gBootInfo.playerCount = 1;
    gBootInfo.playerCharacter[0] = daily_character(0);
    gBootInfo.partnerCount = DAY_PARTNERS;
    for (i = 0; i < DAY_PARTNERS; i++) {
        gBootInfo.partnerCharacter[i] = daily_character(i + 1);
    }
}

static void leave(TitleWork *w) {
    if (--frames > 0) {
        return;
    }
    if (leaving == FADES) {
        Movie_Destroy();
        leaving = FILM_ENDS;
        frames = FILM_FRAMES;
        return;
    }
    leaving = NOT_LEAVING;
#ifdef VERSION_F2
    unregister_render_callback(draw_scenario_stepF2);
#endif
    Frame_RunSystemFrames(3);
    Fade_ResetAll();
    Title_LeaveSelectScreen(w);
    w->launch = 1;
}

static void draw_it(SelectWork *s) {
#ifdef VERSION_F2
    /* the game's frame draws it by itself */
#else
    draw_scenario_step(s);
#endif
}

void scenario_step(TitleWork *w, SelectWork *s) {
    static s32 page_was_opened;

    if (leaving != NOT_LEAVING) {
        s->idle = 0;
        leave(w);
        if (leaving != NOT_LEAVING) {
            draw_it(s);
        }
        return;
    }
    if (pages_are_up()) {
        s->idle = 0;
        draw_it(s);
        return;
    }
    if (page_was_opened) {
        page_was_opened = 0;
        if (pages_end() == PAGES_DAILY) {
            fill_record();
            configure_stream_channel_level_ramp(0, 0, FADE_FRAMES);
            AreaFade_Start(FADE_AWAY);
            leaving = FADES;
            frames = FADE_FRAMES;
        }
        draw_it(s);
        return;
    }
    if (daily_is_offered() && (s->pressed & SQUARE)) {
        request_bank_twelve_sound_by_event(SOUND_OK);
        pages_end();
        page_was_opened = 1;
        pages_open_daily();
        draw_it(s);
        return;
    }
    game_scenario_step(w, s);
}

#ifdef VERSION_F2
void draw_scenario_stepF2(void) {
    if (pages_are_up()) {
        pages_draw();
    } else {
        game_draw_scenario_stepF2();
    }
}
#else
void draw_scenario_step(SelectWork *s) {
    if (pages_are_up()) {
        pages_draw();
    } else {
        game_draw_scenario_step(s);
    }
}
#endif
