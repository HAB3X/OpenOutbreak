#include "shadow_between.h"

#include <string.h>

#include "../platform/port.h"
#include "growing.h"
#include "mesh_between.h"
#include "pairs.h"
#include "ways.h"

#pragma STDC FP_CONTRACT OFF        // the sums are the game's (port/drawing/shadows.c), to the last digit

static const float LONGEST_WAY = 150, WIDEST_TURN = 120;        // as for the bodies: mesh_between.c
// A solid that comes nearer to the camera than this, or leaves the PS2's drawing area, cannot be drawn: behind the camera its corners come out on the other
// side, and its shadow would cover everything. The game leaves it out.
static const float NEAREST = -2;
enum { DRAWING_AREA = 0xFFFF };

typedef struct Solid {
    ShadowSolid told;
    uint32_t camera;
    uint64_t key;
    bool moves;                                                 // else it is drawn where this step has it
    Way way;
    float floor_before[4][4];
} Solid;
typedef struct Face {
    uint32_t solid;
    uint8_t count, points[4];
} Face;
typedef struct Step {
    Solid *solids;
    Face *faces;
    uint32_t solid_count, face_count, solid_room, face_room;
} Step;

static Step steps[2];
static unsigned present;

void GAME_CALL g_renderer_shadow_solid(uint32_t address) {
    Step *step = &steps[present];
    step->solids = with_room(step->solids, &step->solid_room, step->solid_count + 1, sizeof *step->solids);
    Solid *solid = &step->solids[step->solid_count++];
    memcpy(&solid->told, game_pointer(address), sizeof solid->told);
    solid->camera = mesh_list_camera(solid->told.view, solid->told.to_screen, solid->told.to_clip);
    const uint32_t who[] = {solid->told.body, (uint32_t)solid->told.number};
    solid->key = key_of(who, sizeof who);
}

void shadow_between_note_face(const ShadowCorner *corners, int32_t count) {
    Step *step = &steps[present];
    if (!step->solid_count)
        stop_program("a shadow's face came before its solid");
    step->faces = with_room(step->faces, &step->face_room, step->face_count + 1, sizeof *step->faces);
    Face *face = &step->faces[step->face_count++];
    *face = (Face){.solid = step->solid_count - 1, .count = (uint8_t)count};
    for (int32_t i = 0; i < count; i++)
        face->points[i] = (uint8_t)corners[i].point;
}

void shadow_between_next(void) {
    present = !present;
    steps[present].solid_count = steps[present].face_count = 0;
}

static const uint64_t *keys_of(const Step *step, uint64_t **keys, uint32_t *room) {
    *keys = with_room(*keys, room, step->solid_count, sizeof **keys);
    for (uint32_t i = 0; i < step->solid_count; i++)
        (*keys)[i] = step->solids[i].key;
    return *keys;
}

void shadow_between_start(void) {
    static uint64_t *old_keys, *new_keys;
    static int32_t *partners;
    static uint32_t old_room, new_room, partner_room;
    const Step *before = &steps[!present];
    Step *now = &steps[present];
    keys_of(before, &old_keys, &old_room);
    keys_of(now, &new_keys, &new_room);
    partners = with_room(partners, &partner_room, now->solid_count, sizeof *partners);
    pair_up(old_keys, before->solid_count, new_keys, now->solid_count, partners);
    for (uint32_t i = 0; i < now->solid_count; i++) {
        Solid *solid = &now->solids[i];
        solid->moves = partners[i] >= 0;
        if (!solid->moves)
            continue;
        const ShadowSolid *from = &before->solids[partners[i]].told;
        solid->way = way_between(from->bone, solid->told.bone, WAY_ABOUT_JOINT);
        solid->moves = !mesh_between_camera_cut(solid->camera) && way_turn(&solid->way) <= WIDEST_TURN &&
                       way_length(&solid->way, solid->told.points[0]) <= LONGEST_WAY;
        memcpy(solid->floor_before, from->onto_floor, sizeof solid->floor_before);
    }
}

static void through(const float v[4], const float m[4][4], float result[4]) {
    float r[4];
    for (int i = 0; i < 4; i++)
        r[i] = m[0][i] * v[0] + m[1][i] * v[1] + m[2][i] * v[2] + m[3][i] * v[3];
    memcpy(result, r, sizeof r);
}

// Cut off to a whole number, as the game does; what is far outside the drawing area stays there.
static int whole(float value) { return value > -1e9f && value < 1e9f ? (int)value : -1; }

// `part` 1: as the step has them, with its own camera. `good`: which of them can be drawn.
static void place_points(const Solid *solid, float part, ShadowCorner points[2 * SHADOW_POINTS], bool good[2 * SHADOW_POINTS]) {
    enum { STEPS_A_DOT = 16 };
    const StepCamera *camera = part < 1 ? mesh_between_camera(solid->camera) : &mesh_list()->cameras[solid->camera];
    float bone[4][4], onto_floor[4][4];
    memcpy(bone, solid->told.bone, sizeof bone);
    memcpy(onto_floor, solid->told.onto_floor, sizeof onto_floor);
    if (solid->moves && part < 1) {
        way_at(&solid->way, part, bone);
        for (int i = 0; i < 16; i++)
            onto_floor[i / 4][i % 4] = mixed(solid->floor_before[i / 4][i % 4], onto_floor[i / 4][i % 4], part);
    }
    for (int i = 0; i < 2 * SHADOW_POINTS; i++) {
        const float *from = solid->told.points[i % SHADOW_POINTS];
        float at[4] = {from[0], from[1], from[2], 1};
        through(at, bone, at);
        if (i >= SHADOW_DROPPED)
            through(at, onto_floor, at);
        through(at, camera->view, at);
        good[i] = (int)at[2] <= NEAREST;
        through(at, camera->to_screen, at);
        ShadowCorner *corner = &points[i];
        float nearness = 1.0f / at[3];
        corner->exact_x = STEPS_A_DOT * at[0] / at[3];
        corner->exact_y = STEPS_A_DOT * at[1] / at[3];
        corner->x = whole(at[0] * nearness * STEPS_A_DOT);
        corner->y = whole(at[1] * nearness * STEPS_A_DOT);
        corner->z = (uint32_t)whole(at[2] * nearness);
        good[i] &= corner->x >= 0 && corner->x <= DRAWING_AREA && corner->y >= 0 && corner->y <= DRAWING_AREA;
    }
}

// Whether all corners of a solid's faces are good. `first`: the first of its faces.
static bool can_be_drawn(const Step *step, uint32_t first, const bool good[2 * SHADOW_POINTS]) {
    bool all = true;
    for (uint32_t i = first; i < step->face_count && step->faces[i].solid == step->faces[first].solid; i++)
        for (int k = 0; k < step->faces[i].count; k++)
            all &= good[step->faces[i].points[k]];
    return all;
}

void shadow_between_add(ShapeList *list, float part) {
    const Step *step = &steps[present];
    ShadowCorner points[2 * SHADOW_POINTS];
    uint32_t placed = UINT32_MAX;
    bool good[2 * SHADOW_POINTS];
    for (uint32_t i = 0; i < step->face_count; i++) {
        const Face *face = &step->faces[i];
        if (placed != face->solid) {
            place_points(&step->solids[face->solid], part, points, good);
            // Too near on its way only: left out, it would flicker.
            if (part < 1 && !can_be_drawn(step, i, good))
                place_points(&step->solids[face->solid], 1, points, good);
        }
        placed = face->solid;
        ShadowCorner corners[4];
        for (int k = 0; k < face->count; k++)
            corners[k] = points[face->points[k]];
        float side = (corners[0].exact_x - corners[1].exact_x) * (corners[0].exact_y - corners[2].exact_y) -
                     (corners[0].exact_y - corners[1].exact_y) * (corners[0].exact_x - corners[2].exact_x);
        if (part >= 1)              // as the game decides it, from the numbers cut off
            side = (float)((corners[0].x - corners[1].x) * (corners[0].y - corners[2].y) - (corners[0].y - corners[1].y) * (corners[0].x - corners[2].x));
        ShapeCorner to[4];
        ShapeLook look = shadow_face(corners, face->count, side < 0, to);
        shapes_add(list, &look, face->count == 3 ? SHAPE_TRIANGLE : SHAPE_STRIP, to);
    }
}
