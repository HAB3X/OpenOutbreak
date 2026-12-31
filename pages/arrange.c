// ARRANGE: the player puts the blocks of platform/blocks.h where they are wanted, with play behind. The blocks are drawn by the game's side as in play, each in a frame.
#include "arrange.h"

#include <math.h>
#include <stdio.h>

#include "../drawing/renderer.h"
#include "../input/input.h"
#include "../platform/blocks.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "pages.h"
#include "parts.h"

enum { MIDDLE_X = 320, HIGH = 448, MARGIN = 16, BESIDE = 4, FRAME = 4, NUDGE = 4, GROWS = 5, HEADING_Y = 196, NAME_Y = 226, KEYS_Y = 254, HEADING_WIDTH = 224, KEYS_WIDTH = 600 };
static const float CATCHES_MOUSE = 8, CATCHES_KEYS = 3;
static const char *const words[BLOCKS] = {"You", "Allies", "FPS Counter"};

static int32_t chosen;
static struct { bool any, now; float x, y; Box from; } carried;          // where in the block the mouse holds it, and the block as it was: the pointer knows it by that

static void next(void) {
    for (int32_t i = 0; i < BLOCKS; i++) {
        chosen = (chosen + 1) % BLOCKS;
        if (block_is_on(chosen))
            return;
    }
}

static void open(void) {
    carried.any = false;
    chosen = BLOCKS - 1;
    next();
}

// The nearest of the places that hold a block fast, or where it is.
static float caught(float at, const float *holds, int32_t count, float reach) {
    float nearest = at;
    for (int32_t i = 0; i < count; i++)
        if (fabsf(holds[i] - at) < reach) {
            reach = fabsf(holds[i] - at);
            nearest = holds[i];
        }
    return nearest;
}

static void move_to(float x, float y, float reach) {
    enum { HOLDS = 3 + 4 * (BLOCKS - 1) };       // both edges and the middle; and beside each other block, and in line with it
    Box b = block_box(chosen);
    float left = renderer_left_edge(), right = 2 * MIDDLE_X - left;
    float across[HOLDS] = {left + MARGIN, right - MARGIN - b.width, MIDDLE_X - b.width / 2}, down[HOLDS] = {MARGIN, HIGH - MARGIN - b.height, (HIGH - b.height) / 2};
    int32_t holds = 3;
    for (int32_t i = 0; i < BLOCKS; i++) {
        Box other = block_box(i);
        if (i == chosen || !block_is_on(i) || other.width <= 0)
            continue;
        const float beside[] = {other.x, other.x + other.width - b.width, other.x + other.width + BESIDE, other.x - b.width - BESIDE};
        const float over[] = {other.y, other.y + other.height - b.height, other.y + other.height + BESIDE, other.y - b.height - BESIDE};
        for (int32_t k = 0; k < 4; k++, holds++) {
            across[holds] = beside[k];
            down[holds] = over[k];
        }
    }
    block_move(chosen, caught(x, across, holds, reach), caught(y, down, holds, reach));
}

static void press(uint16_t buttons) {
    if (buttons & (PAD_CROSS | PAD_CIRCLE)) {
        for (int32_t i = 0; i < BLOCKS; i++)
            block_keep(i);
        page_back();
        return;
    }
    if (carried.any)
        return;
    if (buttons & PAD_TRIANGLE) {
        next();
        page_sound(SOUND_OF_MOVING);
    }
    if (buttons & PAD_SELECT)
        block_reset(chosen);
    if (buttons & (PAD_L1 | PAD_R1))
        block_grow(chosen, buttons & PAD_R1 ? GROWS : -GROWS);
    if (buttons & (PAD_LEFT | PAD_RIGHT | PAD_UP | PAD_DOWN)) {
        Box b = block_box(chosen);
        move_to(b.x + (float)(NUDGE * (!!(buttons & PAD_RIGHT) - !!(buttons & PAD_LEFT))), b.y + (float)(NUDGE * (!!(buttons & PAD_DOWN) - !!(buttons & PAD_UP))), CATCHES_KEYS);
    }
}

void arrange_carry(int32_t which, float x, float y) {
    if (!carried.any) {
        chosen = which;
        carried.any = true;
        carried.from = block_box(which);
        carried.x = x - carried.from.x;
        carried.y = y - carried.from.y;
    }
    carried.now = true;
    move_to(x - carried.x, y - carried.y, CATCHES_MOUSE);
}

static void step(void) {
    if (carried.any && !carried.now)
        carried.any = false;
    carried.now = false;
}

static void draw(void) {
    const char *size = input_last_device() < FIRST_CONTROLLER ? "[+] [-] Size" : "{l1} {r1} Size";
    const KeyHint keys[] = {{"{up}{down}{left}{right} Move", 0}, {"{triangle} Next", PAD_TRIANGLE}, {size, 0}, {"{select} Reset", PAD_SELECT}, {"{cross} Done", PAD_CROSS}};
    char name[24];
    for (int32_t i = 0; i < BLOCKS; i++) {
        Box b = block_box(i);
        if (block_is_on(i) && b.width > 0)
            part_frame((Box){b.x - FRAME, b.y - FRAME, b.width + 2 * FRAME, b.height + 2 * FRAME}, i == chosen, 1);
    }
    part_heading("ARRANGE", MIDDLE_X, HEADING_Y, HEADING_WIDTH);
    snprintf(name, sizeof name, "%s  %d%%", words[chosen], (int)block_size(chosen));
    draw_words(name, MIDDLE_X, NAME_Y, WORDS_CENTRE, &PLAIN_WORDS, WHITE, 1);
    part_keys(keys, COUNT(keys), MIDDLE_X, KEYS_Y, KEYS_WIDTH);
}

static void places(void) {
    for (int32_t i = 0; i < BLOCKS; i++) {
        Box b = carried.any && i == chosen ? carried.from : block_box(i);
        if (!block_is_on(i) || b.width <= 0)
            continue;
        page_place(i, b.x, b.y, b.width, b.height, POINT_ROW, 0, 1);
        page_wheel(PAD_R1, PAD_L1);
        page_lifts();
    }
}

static void mark(int32_t item) {
    if (!carried.any)
        chosen = item;
}

const Page arrange_page = {"arrange", MODE_MENU, open, press, step, draw, places, mark, NULL};
