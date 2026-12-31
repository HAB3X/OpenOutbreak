#include "shapes.h"

#include <math.h>
#include <string.h>

#include "depth.h"
#include "growing.h"
#include "pairs.h"

static char second_picture;
GraphicsTexture *const SECOND_PICTURE = (GraphicsTexture *)&second_picture;

static Vertex vertex(const ShapeCorner *c, const ShapeLook *look) {
    float across = look->larger_across > 0 ? look->larger_across : 1, down = look->larger_down > 0 ? look->larger_down : 1;
    return (Vertex){c->x, c->y, depth_from_ps2(c->z), c->s * across, c->t * down,
                    {(uint8_t)(c->colour >> 16), (uint8_t)(c->colour >> 8), (uint8_t)c->colour, (uint8_t)(c->colour >> 24)}, look->effects};
}

// The other two corners of a box, all with the second corner's colour and depth, as on the PS2.
static void box_corners(const ShapeCorner *given, ShapeCorner *four) {
    ShapeCorner first = given[0], last = given[1];
    first.colour = last.colour;
    first.z = last.z;
    four[0] = first;
    four[1] = first;
    four[1].x = last.x, four[1].s = last.s;
    four[2] = first;
    four[2].y = last.y, four[2].t = last.t;
    four[3] = last;
}

// A line covers one dot across its shorter direction.
static void line_corners(const ShapeCorner *given, ShapeCorner *four) {
    bool flat = fabsf(given[1].x - given[0].x) >= fabsf(given[1].y - given[0].y);
    for (int i = 0; i < 4; i++) {
        four[i] = given[i / 2];
        if (flat)
            four[i].y += (float)(i % 2);
        else
            four[i].x += (float)(i % 2);
    }
}

static uint8_t sampling_of(uint32_t effects) { return effects & EFFECT_SMOOTH && effects & EFFECT_CLAMP ? SAMPLING_CLAMPS : SAMPLING_REPEATS; }

static bool same_look(const Draw *draw, const ShapeLook *look) {
    const DrawSettings *a = &draw->settings, *b = &look->settings;
    return !draw->mesh && !draw->ready && draw->into_second == look->into_second && draw->side == look->side && draw->texture == look->texture &&
           draw->sampling == sampling_of(look->effects) && memcmp(&draw->scissor, &look->scissor, sizeof look->scissor) == 0 &&
           a->blend.way == b->blend.way && a->blend.source == b->blend.source && a->blend.target == b->blend.target &&
           a->depth_test == b->depth_test && a->depth_write == b->depth_write && a->colour_write == b->colour_write;
}

static Draw *add_draw(ShapeList *list, const ShapeLook *look) {
    list->draws = with_room(list->draws, &list->draw_room, list->draw_count + 1, sizeof *list->draws);
    Draw *draw = &list->draws[list->draw_count++];
    *draw = (Draw){.settings = look->settings, .texture = look->texture, .scissor = look->scissor, .first = list->vertex_count,
                   .into_second = look->into_second, .side = look->side, .sampling = sampling_of(look->effects)};
    return draw;
}

Draw *shapes_add_mesh(ShapeList *list, const ShapeLook *look) { return add_draw(list, look); }

static void add_piece(ShapeList *list, const ShapeLook *look, enum ShapeKind kind, uint32_t count) {
    const Blend *blend = &look->settings.blend;
    const float larger[2] = {look->larger_across, look->larger_down};
    const uint32_t parts[] = {look->picture, look->effects, kind, look->settings.depth_test,
                              (uint32_t)blend->way << 16 | (uint32_t)blend->source << 8 | blend->target};
    list->pieces = with_room(list->pieces, &list->piece_room, list->piece_count + 1, sizeof *list->pieces);
    Piece *piece = &list->pieces[list->piece_count++];
    *piece = (Piece){.key = key_of(parts, sizeof parts), .first = list->vertex_count, .count = count,
                     .fixed = look->into_second || look->texture == SECOND_PICTURE};
    for (int i = 0; i < 2 && !(look->effects & EFFECT_CLAMP); i++)
        piece->texture_size[i] = (float)look->picture_size[i] * (larger[i] > 0 ? larger[i] : 1);
}

void shapes_add(ShapeList *list, const ShapeLook *look, enum ShapeKind kind, const ShapeCorner *corners) {
    static const uint8_t order[] = {0, 1, 2, 2, 1, 3};
    ShapeCorner four[4];
    if (kind == SHAPE_BOX)
        box_corners(corners, four);
    else if (kind == SHAPE_LINE)
        line_corners(corners, four);
    else
        memcpy(four, corners, (kind == SHAPE_TRIANGLE ? 3 : 4) * sizeof *four);
    uint32_t count = kind == SHAPE_TRIANGLE ? 3 : 6;
    if (!list->draw_count || !same_look(&list->draws[list->draw_count - 1], look))
        add_draw(list, look);
    list->draws[list->draw_count - 1].count += count;
    add_piece(list, look, kind, count);
    list->vertices = with_room(list->vertices, &list->vertex_room, list->vertex_count + count, sizeof *list->vertices);
    for (uint32_t i = 0; i < count; i++)
        list->vertices[list->vertex_count++] = vertex(&four[order[i]], look);
}

static int32_t limited(float value, int32_t most) { return value < 0 ? 0 : value > (float)most ? most : (int32_t)value; }

// Whether a triangle is part of a box from one side of the picture to the other, by one number of its corners.
static bool is_whole(float a, float b, float c, float side) { return fminf(fminf(a, b), c) <= 0 && fmaxf(fmaxf(a, b), c) >= side; }

// Whether a triangle is half of an upright box. Others may reach across the whole picture too, such as the shadow of somebody close to the camera, but
// they have to keep their corners.
static bool is_upright(const Vertex *c) {
    float left = fminf(fminf(c[0].x, c[1].x), c[2].x), right = fmaxf(fmaxf(c[0].x, c[1].x), c[2].x);
    float top = fminf(fminf(c[0].y, c[1].y), c[2].y), bottom = fmaxf(fmaxf(c[0].y, c[1].y), c[2].y);
    bool upright = true;
    for (int i = 0; i < 3; i++)
        upright &= (c[i].x == left || c[i].x == right) && (c[i].y == top || c[i].y == bottom);
    return upright;
}

// How many dots of the texture lie on one dot of the picture across, in a triangle of an upright box.
static float texture_a_dot(const Vertex *corners) {
    const Vertex *other = corners[1].x != corners[0].x ? &corners[1] : &corners[2];
    return other->x != corners[0].x ? (other->s - corners[0].s) / (other->x - corners[0].x) : 0;
}

// The sides of what is shown.
typedef struct Sides {
    int32_t left, right;
} Sides;

static int32_t within(float value, Sides shown) { return value < (float)shown.left ? shown.left : value > (float)shown.right ? shown.right : (int32_t)value; }

static Rectangle place_scissor(const Rectangle *s, const View *view, Sides shown, float across, float down, float left_over) {
    bool whole = s->x <= 0 && (float)(s->x + s->width) >= view->width;
    int32_t left = whole ? shown.left : within(ceilf((float)s->x * across + left_over), shown);
    int32_t right = whole ? shown.right : within(ceilf((float)(s->x + s->width) * across + left_over), shown);
    int32_t top = limited(ceilf((float)s->y * down), view->down), bottom = limited(ceilf((float)(s->y + s->height) * down), view->down);
    return (Rectangle){left, top, right > left ? right - left : 0, bottom > top ? bottom - top : 0};
}

void shapes_place(const ShapeList *list, uint32_t from, uint32_t to, const View *view, ShapeList *placed) {
    float across = (float)view->tv_across / view->width, down = (float)view->down / view->height;
    float left_over = (float)(view->across - view->tv_across) / 2;
    const Sides shown = {(view->across - view->shown_across) / 2, (view->across + view->shown_across) / 2};
    bool wider = view->shown_across > view->tv_across;
    shapes_clear(placed);
    placed->draws = with_room(placed->draws, &placed->draw_room, to - from, sizeof *placed->draws);
    for (uint32_t i = from; i < to; i++) {
        Draw *draw = &placed->draws[placed->draw_count++];
        *draw = list->draws[i];
        draw->scissor = place_scissor(&draw->scissor, view, shown, across, down, left_over);
        if (draw->mesh || draw->ready)
            continue;
        placed->vertices = with_room(placed->vertices, &placed->vertex_room, placed->vertex_count + draw->count, sizeof *placed->vertices);
        Vertex *made = placed->vertices + placed->vertex_count;
        memcpy(made, list->vertices + draw->first, draw->count * sizeof *made);
        draw->first = placed->vertex_count;
        placed->vertex_count += draw->count;
        bool plain = (!draw->texture || draw->texture == SECOND_PICTURE) && (across != 1 || down != 1 || left_over > 0);
        bool goes_on = draw->side == FROM_SIDE_TO_SIDE && wider;
        float start = draw->side == AT_THE_LEFT ? (float)shown.left : draw->side == AT_THE_RIGHT ? (float)(shown.right - view->tv_across) : left_over;
        for (uint32_t k = 0; k < draw->count; k++) {
            Vertex *v = &made[k];
            const Vertex *corners = list->vertices + list->draws[i].first + k / 3 * 3;
            bool upright = is_upright(corners);
            bool wide = upright && is_whole(corners[0].x, corners[1].x, corners[2].x, view->width);
            bool high = upright && is_whole(corners[0].y, corners[1].y, corners[2].y, view->height);
            bool at_left = v->x <= 0, at_right = v->x >= view->width, at_end = v->y <= 0 || v->y >= view->height;
            // In a wider picture a high box touches the side only where it belongs to that side.
            bool touches = high && (!wider || (at_left ? draw->side == AT_THE_LEFT : draw->side == AT_THE_RIGHT));
            float x = v->x * across + start, y = v->y * down;
            if ((at_left || at_right) && ((plain && (wide || touches)) || (goes_on && wide) || (draw->side == UP_TO_THE_SIDE && wider))) {
                // Past the border: the half dot below would leave the first dots, or half of their samples, without the box.
                float edge = at_left ? (float)shown.left - 1 : (float)shown.right + 1;
                if (goes_on)
                    v->s += (edge - x) / across * texture_a_dot(corners);
                x = edge;
            }
            if (plain && at_end && (wide || high))
                y = v->y <= 0 ? -1 : (float)view->down + 1;
            if (draw->texture == SECOND_PICTURE) {        // the same place there as here
                v->s = x;
                v->t = y;
            }
            // The PS2 takes each dot's colour at its upper left corner, a graphics card at its middle: half a dot of the target.
            v->x = (x + 0.5f) / (float)view->across * 2 - 1;
            v->y = 1 - (y + 0.5f) / (float)view->down * 2;
        }
    }
}

bool shapes_use_second(ShapeList *list, GraphicsTexture *second) {
    bool used = false;
    for (uint32_t i = 0; i < list->draw_count; i++) {
        used |= list->draws[i].into_second;
        if (list->draws[i].texture == SECOND_PICTURE)
            list->draws[i].texture = second;
    }
    return used;
}

void shapes_clear(ShapeList *list) { list->vertex_count = list->draw_count = list->piece_count = 0; }
