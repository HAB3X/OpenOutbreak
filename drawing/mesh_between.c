#include "mesh_between.h"

#include <math.h>
#include <string.h>

#include "graphics.h"
#include "growing.h"
#include "mesh_place.h"
#include "pairs.h"
#include "ways.h"

// The room is measured in centimetres. What goes further or turns more in one step has not moved but jumped. Measured over the whole first scenario:
// limbs turn by up to 110 degrees in a step, and jumps begin at 160 cm. A camera that follows somebody moves by up to 10 cm and turns by up to 1.2 degrees;
// its cuts are all above 58 cm or 7 degrees.
static const float LONGEST_WAY = 150, WIDEST_TURN = 120;
static const float LONGEST_CAMERA_WAY = 25, WIDEST_CAMERA_TURN = 4, MOST_LENS_CHANGE = 0.05f;
// A light that is further from where one was is another light: each mesh gets the nearest ones, and which those are changes as it walks.
static const float LONGEST_LIGHT_WAY = 60, LEAST_SAME_LIGHT_WAY = 0.7f;
// A slide of the texture by more, in parts of its size, is another picture of a sheet.
static const float LONGEST_SLIDE = 0.12f;

typedef struct CameraWay {
    Way view;
    bool cut;
    bool still;                             // neither the camera nor its lens has changed
    const StepCamera *before, *now;
    StepCamera at;                          // at the moment of mesh_between_at
} CameraWay;

typedef struct MeshWay {
    const MeshMoves *before;                // null: drawn as this step has it
    const MeshBlock *block_before;
    bool still;                             // nothing about it differs from the step before but the camera
    uint32_t ways;                          // the first of its matrices' ways
} MeshWay;

static const MeshList *before_list, *now_list;
static CameraWay *cameras;
static MeshWay *meshes;
static Way *ways;
static uint32_t camera_room, mesh_room, way_room, way_count;
static float moment;

// ---- Finding everything again ---------------------------------------------------------------------------------------------------

static float camera_way(const float a[4][4], const float b[4][4]) {
    float sum = 0;
    for (int i = 0; i < 3; i++) {
        // Where the camera stands: the way back through its matrix, which only turns and moves.
        float was = 0, is = 0;
        for (int k = 0; k < 3; k++) {
            was -= a[3][k] * a[i][k];
            is -= b[3][k] * b[i][k];
        }
        sum += (is - was) * (is - was);
    }
    return sqrtf(sum);
}

// In some steps the game hands its camera over twice, and it has moved in between. So what was drawn with a camera tells which one it was.
static uint32_t camera_before(uint32_t camera, const int32_t *partners) {
    for (uint32_t i = 0; i < now_list->draw_count; i++)
        if (now_list->draws[i].mesh && now_list->moves[i].camera == camera && partners[i] >= 0)
            return before_list->moves[partners[i]].camera;
    return camera;
}

static void find_cameras(const int32_t *partners) {
    cameras = with_room(cameras, &camera_room, now_list->camera_count, sizeof *cameras);
    for (uint32_t i = 0; i < now_list->camera_count; i++) {
        CameraWay *camera = &cameras[i];
        uint32_t before = camera_before(i, partners);
        *camera = (CameraWay){.now = &now_list->cameras[i], .cut = true};
        if (before >= before_list->camera_count)
            continue;
        camera->before = &before_list->cameras[before];
        camera->view = way_between(camera->before->view, camera->now->view, WAY_ABOUT_JOINT);
        camera->still = memcmp(camera->before, camera->now, sizeof *camera->now) == 0;
        float lens = camera->now->to_clip[0][0], change = fabsf(camera->before->to_clip[0][0] - lens);
        // A camera with another width is another camera, however near: on the way to it the picture would show what lies beside its set.
        // The player's own camera turns as fast as the hand, and never cuts by itself.
        if (now_list->players_camera || before_list->players_camera) {
            camera->cut = now_list->players_camera != before_list->players_camera;
            continue;
        }
        camera->cut = before_list->widest != now_list->widest || camera_way(camera->before->view, camera->now->view) > LONGEST_CAMERA_WAY || way_turn(&camera->view) > WIDEST_CAMERA_TURN ||
                      change > MOST_LENS_CHANGE * fabsf(lens);
    }
}

static uint64_t key_of_mesh(const MeshList *list, uint32_t draw) {
    const MeshMoves *m = &list->moves[draw];
    uint32_t effect = thing_is_effect(m->thing);
    const uint32_t parts[] = {m->thing.record, m->thing.kind, m->thing.life, effect ? 0 : m->mesh, m->material};
    return key_of(parts, sizeof parts);
}

static const uint64_t *keys_of(const MeshList *list, uint64_t **keys, uint32_t *room) {
    *keys = with_room(*keys, room, list->draw_count, sizeof **keys);
    for (uint32_t i = 0; i < list->draw_count; i++)
        (*keys)[i] = list->draws[i].mesh ? key_of_mesh(list, i) : 0;
    return *keys;
}

#define SAME(part) (memcmp(a->constants.part, b->constants.part, sizeof a->constants.part) == 0)
static bool blocks_match(const MeshBlock *a, const MeshBlock *b) {
    return SAME(scroll) && SAME(fade) && SAME(ambient) && SAME(fog) && SAME(material) && SAME(material_ambient) && SAME(reach) && SAME(light_colour) &&
           SAME(light_ambient) && memcmp(a->fog_colour, b->fog_colour, sizeof a->fog_colour) == 0;
}
#undef SAME

static bool lamps_match(const MeshMoves *a, const MeshMoves *b) {
    return a->lamp_count == b->lamp_count &&
           (!b->lamp_count || memcmp(before_list->room_lamps + a->lamps, now_list->room_lamps + b->lamps, b->lamp_count * sizeof(Lamp)) == 0);
}

// The ways of all of a mesh's matrices. False when it has jumped.
static bool find_ways(const Mesh *mesh, const MeshMoves *from, const MeshMoves *to, MeshWay *way) {
    WayKind kind = mesh->program->bones ? WAY_ABOUT_JOINT : WAY_STRAIGHT;
    uint32_t count = (uint32_t)__builtin_popcount(to->slots);
    way->ways = way_count;
    ways = with_room(ways, &way_room, way_count + count, sizeof *ways);
    for (uint32_t i = 0; i < count; i++) {
        Way *one = &ways[way_count++];
        *one = way_between(before_list->places[from->places + i], now_list->places[to->places + i], kind);
        way->still &= one->still;
        if (!one->still && (way_turn(one) > WIDEST_TURN || !(way_length(one, mesh->middle) <= LONGEST_WAY)))
            return false;
    }
    return true;
}

// A body is mixed as a whole or not at all: else an arm would leave it.
static void leave_out_all_of(Thing thing) {
    for (uint32_t i = 0; i < now_list->draw_count; i++)
        if (now_list->draws[i].mesh && thing.record && now_list->moves[i].thing.record == thing.record)
            meshes[i].before = NULL;
}

void mesh_between_start(const MeshList *before, const MeshList *now) {
    static uint64_t *old_keys, *new_keys;
    static int32_t *partners;
    static uint32_t old_room, new_room, partner_room;
    before_list = before;
    now_list = now;
    way_count = 0;
    keys_of(before, &old_keys, &old_room);
    keys_of(now, &new_keys, &new_room);
    partners = with_room(partners, &partner_room, now->draw_count, sizeof *partners);
    pair_up(old_keys, before->draw_count, new_keys, now->draw_count, partners);
    find_cameras(partners);
    meshes = with_room(meshes, &mesh_room, now->draw_count, sizeof *meshes);
    for (uint32_t i = 0; i < now->draw_count; i++) {
        const Mesh *mesh = now->draws[i].mesh;
        meshes[i] = (MeshWay){0};
        if (!mesh || partners[i] < 0)
            continue;
        const MeshMoves *from = &before->moves[partners[i]], *to = &now->moves[i];
        // In a scene the bodies take another pose with a cut, and effects that face the camera turn with it.
        if (from->slots != to->slots || cameras[to->camera].cut)
            continue;
        const MeshBlock *old = &before->blocks[before->draws[partners[i]].block];
        MeshWay way = {.before = from, .block_before = old};
        way.still = blocks_match(old, &now->blocks[now->draws[i].block]) && memcmp(from->way, to->way, sizeof to->way) == 0 &&
                    memcmp(from->place, to->place, sizeof to->place) == 0 && lamps_match(from, to);
        if (find_ways(mesh, from, to, &way))
            meshes[i] = way;
        else
            meshes[i].still = true;                 // marks a jump for the round below
    }
    for (uint32_t i = 0; i < now->draw_count; i++)
        if (now->draws[i].mesh && !meshes[i].before && meshes[i].still)
            leave_out_all_of(now->moves[i].thing);
}

// ---- At one moment --------------------------------------------------------------------------------------------------------------

static void mix(const float *from, const float *to, int count, float *result) {
    for (int i = 0; i < count; i++)
        result[i] = moment >= 1 ? to[i] : mixed(from[i], to[i], moment);
}

void mesh_between_at(float part) {
    moment = part;
    for (uint32_t i = 0; i < now_list->camera_count; i++) {
        CameraWay *camera = &cameras[i];
        camera->at = *camera->now;
        if (camera->cut || part >= 1)
            continue;
        way_at(&camera->view, part, camera->at.view);
        mix(camera->before->to_screen[0], camera->now->to_screen[0], 16, camera->at.to_screen[0]);
        mix(camera->before->to_clip[0], camera->now->to_clip[0], 16, camera->at.to_clip[0]);
    }
}

const StepCamera *mesh_between_camera(uint32_t camera) { return &cameras[camera].at; }
bool mesh_between_camera_cut(uint32_t camera) { return cameras[camera].cut; }

int32_t mesh_between_partner(uint32_t draw) { return meshes[draw].before ? (int32_t)(meshes[draw].before - before_list->moves) : -1; }

// Which of the step before's lights light `n` of this step is, or -1.
static int same_light(const GraphicsProgram *program, const MeshMoves *from, const MeshMoves *to, int n) {
    if (program->lights == LIGHTS_THREE_FAR || (program->lights == LIGHTS_FAR_AND_NEAR && n == 0)) {
        const float *a = from->way[n], *b = to->way[n];
        float both = sqrtf((a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) * (b[0] * b[0] + b[1] * b[1] + b[2] * b[2]));
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] >= LEAST_SAME_LIGHT_WAY * both ? n : -1;
    }
    int first = program->lights == LIGHTS_FAR_AND_NEAR ? 1 : 0, last = program->lights == LIGHTS_FAR_AND_NEAR ? 2 : 0, found = -1;
    float nearest = LONGEST_LIGHT_WAY * LONGEST_LIGHT_WAY;
    for (int k = first; k <= last; k++) {
        float x = from->place[k][0] - to->place[n][0], y = from->place[k][1] - to->place[n][1], z = from->place[k][2] - to->place[n][2];
        float away = x * x + y * y + z * z;
        if (away < nearest || (away == nearest && k == n)) {
            nearest = away;
            found = k;
        }
    }
    return found;
}

static void mix_lights(const GraphicsProgram *program, const MeshMoves *from, const MeshConstants *old, MeshMoves *moves, MeshConstants *constants) {
    MeshMoves to = *moves;
    for (int n = 0; n < (program->lights == LIGHTS_ONE_NEAR ? 1 : 3); n++) {
        int k = same_light(program, from, &to, n);
        if (k < 0)
            continue;
        mix(from->way[k], to.way[n], 3, moves->way[n]);
        mix(from->place[k], to.place[n], 3, moves->place[n]);
        mix(&old->reach[k], &constants->reach[n], 1, &constants->reach[n]);
        mix(old->light_colour[k], constants->light_colour[n], 4, constants->light_colour[n]);
        mix(old->light_ambient[k], constants->light_ambient[n], 4, constants->light_ambient[n]);
    }
}

// The same lamps in the room, part of the way from how each was before. One that was not there is as this step has it.
static void mix_lamps(const MeshMoves *from, const MeshMoves *to, Lamp mixed_lamps[LAMPS]) {
    const Lamp *old = before_list->room_lamps + from->lamps, *now = now_list->room_lamps + to->lamps;
    for (uint32_t i = 0; i < to->lamp_count; i++) {
        uint32_t k = 0;
        mixed_lamps[i] = now[i];
        while (k < from->lamp_count && old[k].number != now[i].number)
            k++;
        if (k == from->lamp_count)
            continue;
        mix(old[k].place, now[i].place, 3, mixed_lamps[i].place);
        mix(&old[k].reach, &now[i].reach, 1, &mixed_lamps[i].reach);
        mix(old[k].colour, now[i].colour, 3, mixed_lamps[i].colour);
        mix(old[k].ambient, now[i].ambient, 3, mixed_lamps[i].ambient);
    }
}

// The texture's slide. Past its edge a texture begins again, so the short way round is the right one.
static void mix_slide(const MeshConstants *old, MeshConstants *constants) {
    float move[2];
    for (int i = 0; i < 2; i++) {
        move[i] = constants->scroll[2][i] - old->scroll[2][i];
        move[i] -= roundf(move[i]);
        if (fabsf(move[i]) > LONGEST_SLIDE || fabsf(constants->scroll[i][i] - old->scroll[i][i]) > LONGEST_SLIDE)
            return;
    }
    for (int i = 0; i < 2 && moment < 1; i++) {
        mix(old->scroll[i], constants->scroll[i], 2, constants->scroll[i]);
        constants->scroll[2][i] -= move[i] * (1 - moment);
    }
}

static void mix_block(const Mesh *mesh, const MeshWay *way, MeshMoves *moves, MeshBlock *block) {
    const MeshConstants *old = &way->block_before->constants;
    MeshConstants *now = &block->constants;
    mix(old->ambient, now->ambient, 4, now->ambient);
    mix(old->fade, now->fade, 4, now->fade);
    mix(old->fog, now->fog, 2, now->fog);
    mix(old->material, now->material, 4, now->material);
    mix(old->material_ambient, now->material_ambient, 4, now->material_ambient);
    mix(way->block_before->fog_colour, block->fog_colour, 4, block->fog_colour);
    mix_slide(old, now);
    if (mesh->program->light && way->block_before->lights == block->lights)
        mix_lights(mesh->program, way->before, old, moves, now);
}

// Both of a draw's records as this step has them.
static const MeshDraw *add_unchanged(uint32_t draw, MeshList *list, const MeshDraw **cut) {
    const MeshDraw *own = &now_list->draws[draw], *own_cut = draw > 0 && !now_list->draws[draw - 1].mesh ? own - 1 : NULL;
    MeshDraw copy = *own;
    copy.block = list->block_count;
    *mesh_list_add_block(list) = now_list->blocks[own->block];
    if (own->mesh->program->bones) {
        copy.bones = list->bone_count;
        memcpy(mesh_list_add_bones(list), &now_list->bones[own->bones], BONES * sizeof(Bone));
    }
    if (own->lamps) {
        *mesh_list_add_lamps(list) = now_list->lamps[own->lamps - 1];
        copy.lamps = list->lamps_count;
    }
    if (own_cut) {
        MeshDraw copy_of_cut = {NULL, list->ready_count, own_cut->count, list->block_count, 0, copy.lamps};
        *mesh_list_add_block(list) = now_list->blocks[own_cut->block];
        list->ready = with_room(list->ready, &list->ready_room, list->ready_count + own_cut->count, sizeof *list->ready);
        memcpy(&list->ready[list->ready_count], &now_list->ready[own_cut->first], own_cut->count * sizeof *list->ready);
        list->ready_count += own_cut->count;
        mesh_list_add_draw(list, copy_of_cut);
    }
    const MeshDraw *made = mesh_list_add_draw(list, copy);
    *cut = own_cut ? made - 1 : NULL;
    return made;
}

const MeshDraw *mesh_between_add(uint32_t draw, MeshList *list, const MeshDraw **cut) {
    const MeshDraw *own = &now_list->draws[draw];
    const Mesh *mesh = own->mesh;
    const MeshWay *way = &meshes[draw];
    MeshMoves moves = now_list->moves[draw];
    const CameraWay *camera = &cameras[moves.camera];
    if ((!way->before || way->still) && (camera->cut || camera->still))
        return add_unchanged(draw, list, cut);

    float places[BONES][4][4];
    for (int i = 0, count = __builtin_popcount(moves.slots); i < count; i++) {
        if (way->before)
            way_at(&ways[way->ways + (uint32_t)i], moment, places[i]);
        else
            memcpy(places[i], now_list->places[moves.places + (uint32_t)i], sizeof places[i]);
    }
    MeshDraw made = {mesh, own->first, own->count, list->block_count, mesh->program->bones ? list->bone_count : 0, 0};
    Bone *bones = NULL;
    if (mesh->program->bones) {
        bones = mesh_list_add_bones(list);
        memcpy(bones, &now_list->bones[own->bones], BONES * sizeof *bones);
    }
    MeshBlock *block = mesh_list_add_block(list);
    *block = now_list->blocks[own->block];
    if (way->before)
        mix_block(mesh, way, &moves, block);
    place_mesh(mesh->program, &moves, places, &camera->at, &block->constants, bones);
    if (own->lamps) {
        Lamp lamps[LAMPS];
        const Lamp *used = now_list->room_lamps + moves.lamps;
        if (way->before) {
            mix_lamps(way->before, &moves, lamps);
            used = lamps;
        }
        MeshLamps *all = mesh_list_add_lamps(list);
        made.lamps = list->lamps_count;
        place_lamps(mesh->program, places, &camera->at, used, moves.lamp_count, all);
    }
    uint32_t first = list->ready_count;
    uint32_t count = mesh->program->cuts && !(block->rules & MESH_CUT_BY_DOT) ? mesh_list_add_cut(list, mesh, made.first, made.count, &block->constants, bones, made.lamps) : 0;
    if (count) {
        MeshBlock *ready = mesh_list_add_block(list);
        *ready = list->blocks[made.block];
        ready->rules = mesh_rules_of_cut(ready->rules, made.lamps);
        mesh_list_add_draw(list, (MeshDraw){NULL, first, count, list->block_count - 1, 0, made.lamps});
    }
    const MeshDraw *result = mesh_list_add_draw(list, made);
    *cut = count ? result - 1 : NULL;
    return result;
}
