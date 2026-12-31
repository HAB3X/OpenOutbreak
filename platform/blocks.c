#include "blocks.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "../drawing/drawn_places.h"
#include "../drawing/renderer.h"
#include "../pages/pages.h"
#include "comfort.h"
#include "port.h"
#include "game_addresses.h"
#include "settings.h"

enum { MARGIN = 16, FIRST_SIZE = 80, LEAST_SIZE = 60, MOST_SIZE = 130, MIDDLE = 320, HIGH = 448 };
typedef struct Place {
    int32_t across, down;                        // which edge it hangs on: -1 left or upper, 1 right or lower; across also 0, the middle
    float x, y;                                  // the distance from it
    int32_t size;
} Place;

static const char *const corners[] = {"top_left", "top_middle", "top_right", "bottom_left", "bottom_middle", "bottom_right"};
static const char *const names[BLOCKS] = {"you_place", "allies_place", "fps_place"};
static const Place first[BLOCKS] = {{1, 1, MARGIN, MARGIN, FIRST_SIZE}, {-1, -1, MARGIN, MARGIN, FIRST_SIZE}, {1, -1, MARGIN, MARGIN, 100}};
static Place places[BLOCKS] = {{1, 1, MARGIN, MARGIN, FIRST_SIZE}, {-1, -1, MARGIN, MARGIN, FIRST_SIZE}, {1, -1, MARGIN, MARGIN, 100}};
static struct { float width, high, solid; bool covered; } drawn[BLOCKS];         // as large as on the disc

// Settled: never ALLIES_BY_NUMBER
int32_t allies_shown(void) {
    enum { PEOPLE_OF_THE_DISC = 4 };
    int32_t chosen = comfort_now(COMFORT_ALLIES);
    if (chosen != ALLIES_BY_NUMBER)
        return chosen;
    return *(const int32_t *)game_pointer(ADDRESS_gCharacterCount) > PEOPLE_OF_THE_DISC ? ALLIES_WHEN_NEEDED : ALLIES_OFF;
}
int32_t GAME_CALL g_allies_shown(void) { return allies_shown(); }

bool block_is_on(int32_t which) {
    if (which == BLOCK_FPS)
        return comfort_now(COMFORT_FPS);
    return which == BLOCK_ALLIES ? allies_shown() != ALLIES_OFF : comfort_now(COMFORT_VIRUS) || comfort_now(COMFORT_HEALTH) || comfort_now(COMFORT_WEAPON);
}

void block_is_drawn(int32_t which, float width, float high) {
    drawn[which].width = width;
    drawn[which].high = high;
}

static float within(float value, float least, float most) { return value > most ? fmaxf(most, least) : fmaxf(value, least); }

Box block_box(int32_t which) {
    const Place *p = &places[which];
    float left = renderer_left_edge(), right = 2 * MIDDLE - left, scale = (float)p->size / 100;
    float width = drawn[which].width * scale, high = drawn[which].high * scale;
    float x = p->across < 0 ? left + p->x : p->across > 0 ? right - p->x - width : MIDDLE - width / 2;
    return (Box){within(x, left, right - width), within(p->down < 0 ? p->y : HIGH - p->y - high, 0, HIGH - high), width, high};
}

void block_move(int32_t which, float x, float y) {
    Box b = block_box(which);
    Place *p = &places[which];
    float left = renderer_left_edge(), right = 2 * MIDDLE - left;
    x = roundf(within(x, left, right - b.width) - left) + left;
    y = roundf(within(y, 0, HIGH - b.height));
    float off = x + b.width / 2 - MIDDLE;
    p->across = fabsf(off) < 1 ? 0 : off < 0 ? -1 : 1;
    p->down = y + b.height / 2 < HIGH / 2 ? -1 : 1;
    p->x = p->across < 0 ? x - left : p->across > 0 ? right - b.width - x : 0;
    p->y = p->down < 0 ? y : HIGH - b.height - y;
}

void block_grow(int32_t which, int32_t percent) {
    int32_t size = places[which].size + percent;
    places[which].size = size < LEAST_SIZE ? LEAST_SIZE : size > MOST_SIZE ? MOST_SIZE : size;
}

int32_t block_size(int32_t which) { return places[which].size; }
void block_reset(int32_t which) { places[which] = first[which]; }

BlockCorner block_corner(int32_t which) {
    const Place *p = &places[which];
    return p->across && p->x == MARGIN && p->y == MARGIN ? (BlockCorner)((p->down > 0 ? BOTTOM_LEFT : TOP_LEFT) + (p->across > 0)) : OWN_PLACE;
}

void block_set_corner(int32_t which, BlockCorner corner) {
    static Place own[BLOCKS];
    if (block_corner(which) == OWN_PLACE)
        own[which] = places[which];
    if (corner != OWN_PLACE)
        places[which] = (Place){corner == TOP_RIGHT || corner == BOTTOM_RIGHT ? 1 : -1, corner >= BOTTOM_LEFT ? 1 : -1, MARGIN, MARGIN, places[which].size};
    else if (own[which].size)
        places[which] = own[which];
    else                                         // it has had none yet: a little further in, for Arrange to go on from
        places[which].x = places[which].y = 2 * MARGIN;
    block_keep(which);
}

// ---- The settings: "bottom_right 16 16 80" ------------------------------------------------------------------------------------------------------------------

static int32_t named(const char *name) {
    int32_t i = 0;
    while (i < BLOCKS && strcasecmp(names[i], name) != 0)
        i++;
    return i;
}

const char *block_setting_values(const char *name) {
    return named(name) < BLOCKS ? "a corner such as bottom_right, how far from its two edges, and the size: bottom_right 16 16 80" : NULL;
}

const char *block_setting_now(const char *name) {
    static char text[48];
    int32_t which = named(name);
    if (which == BLOCKS)
        return NULL;
    const Place *p = &places[which];
    snprintf(text, sizeof text, "%s %d %d %d", corners[(p->down > 0) * 3 + p->across + 1], (int)p->x, (int)p->y, (int)p->size);
    return text;
}

bool block_setting(const char *name, const char *value) {
    enum { FARTHEST = 2000 };
    char corner[16];
    int x, y, size, which = named(name);
    if (which == BLOCKS || sscanf(value, "%15s %d %d %d", corner, &x, &y, &size) != 4 || x < 0 || x > FARTHEST || y < 0 || y > HIGH || size < LEAST_SIZE || size > MOST_SIZE)
        return false;
    for (int32_t i = 0; i < 6; i++)
        if (strcasecmp(corner, corners[i]) == 0) {
            places[which] = (Place){i % 3 - 1, i < 3 ? -1 : 1, (float)x, (float)y, size};
            return true;
        }
    return false;
}

void block_keep(int32_t which) {
    char text[48];
    snprintf(text, sizeof text, "%s", block_setting_now(names[which]));
    settings_keep(names[which], text);
}

// ---- What the game's side calls (port/play/readout.c) ---------------------------------------------------------------------------------------------------------

int32_t GAME_CALL g_blocks_are_arranged(void) { return page_on_top() == PAGE_ARRANGE; }
int32_t GAME_CALL g_block_side(int32_t which) { return places[which].across; }
int32_t GAME_CALL g_block_is_low(int32_t which) { return places[which].down > 0; }

// Speech, messages and the clock go before the blocks: one that lies under them fades until they are gone.
void GAME_CALL g_blocks_look_for_words(void) {
    enum { MOST = 32 };
    DrawnPlace words[MOST];
    int32_t count = texts_take(words, MOST);
    for (int32_t which = 0; which < BLOCKS; which++) {
        Box b = block_box(which);
        drawn[which].covered = false;
        for (int32_t i = 0; i < count; i++)
            drawn[which].covered |= words[i].left < b.x + b.width && words[i].right > b.x && words[i].top < b.y + b.height && words[i].bottom > b.y;
    }
}
void GAME_CALL g_blocks_forget_words(void) { texts_take(NULL, 0); }

// From here to block_ends the dot `from_x`, `from_y` of the game's picture lies in the block's upper left corner, and everything is as large as the block is.
void GAME_CALL g_block_begins(int32_t which, int32_t width, int32_t high, int32_t from_x, int32_t from_y) {
    block_is_drawn(which, (float)width, (float)high);
    Box b = block_box(which);
    renderer_group((float)from_x, (float)from_y, b.x, b.y, (float)places[which].size / 100, drawn[which].solid);
}
void GAME_CALL g_block_ends(void) { renderer_group_ends(); }

// Once a step. Answers whether anything of it can be seen.
int32_t GAME_CALL g_block_shows(int32_t which) {
    const float STEP = 0.2f;
    float solid = drawn[which].solid + (drawn[which].covered ? -STEP : STEP);
    drawn[which].solid = g_blocks_are_arranged() || solid > 1 ? 1 : solid < 0 ? 0 : solid;
    return drawn[which].solid > 0;
}
