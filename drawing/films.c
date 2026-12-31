#include "films.h"

#include <math.h>

enum { SCREEN_LINES = 448 };

// The lines of the films that play for themselves with black around them: the scenes, and the opening. All others stay: the title, the
// demonstrations and the ending fill the screen, and the film of 416 lines lies behind the menus where a scenario is chosen. None of these films
// has black lines inside its own picture: tests/films.tsv, measured over all pictures of every film.
static const int32_t growing[] = {320, 368};

float film_growth(int32_t lines, float shape) {
    for (unsigned i = 0; i < sizeof growing / sizeof *growing; i++)
        if (lines == growing[i])
            return fmaxf(1, fminf(shape * 3 / 4, (float)SCREEN_LINES / (float)lines));
    return 1;
}

// From where to where a triangle of a letter or a sign goes; false for what is neither.
static bool find_piece(const Draw *draw, const Vertex *corners, const GraphicsTexture *film, float width, float *top, float *bottom) {
    if (draw->mesh || draw->ready || !draw->texture || draw->texture == film || draw->texture == SECOND_PICTURE)
        return false;
    float left = fminf(fminf(corners[0].x, corners[1].x), corners[2].x), right = fmaxf(fmaxf(corners[0].x, corners[1].x), corners[2].x);
    *top = fminf(fminf(corners[0].y, corners[1].y), corners[2].y);
    *bottom = fmaxf(fmaxf(corners[0].y, corners[1].y), corners[2].y);
    return right - left < width;
}

// In some scenes the game lays plain bars from side to side over the empty lines above and below the film: their inner edge draws back with it.
static void draw_back_bars(ShapeList *list, int32_t lines, float growth, float width) {
    const float middle = SCREEN_LINES / 2, half = (float)lines / 2, way = half * (growth - 1), near = 1.5f;
    for (uint32_t i = 0; i < list->draw_count; i++) {
        const Draw *draw = &list->draws[i];
        for (uint32_t k = 0; !draw->mesh && !draw->ready && !draw->texture && k + 3 <= draw->count; k += 3) {
            Vertex *c = list->vertices + draw->first + k;
            float top = fminf(fminf(c[0].y, c[1].y), c[2].y), bottom = fmaxf(fmaxf(c[0].y, c[1].y), c[2].y);
            bool whole = fminf(fminf(c[0].x, c[1].x), c[2].x) <= 0 && fmaxf(fmaxf(c[0].x, c[1].x), c[2].x) >= width;
            bool above = whole && fabsf(bottom - (middle - half)) < near, below = whole && fabsf(top - (middle + half)) < near;
            for (int corner = 0; corner < 3; corner++)
                if (above && c[corner].y == bottom)
                    c[corner].y = fmaxf(bottom - way, 0);
                else if (below && c[corner].y == top)
                    c[corner].y = fminf(top + way, SCREEN_LINES);
        }
    }
}

void film_captions_follow(ShapeList *list, int32_t lines, float growth, const GraphicsTexture *film, float width) {
    const float middle = SCREEN_LINES / 2, near_edge = (float)lines / 4;
    float highest = middle, lowest = middle, top, bottom;
    draw_back_bars(list, lines, growth, width);
    for (int pass = 0; pass < 2; pass++) {               // first how far they can go: all of them go equally far
        float way = (float)lines / 2 * (growth - 1), up = fminf(way, fmaxf(highest, 0)), down = fminf(way, fmaxf(SCREEN_LINES - lowest, 0));
        for (uint32_t i = 0; i < list->draw_count; i++)
            for (uint32_t k = 0; k + 3 <= list->draws[i].count; k += 3) {
                Vertex *corners = list->vertices + list->draws[i].first + k;
                if (!find_piece(&list->draws[i], corners, film, width, &top, &bottom))
                    continue;
                bool at_bottom = top >= middle + near_edge, at_top = bottom <= middle - near_edge;
                if (pass == 0) {
                    lowest = at_bottom ? fmaxf(lowest, bottom) : lowest;
                    highest = at_top ? fminf(highest, top) : highest;
                } else if (at_bottom || at_top) {
                    for (int corner = 0; corner < 3; corner++)
                        corners[corner].y += at_bottom ? down : -up;
                }
            }
    }
}
