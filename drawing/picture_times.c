#include "picture_times.h"

#include <stdbool.h>
#include <stdio.h>
#include <time.h>

#include "../platform/port.h"
#include "graphics.h"

static uint32_t first_step;                     // 0: nobody asked
static uint32_t pictures, counted_from;         // the step at which counting began
static int32_t picture_width, picture_height;
static bool counting;
static double step_from, drawing_from;          // thread seconds
static double steps, drawing, card, card_before, slowest_card;

// This thread's own work: waiting, and what other programs do, is not in it.
static double thread_seconds(void) {
    struct timespec now;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now);
    return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

void picture_times_start(uint32_t step) { first_step = step; }

void picture_times_begin(void) {
    if (counting)
        drawing_from = thread_seconds();
}

void picture_times_end(const Graphics *graphics, int32_t width, int32_t height) {
    if (!first_step || game_step() < first_step)
        return;
    double now = thread_seconds();
    // The card finishes each picture before the next begins. Otherwise a slow one's pictures pile up, and their times count double.
    double card_now = graphics->card_seconds ? graphics->card_seconds() : 0;
    if (counting) {                             // the first picture only sets the clocks
        steps += now - step_from;
        drawing += now - drawing_from;
        card += card_now - card_before;
        if (card_now - card_before > slowest_card)
            slowest_card = card_now - card_before;
        picture_width = width;
        picture_height = height;
        pictures++;
    }
    if (!counting)
        counted_from = game_step();
    counting = true;
    card_before = card_now;
    step_from = thread_seconds();
}

void picture_times_print(const Graphics *graphics) {
    if (!pictures)
        return;
    uint32_t all_steps = game_step() > counted_from ? game_step() - counted_from : 1;
    printf("%u pictures of %d by %d in %u steps: a step of the game with its pictures takes %.2f ms of the processor, each picture %.2f of them", pictures,
           picture_width, picture_height, all_steps, steps * 1000 / all_steps, drawing * 1000 / pictures);
    if (graphics && graphics->card_seconds)
        printf("; the graphics card takes %.2f ms, at most %.2f, for a picture", card * 1000 / pictures, slowest_card * 1000);
    printf("\n");
}
