#include "larger.h"

#include <math.h>

#include "depth.h"
#include "seeing.h"

enum { MIDDLE_X = 320, TOP = 16, BOTTOM = 440, HALF_WAY = 224, MENU_WIDTH = 640 };
enum { PAGE_WIDTH = 320, PAGE_HEIGHT = 200 };           // a picture larger than this belongs to a page that fills the screen, such as a puzzle

static const uint32_t FRONT_OF_ROOM = 0xFFFF00;           // the game puts the bar behind a choice there, nearer than anything of a room
static float size = 1;                                   // of this step
static float half_width, half_before;                    // of the widest line in this step so far, and in the one before
static bool is_page;

void larger_new_step(bool messages, float width) {
    float wanted = (float)seeing(SEEING_INTERFACE_SIZE) / 100;
    half_before = half_width;
    half_width = 0;
    float most = half_before > 0 ? (width / 2 - 8) / half_before : wanted;      // no line leaves the picture
    size = messages && !is_page && wanted > 1 ? fmaxf(1, fminf(wanted, most)) : 1;
    is_page = false;
}

void larger_corners(ShapeCorner *c, int count, float game_width, FlatKind kind) {
    float dot = game_width / MENU_WIDTH, left = c[0].x, right = c[0].x, top = c[0].y, bottom = c[0].y;
    for (int i = 1; i < count; i++) {
        left = fminf(left, c[i].x), right = fmaxf(right, c[i].x);
        top = fminf(top, c[i].y), bottom = fmaxf(bottom, c[i].y);
    }
    if (right - left >= game_width - 1 || (kind == FLAT_PICTURE && depth_from_ps2(c[count - 1].z) <= 0.5f) || (kind == FLAT_BOX && c[count - 1].z < FRONT_OF_ROOM))
        return;                                          // a fade or a bar over the whole width; or a part of the room
    if (kind == FLAT_PICTURE && right - left > PAGE_WIDTH * dot && bottom - top > PAGE_HEIGHT) {
        is_page = true;
        return;
    }
    half_width = fmaxf(half_width, fmaxf(MIDDLE_X - left / dot, right / dot - MIDDLE_X));
    float from_y = (top + bottom) / 2 < HALF_WAY ? TOP : BOTTOM;
    for (int i = 0; i < count && size > 1; i++) {
        c[i].x = (MIDDLE_X + (c[i].x / dot - MIDDLE_X) * size) * dot;
        c[i].y = from_y + (c[i].y - from_y) * size;
    }
}

void larger_back(float *x, float *y) {
    float from_y = *y < HALF_WAY ? TOP : BOTTOM;
    *x = MIDDLE_X + (*x - MIDDLE_X) / size;
    *y = from_y + (*y - from_y) / size;
}
