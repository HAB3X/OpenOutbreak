#include "mesh_list.h"

#include <string.h>

#include "../platform/port.h"
#include "growing.h"
#include "shapes.h"
#include "texture_parts.h"

static MeshList lists[2];                 // the present step's and the one before
static unsigned present;

Meshes mesh_list_for_card(const MeshList *list) {
    return (Meshes){list->blocks, list->bones, list->lamps, list->ready, list->block_count, list->bone_count, list->ready_count, list->lamps_count};
}

MeshList *mesh_list(void) { return &lists[present]; }
const MeshList *mesh_list_before(void) { return &lists[!present]; }

void mesh_list_empty(MeshList *list) {
    list->draw_count = list->block_count = list->bone_count = list->ready_count = list->place_count = list->camera_count = list->lamps_count =
        list->room_lamp_count = 0;
    list->widest = 0;
    list->players_camera = 0;
}

void mesh_list_next(void) {
    present = !present;
    mesh_list_empty(mesh_list());
}

void mesh_list_place(MeshList *list, const View *view) {
    enum { MIDDLE = 2048 };               // the middle of the picture, in the PS2's drawing area; so it is of a wider one
    // The PS2 takes each dot's colour at its upper left corner, a graphics card at its middle: half a dot of the target (shapes_place).
    float across = 2 / view->width * (float)view->tv_across / (float)view->across, down = -2 / view->height;
    float right = 1 / (float)view->across, lower = -1 / (float)view->down;
    bool game_size = (float)view->across == view->width && (float)view->down == view->height;
    for (uint32_t i = 0; i < list->block_count; i++) {
        MeshBlock *block = &list->blocks[i];
        block->rules = (block->rules & ~(uint32_t)MESH_IN_STEPS) | (game_size ? MESH_IN_STEPS : 0u);
        memcpy(block->target, (float[4]){across, down, right - MIDDLE * across, lower - MIDDLE * down}, sizeof block->target);
    }
}

static bool moves_texture(const MeshConstants *constants) {
    const float (*s)[4] = constants->scroll;
    return s[0][0] != 1 || s[0][1] != 0 || s[1][0] != 0 || s[1][1] != 1 || s[2][0] != 0 || s[2][1] != 0;
}

// A corner that a cut has made, between the three of its triangle.
static MeshVertex between_corners(const Mesh *mesh, const uint32_t numbers[3], const float shares[3]) {
    MeshVertex made = mesh->vertices[numbers[0]];
    made.turn = 1;
    for (int i = 0; i < 3; i++)
        made.place[i] = made.facing[i] = 0;
    for (int i = 0; i < 4; i++)
        made.colour[i] = 0;
    made.texture[0] = made.texture[1] = 0;
    for (int k = 0; k < 3; k++) {
        const MeshVertex *from = &mesh->vertices[numbers[k]];
        for (int i = 0; i < 3; i++) {
            made.place[i] += from->place[i] * shares[k];
            made.facing[i] += from->facing[i] * shares[k];
        }
        for (int i = 0; i < 4; i++)
            made.colour[i] += from->colour[i] * shares[k];
        for (int i = 0; i < 2; i++)
            made.texture[i] += from->texture[i] * shares[k];
    }
    return made;
}

uint32_t mesh_list_add_cut(MeshList *list, const Mesh *mesh, uint32_t first, uint32_t count, const MeshConstants *constants, const Bone *bones,
                           bool lit_later) {
    uint32_t before = list->ready_count;
    for (uint32_t i = first; i < first + count; i += 3) {
        ShadedCorner corners[3], cut[MOST_CORNERS];
        for (int k = 0; k < 3; k++)
            shade_corner(mesh->program, constants, bones, &mesh->vertices[mesh->triangles[i + (uint32_t)k]], &corners[k]);
        if (judge_triangle(mesh->program, corners) != TRIANGLE_CUT)
            continue;
        // The places of a cut triangle have moved with the texture already, its part has not.
        uint32_t part = moves_texture(constants) ? WHOLE_TEXTURE : mesh->vertices[mesh->triangles[i]].part;
        int32_t left = cut_triangle(mesh->program, constants, corners, cut);
        list->ready = with_room(list->ready, &list->ready_room, list->ready_count + 3 * MOST_CORNERS, sizeof *list->ready);
        MeshVertex made[MOST_CORNERS];
        for (int32_t k = 0; k < left; k++)
            made[k] = lit_later ? between_corners(mesh, &mesh->triangles[i], cut[k].shares) : ready_corner(&cut[k], part);
        for (int32_t k = 2; k < left; k++) {
            list->ready[list->ready_count++] = made[0];
            list->ready[list->ready_count++] = made[k - 1];
            list->ready[list->ready_count++] = made[k];
        }
    }
    return list->ready_count - before;
}

MeshDraw *mesh_list_add_draw(MeshList *list, MeshDraw draw) {
    list->draws = with_room(list->draws, &list->draw_room, list->draw_count + 1, sizeof *list->draws);
    list->draws[list->draw_count] = draw;
    return &list->draws[list->draw_count++];
}

MeshBlock *mesh_list_add_block(MeshList *list) {
    list->blocks = with_room(list->blocks, &list->block_room, list->block_count + 1, sizeof *list->blocks);
    return &list->blocks[list->block_count++];
}

Bone *mesh_list_add_bones(MeshList *list) {
    list->bones = with_room(list->bones, &list->bone_room, list->bone_count + BONES, sizeof *list->bones);
    list->bone_count += BONES;
    return &list->bones[list->bone_count - BONES];
}

MeshLamps *mesh_list_add_lamps(MeshList *list) {
    list->lamps = with_room(list->lamps, &list->lamps_room, list->lamps_count + 1, sizeof *list->lamps);
    return &list->lamps[list->lamps_count++];
}

void mesh_list_note_lamps(MeshList *list, const Lamp *lamps, uint32_t count) {
    MeshMoves *moves = &list->moves[list->draw_count - 1];
    moves->lamps = list->room_lamp_count;
    moves->lamp_count = count;
    list->room_lamps = with_room(list->room_lamps, &list->room_lamp_room, list->room_lamp_count + count + 1, sizeof *list->room_lamps);
    memcpy(&list->room_lamps[list->room_lamp_count], lamps, count * sizeof *lamps);
    list->room_lamp_count += count;
}

uint32_t mesh_list_camera(uint32_t view, uint32_t to_screen, uint32_t to_clip) {
    MeshList *list = mesh_list();
    StepCamera camera;
    memcpy(camera.view, game_pointer(view), sizeof camera.view);
    memcpy(camera.to_screen, game_pointer(to_screen), sizeof camera.to_screen);
    memcpy(camera.to_clip, game_pointer(to_clip), sizeof camera.to_clip);
    for (uint32_t i = list->camera_count; i-- > 0;)
        if (memcmp(&list->cameras[i], &camera, sizeof camera) == 0)
            return i;
    list->cameras = with_room(list->cameras, &list->camera_room, list->camera_count + 1, sizeof *list->cameras);
    list->cameras[list->camera_count] = camera;
    return list->camera_count++;
}

void mesh_list_note_moves(MeshList *list, const MeshPart *part, const Mesh *mesh) {
    uint32_t slots = mesh->program->bones ? mesh->bones : 1;
    const MeshPlace *from = &part->place;
    uint32_t camera = mesh_list_camera(from->view, from->to_screen, from->to_clip);
    MeshMoves moves = {thing_now(), mesh->made, part->material, camera, slots, list->place_count, {{0}}, {{0}}, 0, 0};
    memcpy(moves.way, from->way, sizeof moves.way);
    memcpy(moves.place, from->place, sizeof moves.place);
    list->places = with_room(list->places, &list->place_room, list->place_count + BONES, sizeof *list->places);
    const uint8_t *matrices = game_pointer(from->slots);
    for (uint32_t i = 0; i < BONES; i++)
        if (slots >> i & 1)
            memcpy(list->places[list->place_count++], matrices + i * sizeof *list->places, sizeof *list->places);
    list->moves = with_room(list->moves, &list->move_room, list->draw_count, sizeof *list->moves);
    list->moves[list->draw_count - 1] = moves;
}
