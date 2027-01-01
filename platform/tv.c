// The TV. On the PS2 the screen refreshes 60 times a second (59.94) and tells the game each time; the game's speed hangs on it.
// Here a refresh happens whenever the game waits for one: the window shows the newest picture, and the time of a TV's refresh passes.
#include "port.h"

#include "../drawing/renderer.h"
#include "../input/input.h"
#include "events_file.h"
#include "full_speed.h"
#include "pace.h"
#include "sound_output.h"
#include "speed.h"
#include "streams.h"
#include "window.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum {
    GS_CSR = 0x12001000,         // the graphics chip's state
    ODD_FIELD = 1 << 13,         // which half of the picture's lines is shown
};
static const int64_t SECOND = 1000000000, REFRESH_NANOSECONDS = 16683350, LATE_BEYOND_CATCHING_UP = SECOND / 10;

int32_t GAME_CALL g_port_refreshes_left(void);          // port/drawing/frame.c

TvSettings tv_settings;
static uint32_t refreshes, handler;
static bool interlaced;

uint32_t tv_refreshes(void) { return refreshes; }

static int64_t now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * SECOND + t.tv_nsec;
}

static void wait_until(int64_t time) {
    int64_t left = time - now();
    if (left > 0)
        wait_for(left);
}

static void note_picture(int64_t wanted) {
    if (tv_settings.pace_from && game_step() >= tv_settings.pace_from)
        pace_note(now(), wanted);
}

static int64_t pace_began;
static uint32_t pace_refreshes;

void tv_print_pace(void) {
    if (pace_began)
        pace_print(REFRESH_NANOSECONDS, refreshes - pace_refreshes, now() - pace_began);
}

static double through_refresh(int64_t start) { return (double)(now() - start) / (double)REFRESH_NANOSECONDS; }

static PaceGuard guard;

static double wanted_spacing(FrameRate rate) { return pace_wanted(rate, window_refresh_rate(), (double)SECOND / REFRESH_NANOSECONDS); }

static void judge(const char *slow, int64_t apart) {
    int before = guard.level;
    pace_judge(&guard, slow != NULL, (double)apart / (double)REFRESH_NANOSECONDS, now());
    if (guard.level > before)
        log_line("pictures: fewer, because %s", slow ? slow : "it was too slow before");
    else if (guard.level < before)
        log_line("pictures: more, because it has kept up for a while");
}

// What this thread did while it waited for the screen or the card. Some drivers keep the processor turning meanwhile, which is not the game's work.
static int64_t waiting_work;

static void show(bool late) {
    int64_t before = thread_work();
    renderer_show(late);
    waiting_work += thread_work() - before;
}

// A picture that is due now, `part` of the way to this step. When the card is still busy it is left out: to wait would slow the game down. A card that may only
// wait for the screen is waited for, as long as the pictures come in time: that they do is what counts, and no card and no driver can be wrong about it.
static void show_picture(float part, int64_t due, int64_t apart) {
    static int64_t worked_before;
    // What other programs do is not counted: they make a picture late, but fewer pictures would not help.
    int64_t worked = thread_work() - waiting_work;
    bool waits = renderer_is_busy(), busy = waits && (!renderer_busy_while_it_waits() || now() - due > apart / 2), too_much_work = worked - worked_before > apart;
    worked_before = worked;
    judge(busy ? "the graphics card is too slow for so many" : too_much_work ? "the processor is too slow for so many" : NULL, apart);
    if (busy)
        return;
    int64_t before = thread_work();
    renderer_draw_between(part);
    if (waits)
        waiting_work += thread_work() - before;
    show(now() > due + apart / 2);
    note_picture(apart);
}

// The screen's refresh is the clock, `shows` of them for one of the TV's. Answers false when showing a picture did not wait for it, as when the window is
// hidden.
static bool show_with_screen(double spacing, StepTime step, int shows, int64_t start) {
    int pictures = (int)round(1 / spacing);
    int64_t apart = REFRESH_NANOSECONDS / shows;
    for (int i = 0, shown = -1; i < shows; i = pace_next(i, shows, through_refresh(start))) {
        int picture = i * pictures / shows;
        if (picture != shown)
            show_picture(pace_part(step, (double)(picture + 1) / pictures), start + i * apart, apart);
        else
            show(false);                                // the same again: only showing waits for the screen
        shown = picture;
    }
    return now() - start > REFRESH_NANOSECONDS / 2;
}

// The PC's clock counts, and pictures come between.
static void show_by_clock(double spacing, StepTime step, int64_t end) {
    int64_t apart = (int64_t)(spacing * (double)REFRESH_NANOSECONDS);
    static int64_t next;                                // when the next picture is due; it runs on from one refresh of the TV to the next
    if (next < end - 2 * REFRESH_NANOSECONDS || next > end + REFRESH_NANOSECONDS)
        next = end - REFRESH_NANOSECONDS;
    while (next < end) {
        wait_until(next);
        int64_t seen = now() + apart;                   // it is seen until the one after it comes
        show_picture(pace_part(step, 1 - (double)(end - seen) / (double)REFRESH_NANOSECONDS), next, apart);
        next += apart;
        if (next < now() - apart)
            next = now();
    }
    wait_until(end);
}

// Each step whole, or every second, third... one: as soon as all of it is drawn.
static void show_whole_steps(double spacing, StepTime step, int64_t due_since) {
    uint32_t steps = (uint32_t)round(spacing / 2);
    if (step.refresh == 0 && renderer_steps() % steps == 0)
        show_picture(1, due_since, (int64_t)(spacing * (double)REFRESH_NANOSECONDS));
}

// As on the PS2: each step's picture is drawn when the step is over (renderer.c), and shown at each refresh.
static bool show_as_on_ps2(StepTime step, int shows, int64_t start) {
    if (renderer_has_step() && step.refresh == step.refreshes - 1) {
        bool busy = renderer_is_busy() && !renderer_busy_while_it_waits();
        judge(busy ? "the graphics card is too slow for so many" : NULL, 2 * REFRESH_NANOSECONDS);
        renderer_leave_out(busy);
    }
    for (int i = 0; i < shows; i++) {
        renderer_show(false);
        note_picture(REFRESH_NANOSECONDS / shows);
    }
    return now() - start > REFRESH_NANOSECONDS / 2;
}

// Shows pictures until the TV's next refresh is due. The screen gives the time when it can; the clock does otherwise.
static void show_until_next_refresh(StepTime step) {
    static int64_t due;
    PictureSettings settings = picture_settings();
    static FrameRate rate_before;
    if (settings.frame_rate != rate_before)
        guard = (PaceGuard){0};
    rate_before = settings.frame_rate;
    double spacing = pace_spacing(wanted_spacing(settings.frame_rate), guard.level);
    bool smooth = renderer_has_step() && settings.frame_rate != RATE_30 && window_wants_pictures(), as_on_ps2 = !smooth && guard.level == 0;
    bool whole_steps = !smooth ? !as_on_ps2 && renderer_has_step() : spacing >= 2;
    int shows = window_can_be_seen() && settings.vsync != VSYNC_OFF ? pace_whole_refreshes(window_refresh_rate(), (double)SECOND / REFRESH_NANOSECONDS) : 0;
    int64_t start = now();
    if (due < start - LATE_BEYOND_CATCHING_UP)          // also the first time
        due = start;
    if (smooth || whole_steps)
        renderer_leave_out(true);                       // they show the step themselves
    if (shows && !whole_steps && pace_is_behind(due, start, REFRESH_NANOSECONDS)) {
        judge("the screen was not reached in time", (int64_t)(spacing * (double)REFRESH_NANOSECONDS));
        due = pace_due(due, now(), REFRESH_NANOSECONDS);
        return;
    }
    if (shows && !whole_steps && (smooth ? show_with_screen(spacing, step, shows, start) : show_as_on_ps2(step, shows, start))) {
        due = pace_due(due, now(), REFRESH_NANOSECONDS);
        return;
    }
    due += REFRESH_NANOSECONDS;
    if (whole_steps)
        show_whole_steps(spacing, step, due - REFRESH_NANOSECONDS);
    else if (smooth && !shows)
        show_by_clock(spacing, step, due);
    wait_until(due);
    if (!smooth && !whole_steps && !shows)
        show_as_on_ps2(step, 1, start);
}

// While the game's time passes faster, only some of the refreshes are seen and waited for: one of so many, or none.
static void hurry(StepTime step, int times) {
    static int passed;
    passed++;
    if (times && passed % times == 0)
        show_until_next_refresh(step);
    else
        renderer_leave_out(true);
}

// ---- Films, for tests: every picture that a screen with this many refreshes a second would show ----------------------------------

static FILE *film;
static int film_shows;                                  // in one refresh of the TV

void tv_film(const char *path, int rate) {
    if (film && fclose(film) != 0)
        stop_program("the film could not be written to its end");
    film = NULL;
    if (!path)
        return;
    film = fopen(path, "wb");
    film_shows = rate / 60;
    if (!film || film_shows < 1)
        stop_program("no film of %d pictures a second can be written to %s", rate, path);
}

// Without the real time and without a screen: the pictures of a rate that needs no screen are drawn all the same, so that tests of the game's state and of
// what pictures cost have them.
static void draw_unseen(StepTime step) {
    FrameRate rate = renderer_has_step() ? picture_settings().frame_rate : RATE_30;
    int shows = film ? film_shows : rate == RATE_120 ? 2 : 1, pictures = pace_pictures(rate, shows);
    for (int i = 0; i < shows; i++) {
        if (rate == RATE_60 || rate == RATE_120 || (film && rate != RATE_30))
            renderer_draw_between(pace_part(step, (double)(i * pictures / shows + 1) / pictures));
        if (film)
            renderer_film(film);
    }
    renderer_show(false);
}

// Which refresh of the present step this is.
static StepTime step_time(void) {
    static StepTime step;
    static uint32_t of_step;
    if (!renderer_has_step())
        return (StepTime){0, 1};
    if (of_step != renderer_steps()) {
        of_step = renderer_steps();
        step = (StepTime){0, g_port_refreshes_left()};
    } else {
        step.refresh++;
    }
    return step;
}

static void refresh(void) {
    input_clock(refreshes);
    events_file_at_refresh();
    window_take_events();
    StepTime step = step_time();
    if (tv_settings.pace_from && !pace_began && game_step() >= tv_settings.pace_from) {
        pace_began = now();
        pace_refreshes = refreshes;
    }
    int times = speed_now();
    if (tv_settings.real_time && !film && times != 1)
        hurry(step, times);
    else if (tv_settings.real_time && !film)
        show_until_next_refresh(step);
    else
        draw_unseen(step);
    refreshes++;
    sound_refresh();
    streams_refresh();
    steps_at_refresh();
    uint64_t state;
    memcpy(&state, game_pointer(GS_CSR), sizeof state);
    state ^= ODD_FIELD;
    memcpy(game_pointer(GS_CSR), &state, sizeof state);
    if (handler)
        call_game(handler, 2, 0, 0);       // 2: the refresh, as the PS2 numbers its interrupts
    if (tv_settings.last_step && game_step() >= tv_settings.last_step)
        end_run();
}

void GAME_CALL g_sceGsResetGraph(int32_t mode, int32_t interlace, int32_t tv, int32_t half_height) {
    (void)mode, (void)tv, (void)half_height;
    interlaced = interlace == 1;
}

// Waits for the next refresh. Answers which half of the lines comes: 0 even, 1 odd.
int32_t GAME_CALL g_sceGsSyncV(int32_t mode) {
    (void)mode;
    refresh();
    uint32_t state;
    memcpy(&state, game_pointer(GS_CSR), sizeof state);
    return interlaced ? (state & ODD_FIELD) != 0 : 1;
}

uint32_t GAME_CALL g_sceGsSyncVCallback(uint32_t function, int32_t stack) {
    (void)stack;
    uint32_t before = handler;
    handler = function;
    return before;
}

// CRI's own wait for a refresh, which on the PS2 also gives its reading and decoding jobs the time.
void GAME_CALL g_mwPlySwitchToIdle(void) { refresh(); }
