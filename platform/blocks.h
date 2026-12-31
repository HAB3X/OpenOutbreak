// What stands on the screen in play is in two blocks: how the player's own character is, and how the allies are. Where each stands is kept as a corner of the
// screen and the distance from it, so it is right in a window of any shape. Places are in the menus' dots, 448 down; a wide picture goes on past 0 and 640.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../pages/draw.h"
#include "comforts.h"

typedef enum { TOP_LEFT, TOP_RIGHT, BOTTOM_LEFT, BOTTOM_RIGHT, OWN_PLACE } BlockCorner;

int32_t allies_shown(void);                      // ALLIES_ of comforts.h, but never by number
bool block_is_on(int32_t which);                 // the player wants something of it
Box block_box(int32_t which);                    // no width as long as it was never drawn
void block_is_drawn(int32_t which, float width, float high);      // it is so large, at 100 percent
void block_move(int32_t which, float x, float y);        // its upper left corner
void block_grow(int32_t which, int32_t percent);         // the edge or corner it stands at stays
int32_t block_size(int32_t which);               // in percent of the disc's
void block_reset(int32_t which);
void block_keep(int32_t which);                  // into settings.txt
BlockCorner block_corner(int32_t which);
void block_set_corner(int32_t which, BlockCorner corner);        // OWN_PLACE: where the player had it last

// For platform/settings.c
const char *block_setting_values(const char *name);
const char *block_setting_now(const char *name);
bool block_setting(const char *name, const char *value);
