#include "contrast.h"

#include <math.h>
#include <stddef.h>

#include "seeing.h"

const float contrast_edge[EDGE_PLACES][2] = {{-1.3f, 0}, {1.3f, 0}, {0, -1.3f}, {0, 1.3f}, {-0.9f, -0.9f}, {0.9f, -0.9f}, {-0.9f, 0.9f}, {0.9f, 0.9f}};
const float CONTRAST_BOX_SOLID = 0.8f;
enum { FULL = 0x80 };

// The game draws a line's shadow as letters too: nothing goes behind that.
static bool is_dark(uint32_t colour) { return (colour >> 16 & 255) + (colour >> 8 & 255) + (colour & 255) < 0x90; }

static void add_edges(ShapeList *list, const ShapeLook *look, const Letter *letter, float dot) {
    ShapeLook edge = *look;
    edge.texture = letter->texture;
    edge.picture = 0;
    for (int i = 0; i < EDGE_PLACES; i++) {
        ShapeCorner c[2] = {letter->corners[0], letter->corners[1]};
        for (int k = 0; k < 2; k++) {
            c[k].x += contrast_edge[i][0] * dot;
            c[k].y += contrast_edge[i][1];
            c[k].colour &= 0xFF000000;
        }
        shapes_add(list, &edge, SHAPE_BOX, c);
    }
}

static bool goes_on(const ShapeCorner line[2], const Letter *letter, float dot) {
    const ShapeCorner *c = letter->corners;
    return fabsf(c[0].y - line[0].y) < 2 && c[0].x >= line[0].x && c[0].x <= line[1].x + 24 * dot;        // a gap between two words is still the same line
}

static void add_box(ShapeList *list, const ShapeLook *look, const ShapeCorner line[2], float dot) {
    enum { AT_THE_SIDES = 5, ABOVE = 2 };
    ShapeLook plain = *look;
    plain.texture = NULL;
    plain.picture = 0;
    plain.effects &= ~(uint32_t)(EFFECT_TEXTURE | EFFECT_CLAMP);
    ShapeCorner c[2] = {line[0], line[1]};
    c[0].x -= AT_THE_SIDES * dot, c[1].x += AT_THE_SIDES * dot;
    c[0].y -= ABOVE, c[1].y += ABOVE;
    float alpha = (float)(line[1].colour >> 24);
    c[1].colour = (uint32_t)((alpha < FULL ? alpha : FULL) * CONTRAST_BOX_SOLID) << 24;
    shapes_add(list, &plain, SHAPE_BOX, c);
}

void contrast_behind_letters(ShapeList *list, const ShapeLook *look, const Letter *letters, uint32_t count, float dot) {
    int32_t way = seeing(SEEING_HIGH_CONTRAST);
    ShapeCorner line[2];
    bool in_line = false;
    for (uint32_t i = 0; i < count && way != CONTRAST_OFF; i++) {
        const Letter *letter = &letters[i];
        if (is_dark(letter->corners[1].colour))
            continue;
        if (way == CONTRAST_EDGE) {
            add_edges(list, look, letter, dot);
            continue;
        }
        if (in_line && goes_on(line, letter, dot)) {
            line[1].x = fmaxf(line[1].x, letter->corners[1].x);
            line[1].y = fmaxf(line[1].y, letter->corners[1].y);
            continue;
        }
        if (in_line)
            add_box(list, look, line, dot);
        line[0] = letter->corners[0], line[1] = letter->corners[1];
        in_line = true;
    }
    if (in_line)
        add_box(list, look, line, dot);
}
