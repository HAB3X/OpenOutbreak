// PHOTO MODE, behind a row of PAUSE: the game stands still and the camera flies (port/play/photo.c). The picture is kept as the key for a screenshot does it,
// without the row of keys.
#include <stddef.h>

#include "../input/input.h"
#include "../platform/port.h"
#include "pages.h"
#include "parts.h"
#include "screenshot.h"

enum { MIDDLE_X = 320, FIRST_KEYS_Y = 392, KEYS_Y = 420, KEYS_WIDTH = 592, OUT_OF_PICTURE = 5 };       // steps until a picture without the keys is on the screen
static bool hides;
static int32_t until_taken;

void GAME_CALL g_port_photo(int32_t on);
void GAME_CALL g_port_photo_reset(void);

static void open(void) {
    hides = false;
    until_taken = 0;
    g_port_photo(true);
}

void photo_page_take(void) {
    if (!until_taken)
        until_taken = OUT_OF_PICTURE;
}

static void press(uint16_t buttons) {
    if (buttons & PAD_CROSS) {
        g_port_photo(false);
        page_back();
    } else if (buttons & PAD_CIRCLE) {
        photo_page_take();
    } else if (buttons & PAD_TRIANGLE) {
        hides = !hides;
    } else if (buttons & PAD_SELECT) {
        g_port_photo_reset();
    }
}

static void step(void) {
    if (until_taken && --until_taken == 0)
        screenshot_take();
}

static void draw(void) {
    static const KeyHint to_fly[] = {{"{photo_forward}{photo_left}{photo_back}{photo_right} Move", 0}, {"{photo:l1}{photo:r1} Height", 0}, {"{photo:up}{photo:down} Zoom", 0},
                                     {"{photo:left}{photo:right} Tilt", 0}},
                         others[] = {{"{photo:circle} Take Picture", 0}, {"{photo:triangle} Hide", 0}, {"{photo:select} Reset", 0}, {"{photo:cross} Back", 0}};
    static const KeyHint with_sticks[] = {{"Sticks Move", 0}, {"{photo:l1}{photo:r1} Height", 0}, {"{photo:up}{photo:down} Zoom", 0},
                                          {"{photo:left}{photo:right} Tilt", 0}};
    bool sticks = input_last_device() >= FIRST_CONTROLLER;
    if (hides || until_taken)
        return;
    part_keys(sticks ? with_sticks : to_fly, sticks ? COUNT(with_sticks) : COUNT(to_fly), MIDDLE_X, FIRST_KEYS_Y, KEYS_WIDTH);
    part_keys(others, COUNT(others), MIDDLE_X, KEYS_Y, KEYS_WIDTH);
}

static void places(void) {}
static void mark(int32_t item) { (void)item; }

const Page photo_page = {"photo", MODE_PHOTO, open, press, step, draw, places, mark, NULL};
