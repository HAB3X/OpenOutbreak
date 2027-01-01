#include "meshes.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/port.h"
#include "growing.h"
#include "mesh_list.h"
#include "mesh_place.h"
#include "picture_settings.h"
#include "renderer.h"
#include "texture_parts.h"

enum {
    MESHES = 640,
    // MESH_ bits of the engine
    STRIP_HAS_NUMBERS = 0x1000, STRIP_HAS_MATERIAL = 0x100000, STRIP_HAS_BONES = 0x200000, STRIP_LENGTH = 0x3FFF,
    FORM_TEXTURED = 0x35, FORM_WITH_BONES = 0x135,
    MATERIALS = 32,
};

// The engine's corners
typedef struct PlainCorner {
    float place[3], facing[3];
    uint32_t colour;                      // 0xAARRGGBB
    float texture[2];
} PlainCorner;
typedef struct BoneCorner {
    PlainCorner plain;
    uint32_t bones, weights;              // the first in the highest byte
} BoneCorner;

static Mesh *meshes[MESHES + 1];          // by the engine's number, from 1
static Mesh **unwanted;                   // freed by the game, perhaps still in the list
static uint32_t unwanted_count, unwanted_room;
static uint32_t made;                     // meshes, ever

static void free_mesh(const Graphics *graphics, Mesh *mesh) {
    if (mesh->on_card)
        graphics->free_mesh(mesh->on_card);
    free(mesh->vertices);
    free(mesh->triangles);
    free(mesh->ranges);
    free(mesh);
}

void meshes_picture_drawn(const Graphics *graphics) {
    for (uint32_t i = 0; i < unwanted_count; i++)
        free_mesh(graphics, unwanted[i]);
    unwanted_count = 0;
}

GraphicsMesh *mesh_on_card(const Graphics *graphics, Mesh *mesh) {
    if (mesh->on_card)
        return mesh->on_card;
    uint32_t *corners = malloc((mesh->triangle_numbers + 1) * sizeof *corners);
    if (!corners)
        stop_program("no memory for a mesh of %u corners", mesh->triangle_numbers);
    memcpy(corners, mesh->triangles, mesh->triangle_numbers * sizeof *corners);
    for (uint32_t i = 0; i + 2 < mesh->triangle_numbers; i += 3)
        if (mesh->vertices[corners[i + 2]].turn < 0) {      // every other triangle of a strip goes round the other way
            uint32_t first = corners[i];
            corners[i] = corners[i + 1];
            corners[i + 1] = first;
        }
    mesh->on_card = graphics->make_mesh(mesh->vertices, mesh->vertex_count, corners, mesh->triangle_numbers);
    free(corners);
    return mesh->on_card;
}

// ---- Making a mesh --------------------------------------------------------------------------------------------------------------

// On the PS2 128 is full. 255 becomes 128, and what is not 0 stays above it.
static float ps2_strength(uint32_t byte) { return byte == 255 ? 128 : byte < 2 ? (float)byte : (float)(byte >> 1); }

static MeshVertex read_corner(const MeshSource *source, uint32_t number, bool blended, float turn) {
    if (number >= (uint32_t)source->corner_count)
        stop_program("mesh %u uses corner %u of %d", source->mesh, number, source->corner_count);
    bool with_bones = source->form == FORM_WITH_BONES;
    BoneCorner from = {.bones = 0};
    size_t size = with_bones ? sizeof(BoneCorner) : sizeof(PlainCorner);
    memcpy(&from, (const uint8_t *)game_pointer(source->corners) + number * size, size);
    MeshVertex vertex = {.turn = turn, .blended = blended};
    memcpy(vertex.place, from.plain.place, sizeof vertex.place);
    memcpy(vertex.facing, from.plain.facing, sizeof vertex.facing);
    memcpy(vertex.texture, from.plain.texture, sizeof vertex.texture);
    for (int i = 0; i < 3; i++) {
        uint32_t byte = from.plain.colour >> (16 - 8 * i) & 0xFF;
        vertex.colour[i] = source->light_on_colours ? (float)byte / 255.0f : ps2_strength(byte);
    }
    vertex.colour[3] = ps2_strength(from.plain.colour >> 24);
    for (int i = 0; with_bones && i < (blended ? 4 : 1); i++) {
        vertex.bones[i] = (uint8_t)(from.bones >> (24 - 8 * i));
        vertex.weights[i] = blended ? (float)(from.weights >> (24 - 8 * i) & 0xFF) / 255.0f : 1;
        if (vertex.bones[i] >= BONES)
            stop_program("mesh %u follows bone %u; the engine has %d", source->mesh, vertex.bones[i], BONES);
    }
    return vertex;
}

typedef struct Strip {
    uint32_t length, material;
    bool blended;
    const uint16_t *numbers;              // of its corners
} Strip;

static Strip next_strip(const MeshSource *source, const uint16_t **at) {
    Strip strip = {.length = *(*at)++ & STRIP_LENGTH};
    if (source->flags & STRIP_HAS_MATERIAL)
        strip.material = *(*at)++;
    if (source->flags & STRIP_HAS_BONES)
        strip.blended = *(*at)++ == 1;
    if (strip.material >= MATERIALS)
        stop_program("mesh %u has a material numbered %u", source->mesh, strip.material);
    strip.numbers = *at;
    *at += strip.length;
    return strip;
}

static uint32_t bones_of(const Mesh *mesh) {
    uint32_t used = 0;
    for (uint32_t i = 0; mesh->program->bones && i < mesh->vertex_count; i++)
        for (int k = 0; k < (mesh->vertices[i].blended ? 4 : 1); k++)
            used |= 1u << mesh->vertices[i].bones[k];
    return used;
}

static void find_middle(Mesh *mesh) {
    for (uint32_t i = 0; i < mesh->vertex_count; i++)
        for (int k = 0; k < 3; k++)
            mesh->middle[k] += mesh->vertices[i].place[k] / (float)mesh->vertex_count;
}

static void find_plane(Mesh *mesh) {
    static const float FLAT = 0.03f, SAME_WAY = 0.95f;          // of its size; about 18 degrees
    float facing[3] = {0}, size = 0, thick = 0, all = 0;
    for (uint32_t i = 0; i + 2 < mesh->triangle_numbers; i += 3) {
        const float *a = mesh->vertices[mesh->triangles[i]].place, *b = mesh->vertices[mesh->triangles[i + 1]].place, *c = mesh->vertices[mesh->triangles[i + 2]].place;
        float u[3], v[3];
        for (int k = 0; k < 3; k++) {
            u[k] = b[k] - a[k];
            v[k] = c[k] - a[k];
        }
        float n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        float way = n[0] * facing[0] + n[1] * facing[1] + n[2] * facing[2] < 0 ? -1 : 1;       // both sides of a triangle count as one
        all += sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        for (int k = 0; k < 3; k++)
            facing[k] += way * n[k];
    }
    float length = sqrtf(facing[0] * facing[0] + facing[1] * facing[1] + facing[2] * facing[2]);
    if (all == 0 || length < SAME_WAY * all)
        return;
    for (uint32_t i = 0; i < mesh->vertex_count; i++) {
        float from_middle = 0, off = 0;
        for (int k = 0; k < 3; k++) {
            float d = mesh->vertices[i].place[k] - mesh->middle[k];
            from_middle += d * d;
            off += d * facing[k] / length;
        }
        size = fmaxf(size, sqrtf(from_middle));
        thick = fmaxf(thick, fabsf(off));
    }
    for (int k = 0; k < 3 && thick < FLAT * size; k++)
        mesh->across[k] = facing[k] / length;
}

static void check_source(const MeshSource *source, const GraphicsProgram *program) {
    if (source->mesh == 0 || source->mesh > MESHES)
        stop_program("the engine has no mesh %u", source->mesh);
    if (!program)
        stop_program("mesh %u asks for graphics program %02X, which the port does not have", source->mesh, source->program);
    if (!(source->flags & STRIP_HAS_NUMBERS) || source->form != (program->bones ? FORM_WITH_BONES : FORM_TEXTURED))
        stop_program("mesh %u has the form %X %X, which program %02X does not take", source->mesh, source->flags, source->form, source->program);
}

// One vertex for each corner of a strip, because `turn` changes from corner to corner.
static void add_strip(Mesh *mesh, const MeshSource *source, const Strip *strip) {
    for (uint32_t i = 0; i < strip->length; i++) {
        uint32_t vertex = mesh->vertex_count++;
        mesh->vertices[vertex] = read_corner(source, strip->numbers[i], strip->blended, i % 2 ? -1 : 1);
        for (uint32_t back = 3; i >= 2 && back-- > 0;)
            mesh->triangles[mesh->triangle_numbers++] = vertex - back;
    }
}

uint32_t GAME_CALL g_renderer_mesh_made(uint32_t address) {
    MeshSource source;
    memcpy(&source, game_pointer(address), sizeof source);
    const GraphicsProgram *program = graphics_program(source.program);
    check_source(&source, program);
    uint32_t used = 0, corners = 0;
    const uint16_t *first = game_pointer(source.strips), *at = first;
    for (int32_t i = 0; i < source.strip_count; i++) {
        Strip strip = next_strip(&source, &at);
        corners += strip.length;
        used |= 1u << strip.material;
    }
    Mesh *mesh = calloc(1, sizeof *mesh);
    if (mesh)
        *mesh = (Mesh){program, malloc((corners + 1) * sizeof(MeshVertex)), malloc((3 * corners + 1) * sizeof(uint32_t)),
                       malloc(MATERIALS * sizeof(MeshRange)), 0, 0, 0, NULL, ++made, 0, {0}, {0}};
    if (!mesh || !mesh->vertices || !mesh->triangles || !mesh->ranges)
        stop_program("no memory for a mesh of %u corners", corners);
    for (uint32_t material = 0; material < MATERIALS; material++) {
        if (!(used >> material & 1))
            continue;
        MeshRange *range = &mesh->ranges[mesh->range_count++];
        *range = (MeshRange){material, mesh->triangle_numbers, 0};
        uint32_t first_vertex = mesh->vertex_count;
        at = first;
        for (int32_t i = 0; i < source.strip_count; i++) {
            Strip strip = next_strip(&source, &at);
            if (strip.material == material)
                add_strip(mesh, &source, &strip);
        }
        range->count = mesh->triangle_numbers - range->first;
        find_texture_parts(mesh->vertices, first_vertex, mesh->vertex_count - first_vertex, mesh->triangles + range->first, range->count);
    }
    if (meshes[source.mesh])
        stop_program("the engine makes mesh %u twice", source.mesh);
    find_middle(mesh);
    find_plane(mesh);
    meshes[source.mesh] = mesh;
    mesh->bones = bones_of(mesh);
    return mesh->bones;
}

int32_t GAME_CALL g_renderer_mesh_is_mist(uint32_t number) {
    static const float UPRIGHT = 0.5f, FULL = 128, LARGE = 80;
    const Mesh *mesh = number <= MESHES ? meshes[number] : NULL;
    if (!mesh || fabsf(mesh->across[1]) > UPRIGHT || (mesh->across[0] == 0 && mesh->across[2] == 0))
        return 0;
    float size = 0;
    for (uint32_t i = 0; i < mesh->vertex_count; i++) {
        if (mesh->vertices[i].colour[3] >= FULL)
            return 0;
        size = fmaxf(size, hypotf(mesh->vertices[i].place[0] - mesh->middle[0], mesh->vertices[i].place[2] - mesh->middle[2]));
    }
    return size > LARGE;
}

// How much of a mesh lies well inside a picture, 0 to 1. `at` is its matrix, four rows of four. `camera` has twelve numbers: where it is, its right, its up, and
// ahead; `across` and `down` say how far its picture reaches to each side at a distance of 1. 0 as well when nothing of the mesh is as near to `who` as `near`.
float GAME_CALL g_renderer_mesh_in_picture(uint32_t number, uint32_t at, uint32_t camera, float across, float down, uint32_t who, float near) {
    const Mesh *mesh = number <= MESHES ? meshes[number] : NULL;
    const float *m = game_pointer(at), *c = game_pointer(camera), *w = game_pointer(who);
    uint32_t inside = 0;
    float nearest = INFINITY;
    for (uint32_t i = 0; mesh && i < mesh->vertex_count; i++) {
        const float *own = mesh->vertices[i].place;
        float place[3], seen[3] = {0, 0, 0};
        for (int k = 0; k < 3; k++)
            place[k] = own[0] * m[k] + own[1] * m[4 + k] + own[2] * m[8 + k] + m[12 + k];
        nearest = fminf(nearest, hypotf(place[0] - w[0], place[2] - w[2]));
        for (int way = 0; way < 3; way++)
            for (int k = 0; k < 3; k++)
                seen[way] += (place[k] - c[k]) * c[3 + 3 * way + k];
        inside += seen[2] > 1 && fabsf(seen[0]) < across * seen[2] && fabsf(seen[1]) < down * seen[2];
    }
    return mesh && mesh->vertex_count && nearest <= near ? (float)inside / (float)mesh->vertex_count : 0;
}

void GAME_CALL g_renderer_mesh_freed(uint32_t number) {
    if (number > MESHES || !meshes[number])
        return;                           // the engine also frees a mesh that got no program and was never made
    unwanted = with_room(unwanted, &unwanted_room, unwanted_count + 1, sizeof(Mesh *));
    unwanted[unwanted_count++] = meshes[number];
    meshes[number] = NULL;
}

// ---- Drawing one ----------------------------------------------------------------------------------------------------------------

static uint32_t rows_of(const GraphicsProgram *program) {
    enum { LIGHTS = 10, BONE_ROWS = 7 * BONES, BIGGEST_WITHOUT_BONES = 24 };
    return program->bones ? program->light + LIGHTS + BONE_ROWS : BIGGEST_WITHOUT_BONES;
}

// Whether the light of this mesh is worked out for each dot: a body's with enhanced lighting, and all that a flash shines on.
static bool is_lit_by_dot(const GraphicsProgram *program) {
    if (program->lights == LIGHTS_FAR_AND_NEAR || program->lights == LIGHTS_THREE_FAR)
        return picture_settings().lighting || (program->lights == LIGHTS_FAR_AND_NEAR && lamps_have_flash());
    return program->lights == LIGHTS_ONE_NEAR && thing_is_room(thing_now()) && flashes_on_room(NULL) > 0;
}

static void put_out(MeshConstants *constants, int light) {
    memset(constants->light_colour[light], 0, sizeof constants->light_colour[light]);
    memset(constants->light_ambient[light], 0, sizeof constants->light_ambient[light]);
}

// The lights the game chose give way to all there are; the one on the room has already.
static void take_all_lamps(MeshList *list, const MeshDraw *draw, const MeshPlace *lights) {
    MeshConstants *constants = &list->blocks[draw->block].constants;
    const Lamp *lamps = NULL;
    uint32_t count = 0;
    if (draw->mesh->program->lights == LIGHTS_ONE_NEAR) {
        count = flashes_on_room(&lamps);
    } else if (draw->mesh->program->lights == LIGHTS_FAR_AND_NEAR && lamps_on(lights, constants, &lamps, &count)) {
        put_out(constants, 1);
        put_out(constants, 2);
    }
    mesh_list_note_lamps(list, lamps, count);
    const MeshMoves *moves = &list->moves[list->draw_count - 1];
    place_lamps(draw->mesh->program, list->places + moves->places, &list->cameras[moves->camera], lamps, count, &list->lamps[draw->lamps - 1]);
}

void GAME_CALL g_renderer_mesh_part(uint32_t address) {
    MeshPart part;
    memcpy(&part, game_pointer(address), sizeof part);
    Mesh *mesh = part.mesh <= MESHES ? meshes[part.mesh] : NULL;
    if (!mesh)
        stop_program("the game draws mesh %u, which it has not made", part.mesh);
    uint32_t r = 0;
    while (r < mesh->range_count && mesh->ranges[r].material != part.material)
        r++;
    if (r == mesh->range_count)
        stop_program("mesh %u has no material %u", part.mesh, part.material);
    if (!game_memory_has(part.constants, 16ull * rows_of(mesh->program)))
        stop_program("mesh %u has its constants at %08X, outside the game's memory", part.mesh, part.constants);

    MeshList *list = mesh_list();
    MeshDraw draw = {mesh, mesh->ranges[r].first, mesh->ranges[r].count, list->block_count, mesh->program->bones ? list->bone_count : 0, 0};
    if (mesh->program->bones)
        mesh_list_add_bones(list);
    bool dot_by_dot = is_lit_by_dot(mesh->program);
    if (dot_by_dot) {
        mesh_list_add_lamps(list);
        draw.lamps = list->lamps_count;
    }
    MeshBlock *block = mesh_list_add_block(list);
    read_constants(mesh->program, game_pointer(part.constants), &block->constants, list->bones + draw.bones);
    memcpy(block->constants.material, part.colours.colour, sizeof block->constants.material);
    memcpy(block->constants.material_ambient, part.colours.ambient, sizeof block->constants.material_ambient);
    for (int i = 0; i < 4; i++)
        block->fog_colour[i] = (float)(part.fog_colour >> (i < 3 ? 16 - 8 * i : 24) & 0xFF);
    block->lights = mesh->program->lights;
    block->rules = mesh_rules(mesh->program);
    bool on_room = dot_by_dot && mesh->program->lights == LIGHTS_ONE_NEAR;
    if (on_room)
        put_out(&block->constants, 0);
    if (mesh->program->cuts && dot_by_dot && !on_room)
        block->rules |= MESH_CUT_BY_DOT;  // a body's triangles are small
    else if (mesh->program->cuts) {       // before the rest of the mesh, as the original sends them
        uint32_t first = list->ready_count;
        uint32_t count = mesh_list_add_cut(list, mesh, draw.first, draw.count, &block->constants, list->bones + draw.bones, on_room);
        if (count) {
            MeshBlock *ready = mesh_list_add_block(list);
            block = &list->blocks[draw.block];                       // the list may have moved
            *ready = *block;
            ready->rules = mesh_rules_of_cut(block->rules, on_room);
            ready->effects = renderer_mesh(NULL, mesh_list_add_draw(list, (MeshDraw){NULL, first, count, list->block_count - 1, 0, draw.lamps}), part.textured != 0);
        }
    }
    block->effects = renderer_mesh(mesh, mesh_list_add_draw(list, draw), part.textured != 0);
    mesh_list_note_moves(list, &part, mesh);
    if (dot_by_dot)
        take_all_lamps(list, &draw, &part.place);
}
