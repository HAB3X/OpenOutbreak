#include "larger_pages.h"

#include "../drawing/renderer.h"
#include "../drawing/seeing.h"
#include "pages.h"

static bool begun;

// The row of keys hangs from the lower edge, everything else from the upper one, so both keep their distance to it.
enum { TOP = 26, KEYS_FROM = 398, BOTTOM = 432, MIDDLE = 320, FREE_AT_THE_SIDES = 8 };

typedef struct Growth { float middle, half_of_keys; bool from_corner; } Growth;      // of the page's row of keys; from_corner: LIGHTING and PICTURE

static bool growth_of(PageName page, Growth *growth) {
    switch (page) {
    case PAGE_LIGHTING: case PAGE_PICTURE:
        *growth = (Growth){270, 250, true};
        return true;
    case PAGE_OPTIONS: case PAGE_MOUSE: case PAGE_CONTROLLER: case PAGE_VOICE_CHAT:
        *growth = (Growth){270, 250, false};
        return true;
    case PAGE_PAUSE: case PAGE_RESOLUTION: case PAGE_EXIT:
        *growth = (Growth){MIDDLE, 260, false};
        return true;
    default:
        return false;
    }
}

void larger_begin(void) { begun = true; }
void larger_end(void) { begun = false; }

Box larger_box(Box b) {
    Growth growth;
    float size = (float)seeing(SEEING_INTERFACE_SIZE) / 100;
    if (!begun || size <= 1 || !growth_of(page_on_top(), &growth))
        return b;
    float left = renderer_left_edge(), from_x = MIDDLE, to_x = MIDDLE, from_y = TOP;
    if (b.y >= KEYS_FROM) {
        float most = (MIDDLE - left - FREE_AT_THE_SIDES) / growth.half_of_keys;
        size = size < most ? size : most;
        from_x = growth.middle;
        from_y = BOTTOM;
    } else if (growth.from_corner) {
        from_x = to_x = left + 20;
        from_y = KEYS_FROM - 4;
    }
    return (Box){to_x + (b.x - from_x) * size, from_y + (b.y - from_y) * size, b.width * size, b.height * size};
}
