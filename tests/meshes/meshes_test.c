// The PC's side of the mesh tests. Takes the place of the engine's queue of drawing lists: once the engine has started, it has the game's
// own C draw meshes of the player's disc one by one, and writes what would go to the PS2's graphics processor to a file.
// MESHES_LIST names the meshes, a model on each line: first byte in the disc image, size, settings, first mesh, count. MESHES_OUT is the
// file: records of {program number, count of words} and the words, as tests/original_programs reads them.
// In the program with the port's own mesh calls (port/drawing/meshes.c) nothing would go to the PS2. There the words are our list of draws:
// for each draw its constants, its bones if the program has any, the count of its triangles' corners, and the corners.
#include "../../drawing/mesh_list.h"
#include "../../platform/port.h"
#include "draw_mesh.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    ENGINE_READY = 10,                                  // game steps
    MODEL = 0x0A000000, MODEL_ROOM = 0x00400000,        // our own piece of the game's range
    SCENE = MODEL + MODEL_ROOM, WORK = SCENE + 0x10000, WORK_ROOM = 0x00400000,
    MOST_WORDS = 1 << 22,
};
enum { TAG_CNT = 1, TAG_NEXT = 2, TAG_REF = 3, TAG_CALL = 5, TAG_RET = 6, TAG_END = 7 };

void GAME_CALL g_Test_DrawMesh(uint32_t scene, uint32_t model, uint32_t mesh);

static bool drawing;
static uint32_t words[MOST_WORDS], word_count;

static void add(const void *data, size_t size) {
    if (4 * (size_t)word_count + size > sizeof words)
        stop_program("a mesh is too large for the test");
    memcpy(words + word_count, data, size);
    word_count += (uint32_t)(size / 4);
}

static void add_quadwords(uint32_t address, uint32_t count) {
    if (!game_memory_has(address, 16ull * count))
        stop_program("a mesh's list leads to %08X, outside the game's memory", address);
    add(game_pointer(address), 16 * count);
}

static void add_our_list(void) {
    const MeshList *list = mesh_list();
    for (uint32_t i = 0; i < list->draw_count; i++) {
        const MeshDraw *draw = &list->draws[i];
        if (!draw->mesh)                                // the cut triangles are drawing/mesh_cut.c's, which has its own test
            continue;
        add(&list->blocks[draw->block].constants, sizeof(MeshConstants));
        if (draw->mesh->program->bones)
            add(&list->bones[draw->bones], BONES * sizeof *list->bones);
        add(&draw->count, sizeof draw->count);
        for (uint32_t k = 0; k < draw->count; k++)
            add(&draw->mesh->vertices[draw->mesh->triangles[draw->first + k]], sizeof(MeshVertex));
    }
    mesh_list_next();
}

static void follow(uint32_t at) {
    uint32_t back[2];
    for (int depth = 0;;) {
        uint32_t tag[4];                                // the second half goes to the processor too, before the data
        memcpy(tag, game_pointer(at), sizeof tag);
        add(tag + 2, 8);
        uint32_t count = tag[0] & 0xFFFF, kind = tag[0] >> 28 & 7, after = at + 16 + 16 * count;
        add_quadwords(kind == TAG_REF ? tag[1] : at + 16, count);
        switch (kind) {
        case TAG_CNT: at = after; break;
        case TAG_NEXT: at = tag[1]; break;
        case TAG_REF: at += 16; break;
        case TAG_CALL: back[depth++] = after; at = tag[1]; break;
        case TAG_RET: at = back[--depth]; break;
        case TAG_END: return;
        default: stop_program("a mesh's list has a tag of kind %u", kind);
        }
    }
}

static void draw_model(FILE *out, TestScene *scene, uint32_t first, uint32_t count) {
    for (uint32_t mesh = first; mesh < first + count; mesh++) {
        word_count = 0;
        scene->chance = scene->chance * 69069 + 1;
        scene->inside = mesh & 1;
        g_Test_DrawMesh(SCENE, MODEL, mesh);
        if (scene->program < 0)
            continue;
        add_our_list();
        uint32_t head[2] = {(uint32_t)scene->program, word_count};
        fwrite(head, sizeof head, 1, out);
        fwrite(words, 4, word_count, out);
    }
}

static void draw_all(void) {
    FILE *list = fopen(getenv("MESHES_LIST"), "r"), *out = fopen(getenv("MESHES_OUT"), "wb"), *disc = fopen(getenv("MESHES_DISC"), "rb");
    if (!list || !out || !disc)
        stop_program("the mesh test cannot open its files");
    if (!game_memory_open(MODEL, WORK + WORK_ROOM - MODEL))
        stop_program("no memory for the mesh test");
    TestScene *scene = game_pointer(SCENE);
    scene->work_memory = WORK - 0x200000 + 0x10000;     // the loader works from 2 MB in
    scene->chance = 1;
    unsigned long long start;
    uint32_t size, first, count;
    while (fscanf(list, "%llu %u %x %u %u", &start, &size, &scene->settings, &first, &count) == 5) {
        if (size > MODEL_ROOM || fseeko(disc, (off_t)start, SEEK_SET) != 0 || fread(game_pointer(MODEL), 1, size, disc) != size)
            stop_program("the mesh test cannot read a model of %u bytes", size);
        draw_model(out, scene, first, count);
    }
    if (fclose(out) != 0)
        stop_program("the mesh test cannot write its file");
}

int32_t GAME_CALL g_DmaQueue_AddChain(int32_t kind, uint32_t chain, uint32_t last, uint32_t control) {
    (void)kind, (void)last, (void)control;
    if (drawing) {
        follow(chain & 0x0FFFFFFF);
    } else if (game_step() >= ENGINE_READY) {
        drawing = true;
        draw_all();
        exit(0);
    }
    return 1;
}
