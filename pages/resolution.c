#include "resolution.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../drawing/renderer.h"
#include "../input/input.h"
#include "../platform/port.h"
#include "../platform/settings.h"
#include "../platform/window.h"
#include "../port/menus/pointer.h"
#include "pages.h"
#include "parts.h"

enum { MOST_SIZES = 6, NATIVE = 0, FIRST_SIZE = 1, NAME = 16 };
static const PictureSize sizes[SHAPE_OF_WINDOW][MOST_SIZES] = {
    [SHAPE_OF_TV] = {{640, 480}, {1024, 768}, {1280, 960}, {1600, 1200}, {2048, 1536}, {2880, 2160}},
    [SHAPE_16_9] = {{1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160}},
    [SHAPE_16_10] = {{1280, 800}, {1440, 900}, {1920, 1200}, {2560, 1600}, {3840, 2400}},
    [SHAPE_21_9] = {{1680, 720}, {2560, 1080}, {3440, 1440}, {5120, 2160}},
};
static PictureSize own;                              // the player's own, kept while another is looked at
static bool own_has_no_size;                         // it is chosen, but was not typed yet

// ---- The row -----------------------------------------------------------------------------------------------------------------------------------------------------

// Auto has the sizes of the shape that is closest to the window's.
static PictureShape listed_shape(PictureShape shape) {
    if (shape != SHAPE_OF_WINDOW)
        return shape;
    int32_t across, down;
    window_size(&across, &down);
    float window = down > 0 ? (float)across / (float)down : picture_shape_width(SHAPE_16_9);
    PictureShape nearest = SHAPE_OF_TV;
    for (int i = SHAPE_OF_TV; i < SHAPE_OF_WINDOW; i++)
        if (fabsf(picture_shape_width((PictureShape)i) - window) < fabsf(picture_shape_width(nearest) - window))
            nearest = (PictureShape)i;
    return nearest;
}

static int32_t count_of(PictureShape shape) {
    int32_t count = 0;
    while (count < MOST_SIZES && sizes[shape][count].across)
        count++;
    return count;
}

static int32_t place_of(PictureShape shape, PictureSize size) {
    for (int32_t i = 0; i < count_of(shape); i++)
        if (sizes[shape][i].across == size.across && sizes[shape][i].down == size.down)
            return i;
    return -1;
}

static void write_size(PictureSize size, char *to) { snprintf(to, NAME, "%dx%d", (int)size.across, (int)size.down); }
static void keep(PictureSize size) {
    char name[NAME];
    write_size(size, name);
    settings_keep("resolution", size.across ? name : "native");
    renderer_fit_window(false);
}

int32_t resolution_now(void) {
    PictureShape shape = listed_shape(picture_settings().shape);
    PictureSize now = picture_settings().resolution;
    int32_t place = place_of(shape, now), last = FIRST_SIZE + count_of(shape);
    return own_has_no_size ? last : !now.across ? NATIVE : place >= 0 ? FIRST_SIZE + place : last;
}

const char *const *resolution_words(void) {
    static char names[MOST_SIZES + 1][NAME];
    static const char *words[FIRST_SIZE + MOST_SIZES + 2];
    PictureShape shape = listed_shape(picture_settings().shape);
    int32_t count = count_of(shape);
    words[NATIVE] = "Native";
    for (int32_t i = 0; i < count; i++) {
        write_size(sizes[shape][i], names[i]);
        words[FIRST_SIZE + i] = names[i];
    }
    bool is_own = !own_has_no_size && resolution_now() == FIRST_SIZE + count;
    if (is_own)
        write_size(picture_settings().resolution, names[count]);
    words[FIRST_SIZE + count] = is_own ? names[count] : "Custom...";
    words[FIRST_SIZE + count + 1] = NULL;
    return words;
}

void resolution_set(int32_t value) {
    PictureShape shape = listed_shape(picture_settings().shape);
    int32_t count = count_of(shape);
    if (resolution_now() == FIRST_SIZE + count && !own_has_no_size)
        own = picture_settings().resolution;
    own_has_no_size = value == FIRST_SIZE + count && !own.across;
    if (!own_has_no_size)
        keep(value == NATIVE ? (PictureSize){0, 0} : value <= count ? sizes[shape][value - FIRST_SIZE] : own);
}

void resolution_forget_choice(void) { own_has_no_size = false; }

void resolution_follow_shape(PictureShape before) {
    PictureShape from = listed_shape(before), to = listed_shape(picture_settings().shape);
    PictureSize now = picture_settings().resolution;
    int32_t nearest = 0;
    own_has_no_size = false;
    if (place_of(from, now) < 0) {                   // the screen's own, or the player's: it stays
        renderer_fit_window(false);
        return;
    }
    for (int32_t i = 1; i < count_of(to); i++)
        if (abs(sizes[to][i].down - now.down) < abs(sizes[to][nearest].down - now.down))
            nearest = i;
    keep(sizes[to][nearest]);
}

// ---- The page for the player's own size ----------------------------------------------------------------------------------------------------------------------------

enum { MIDDLE_X = 320, HEADING_Y = 40, KEYS_Y = 416, TOP = 150, WIDTH = 368, HIGH = 116, FIELD_WIDTH = 124, APART = 44, NAMES_Y = TOP + 30, FIELD_Y = TOP + 50, FIELD_HIGH = 34 };
enum { NUDGE = 10, MOST_TYPED = 1000 };
static const int32_t least[2] = {640, 480}, most[2] = {MOST_ACROSS, MOST_DOWN};
static int32_t typed[2], marked;
static bool starts_anew;                             // the next digit begins the number again

static Box field_box(int32_t i) {
    return (Box){(float)(i ? MIDDLE_X + APART / 2 : MIDDLE_X - APART / 2 - FIELD_WIDTH), FIELD_Y, FIELD_WIDTH, FIELD_HIGH};
}

static void open(void) {
    PictureSize now = picture_settings().resolution;
    int32_t across, down;
    window_size(&across, &down);
    now = now.across ? now : (PictureSize){across, down};
    typed[0] = now.across;
    typed[1] = now.down;
    marked = 0;
    starts_anew = true;
    input_take_digits(true);
}

static void mark(int32_t item) {
    if (item == marked)
        return;
    marked = item;
    starts_anew = true;
    page_sound(SOUND_OF_MOVING);
}

static int32_t within(int32_t i) { return typed[i] < least[i] ? least[i] : typed[i] > most[i] ? most[i] : typed[i]; }

static void leave(bool with_it) {
    input_take_digits(false);
    if (with_it) {
        own = (PictureSize){within(0), within(1)};
        own_has_no_size = false;
        keep(own);
    }
    page_back();
}

static void press(uint16_t buttons) {
    if (buttons & (PAD_CROSS | PAD_CIRCLE)) {
        leave(!(buttons & PAD_CROSS));
    } else if (buttons & (PAD_LEFT | PAD_RIGHT)) {
        mark(buttons & PAD_LEFT ? 0 : 1);
    } else if (buttons & (PAD_UP | PAD_DOWN)) {
        typed[marked] += buttons & PAD_UP ? NUDGE : -NUDGE;
        typed[marked] = within(marked);
        starts_anew = true;
        page_sound(SOUND_OF_MOVING);
    }
}

static void step(void) {
    int32_t digit;
    while ((digit = input_next_digit()) != NO_DIGIT) {
        if (digit == RUBBED_OUT)
            typed[marked] /= 10;
        else if (starts_anew)
            typed[marked] = digit;
        else if (typed[marked] < MOST_TYPED)
            typed[marked] = typed[marked] * 10 + digit;
        starts_anew = false;
    }
}

static void draw(void) {
    static const char *const names[] = {"Width", "Height"};
    static const KeyHint keys[] = {{"{left}{right} Select", 0}, {"{up}{down} Change", 0}, {"{circle} OK", PAD_CIRCLE}, {"{cross} Back", PAD_CROSS}};
    part_heading("RESOLUTION", MIDDLE_X, HEADING_Y, 256);
    part_window((Box){MIDDLE_X - WIDTH / 2, TOP, WIDTH, HIGH});
    for (int32_t i = 0; i < 2; i++) {
        Box box = field_box(i);
        float middle = box.x + box.width / 2;
        char number[8] = "";
        if (typed[i])
            snprintf(number, sizeof number, "%d", (int)typed[i]);
        draw_words(names[i], middle, NAMES_Y, WORDS_CENTRE, &PLAIN_WORDS, PALE, 1);
        (i == marked ? part_lit_box : part_box)(box, 1);
        draw_words(number, middle, box.y + box.height / 2, WORDS_CENTRE, &PLAIN_WORDS, i == marked ? LIGHT : PALE, 1);
    }
    draw_words("x", MIDDLE_X, FIELD_Y + FIELD_HIGH / 2, WORDS_CENTRE, &PLAIN_WORDS, PALE, 1);
    part_keys(keys, COUNT(keys), MIDDLE_X, KEYS_Y, 520);
}

static void places(void) {
    for (int32_t i = 0; i < 2; i++) {
        Box box = field_box(i);
        page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, 0, 1);
        page_wheel(PAD_UP, PAD_DOWN);
    }
}

const Page resolution_page = {"resolution", MODE_MENU, open, press, step, draw, places, mark, NULL};
