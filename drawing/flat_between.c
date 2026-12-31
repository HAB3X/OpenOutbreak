#include "flat_between.h"

#include <math.h>
#include <string.h>

#include "growing.h"
#include "pairs.h"
#include "renderer.h"
#include "ways.h"

// In dots of the game's picture. What moves less may always be mixed: nobody could see the difference between a slide and a jump.
static const float HARDLY_MOVED = 2;
static const float HARDLY_BRIGHTER = 0x20;          // of 255; 0x80 is a full alpha
static const float SAME_PACE = 0.75f;               // how much one step of a slide may differ from the next, of the larger
static const float LONGEST_SLIDE = 0.25f;           // of the piece's part of the texture; further on is another picture

static const ShapeList *before_list, *now_list;
static int32_t *partners;                           // by piece; -1: drawn as this step has it
static uint32_t partner_room;
static Vertex *made;
static uint32_t made_room;

// A jump is a move that the step before did not begin: a cursor on the next line, a number in another place.
static bool goes_on(float now, float before, float hardly) {
    float larger = fmaxf(fabsf(now), fabsf(before));
    return fabsf(now) <= hardly || (before != 0 && fabsf(now - before) <= SAME_PACE * larger);
}

static void sides_of(const Vertex *v, uint32_t count, float sides[4]) {
    sides[0] = sides[2] = v->x;
    sides[1] = sides[3] = v->y;
    for (uint32_t i = 1; i < count; i++) {
        sides[0] = fminf(sides[0], v[i].x), sides[2] = fmaxf(sides[2], v[i].x);
        sides[1] = fminf(sides[1], v[i].y), sides[3] = fmaxf(sides[3], v[i].y);
    }
}

// The way from a to b in the texture; where that repeats, the short way round.
static float slide(float a, float b, float size) {
    float way = b - a;
    return size > 0 ? way - roundf(way / size) * size : way;
}

static bool shows_the_same(const Piece *piece, const Vertex *a, const Vertex *b) {
    float across = 0, down = 0, most_s = 0, most_t = 0;
    for (uint32_t i = 0; i < piece->count; i++) {
        across = fmaxf(across, fabsf(b[i].s - b[0].s));
        down = fmaxf(down, fabsf(b[i].t - b[0].t));
        most_s = fmaxf(most_s, fabsf(slide(a[i].s, b[i].s, piece->texture_size[0])));
        most_t = fmaxf(most_t, fabsf(slide(a[i].t, b[i].t, piece->texture_size[1])));
    }
    return most_s <= LONGEST_SLIDE * across && most_t <= LONGEST_SLIDE * down;
}

// How much brighter or more solid a piece has become: the largest change of any of its numbers.
static float brighter(const Piece *piece, const Vertex *a, const Vertex *b) {
    float most = 0;
    for (uint32_t i = 0; i < piece->count; i++)
        for (int k = 0; k < 4; k++) {
            float change = (float)b[i].colour[k] - (float)a[i].colour[k];
            most = fabsf(change) > fabsf(most) ? change : most;
        }
    return most;
}

static bool moves_on(const Piece *old, Piece *now) {
    const Vertex *a = before_list->vertices + old->first, *b = now_list->vertices + now->first;
    if (!shows_the_same(now, a, b))
        return false;
    float was[4], is[4];
    bool good = true;
    sides_of(a, old->count, was);
    sides_of(b, now->count, is);
    for (int i = 0; i < 4; i++) {
        now->went[i] = is[i] - was[i];
        good &= goes_on(now->went[i], old->went[i], HARDLY_MOVED);
    }
    now->brighter = brighter(now, a, b);
    return good && goes_on(now->brighter, old->brighter, HARDLY_BRIGHTER);
}

static bool covers_all(const ShapeList *list, const Piece *piece) {
    int32_t width, height;
    float sides[4];
    if (piece->fixed)                               // a layer of the shadows, which are never mixed
        return false;
    renderer_game_size(&width, &height);
    sides_of(list->vertices + piece->first, piece->count, sides);
    return sides[0] <= 0 && sides[1] <= 0 && sides[2] >= (float)width && sides[3] >= (float)height;
}

// Grounds, fades and covers over the whole picture belong together. Where one comes or goes at once, as a black cover does when a scene begins, the others may
// not be seen on their way: a ground that turns black would show its old colour without the cover.
static void keep_covers_together(void) {
    uint32_t before = 0, now = 0, going_on = 0;
    for (uint32_t i = 0; i < before_list->piece_count; i++)
        before += covers_all(before_list, &before_list->pieces[i]);
    for (uint32_t i = 0; i < now_list->piece_count; i++) {
        bool covers = covers_all(now_list, &now_list->pieces[i]);
        now += covers;
        going_on += covers && partners[i] >= 0;
    }
    if (going_on == before && going_on == now)
        return;
    for (uint32_t i = 0; i < now_list->piece_count; i++)
        if (partners[i] >= 0 && covers_all(now_list, &now_list->pieces[i]))
            partners[i] = -1;
}

void flat_between_start(const ShapeList *before, ShapeList *now) {
    static uint64_t *old_keys, *new_keys;
    static uint32_t old_room, new_room;
    before_list = before;
    now_list = now;
    old_keys = with_room(old_keys, &old_room, before->piece_count, sizeof *old_keys);
    new_keys = with_room(new_keys, &new_room, now->piece_count, sizeof *new_keys);
    for (uint32_t i = 0; i < before->piece_count; i++)
        old_keys[i] = before->pieces[i].key;
    for (uint32_t i = 0; i < now->piece_count; i++)
        new_keys[i] = now->pieces[i].key;
    partners = with_room(partners, &partner_room, now->piece_count, sizeof *partners);
    pair_up(old_keys, before->piece_count, new_keys, now->piece_count, partners);
    for (uint32_t i = 0; i < now->piece_count; i++)
        if (partners[i] >= 0 && (now->pieces[i].fixed || !moves_on(&before->pieces[partners[i]], &now->pieces[i])))
            partners[i] = -1;
    keep_covers_together();
}

static void mix_piece(const Piece *piece, const Vertex *a, Vertex *v, float part) {
    for (uint32_t i = 0; i < piece->count; i++, a++, v++) {
        v->x = mixed(a->x, v->x, part);
        v->y = mixed(a->y, v->y, part);
        v->s -= slide(a->s, v->s, piece->texture_size[0]) * (1 - part);
        v->t -= slide(a->t, v->t, piece->texture_size[1]) * (1 - part);
        for (int k = 0; k < 4; k++)
            v->colour[k] = (uint8_t)lroundf(mixed(a->colour[k], v->colour[k], part));
    }
}

const Vertex *flat_between_at(float part) {
    made = with_room(made, &made_room, now_list->vertex_count, sizeof *made);
    if (now_list->vertex_count)
        memcpy(made, now_list->vertices, now_list->vertex_count * sizeof *made);
    for (uint32_t i = 0; i < now_list->piece_count && part < 1; i++)
        if (partners[i] >= 0)
            mix_piece(&now_list->pieces[i], before_list->vertices + before_list->pieces[partners[i]].first, made + now_list->pieces[i].first, part);
    return made;
}
