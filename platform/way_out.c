#include "way_out.h"

#include "game_addresses.h"
#include "port.h"

#include <pthread.h>
#include <setjmp.h>
#include <stdatomic.h>

#include "../network/match.h"
#include "../network/sockets.h"

enum { LOOK = 100, LONGEST = 50 };                  // milliseconds between two looks, and how many of them a step may last. Counted in looks and not by
                                                    // the clock, so that a computer that was asleep does not end a match
static const uint32_t STEP_COUNTER = ADDRESS_D_0023BA98;    // the engine adds 1 for each picture it finishes
static jmp_buf main_loop;
static pthread_t game_thread, watcher;
static uint32_t stack_at_the_loop;
static atomic_bool in_a_match, closing;
static bool was_left;
static const char *why;

int32_t GAME_CALL g_run_system_frame_step(void);
int32_t GAME_CALL g_main(int32_t count, uint32_t arguments);
int32_t GAME_CALL g_port_was_left(void);

static void *watch(void *nothing) {
    uint32_t step = 0;
    int looks = 0;
    while (!closing) {
        network_rest(LOOK);
        uint32_t now = *(volatile uint32_t *)game_pointer(STEP_COUNTER);
        looks = in_a_match && now == step ? looks + 1 : 0;
        step = now;
        if (looks > LONGEST)
            game_leaves = 1;
    }
    return nothing;
}

// Called from the game's code only, where nothing of ours is half done.
static void leave(void) {
    if (!pthread_equal(pthread_self(), game_thread))         // the sound's own thread runs some of the game's code too
        return;
    game_leaves = 0;
    why = "a step of the game did not end";
    longjmp(main_loop, 1);
}

bool way_out_is_open(void) { return in_a_match && pthread_equal(pthread_self(), game_thread); }

void way_out_after_fault(void) {
    why = "the game used memory that is not there";
    longjmp(main_loop, 1);
}

int32_t GAME_CALL g_port_was_left(void) {
    bool answer = was_left;
    was_left = false;
    in_a_match = !answer && match_gate() != NULL;
    return answer;
}

void way_out_play(uint32_t arguments) {
    game_thread = pthread_self();
    game_when_leaving(leave);
    if (pthread_create(&watcher, NULL, watch, NULL) != 0)
        stop_program("the system gave no thread for the watcher");
    stack_at_the_loop = game_stack;
    if (setjmp(main_loop) == 0)
        g_main(1, arguments);
    log_line("the match: %s; back to the menus", why);
    game_stack = stack_at_the_loop;
    game_float_mode(true);
    was_left = true;
    for (;;)                                                 // the rest of the game's own main
        g_run_system_frame_step();
}

void way_out_close(void) {
    closing = true;
    pthread_join(watcher, NULL);
}
