// Tests of meshes and shadows between two steps (drawing/mesh_between.c, shadow_between.c): a camera and one body, made by hand.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../drawing/mesh_between.h"
#include "../drawing/mesh_place.h"
#include "../drawing/renderer.h"
#include "../drawing/shadow_between.h"
#include "../platform/port.h"

static int passed, failed;
static ShapeList drawn;

void stop_program(const char *format, ...) {
    printf("stopped: %s\n", format);
    exit(1);
}
void renderer_step_drawn(void) {}
uint32_t game_step(void) { return 0; }
void renderer_add_shape(const ShapeLook *look, enum ShapeKind kind, const ShapeCorner *corners) { (void)look, (void)kind, (void)corners; }
void renderer_game_size(int32_t *width, int32_t *height) { *width = 512, *height = 448; }
void game_function_given(const char *name, uint32_t first, uint32_t second);
void GAME_CALL g_renderer_shadow_solid(uint32_t address);

static void check(bool good, const char *what) {
    passed += good;
    failed += !good;
    if (!good)
        printf("FAIL: %s\n", what);
}

enum { SLOTS = 0x100000, VIEW = 0x101000, TO_SCREEN = 0x101040, TO_CLIP = 0x101080, SHADOW = 0x102000, BODY = 0x103000 };

static void at_place(uint32_t address, float x, float y, float z) {
    const float m[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {x, y, z, 1}};
    memcpy(game_pointer(address), m, sizeof m);
}

// The PS2's: 2048 is the middle, and w is how far in front of the camera a place is.
static void make_lens(void) {
    const float to_screen[4][4] = {{800, 0, 0, 0}, {0, -800, 0, 0}, {-2048, -2048, 0, -1}, {0, 0, 1000, 0}};
    memcpy(game_pointer(TO_SCREEN), to_screen, sizeof to_screen);
    memcpy(game_pointer(TO_CLIP), to_screen, sizeof to_screen);
}

static Mesh mesh;
static MeshVertex corners[3] = {{.place = {0, 0, 0}, .turn = 1}, {.place = {1, 0, 0}, .turn = -1}, {.place = {0, 1, 0}, .turn = 1}};
static uint32_t triangle[3] = {0, 1, 2};

static void step(float camera_x, float body_x) {
    mesh_list_next();
    MeshList *list = mesh_list();
    at_place(VIEW, -camera_x, 0, 0);
    at_place(SLOTS, body_x, 0, -300);
    game_function_given("Model_DrawParts", BODY, 0);
    memset(mesh_list_add_block(list), 0, sizeof(MeshBlock));
    mesh_list_add_draw(list, (MeshDraw){&mesh, 0, 3, list->block_count - 1, 0, 0});
    mesh_list_note_moves(list, &(MeshPart){.place = {.slots = SLOTS, .view = VIEW, .to_screen = TO_SCREEN, .to_clip = TO_CLIP}}, &mesh);
    // As the game would have filled it
    place_mesh(mesh.program, &list->moves[0], list->places, &list->cameras[0], &list->blocks[0].constants, NULL);
}

// Where the body is seen halfway to this step: across, before the division by its distance, in the room's own measure.
static float seen_halfway(void) {
    static MeshList made;
    const MeshDraw *cut;
    mesh_list_empty(&made);
    mesh_between_start(mesh_list_before(), mesh_list());
    mesh_between_at(0.5f);
    const MeshDraw *draw = mesh_between_add(0, &made, &cut);
    return (made.blocks[draw->block].constants.to_screen[3][0] - 2048 * 300) / 800;
}

static bool near(float a, float b) { return fabsf(a - b) < 0.01f; }

static void test_bodies(void) {
    mesh = (Mesh){.program = graphics_program(0x08), .vertices = corners, .triangles = triangle, .vertex_count = 3, .triangle_numbers = 3, .made = 1};
    step(0, 0), step(0, 10);
    check(near(seen_halfway(), 5), "a body is seen halfway");
    step(8, 20);
    check(near(seen_halfway(), 15 - 4), "so is it with a camera that follows it");
    step(8, 220);
    check(near(seen_halfway(), 220 - 8), "a body that jumps is where it is now");
    step(500, 240);
    check(near(seen_halfway(), 240 - 500), "over a cut nothing is mixed: in a scene the bodies change their pose with it");
    step(502, 250);
    mesh_list()->widest = 1777;
    check(near(seen_halfway(), 250 - 502), "a camera that may show its room wider is another one, however near: nothing beside its set is seen on the way");
    step(502, 250);
    game_function_given("Effect_Free", BODY, 0);
    step(502, 260);
    check(near(seen_halfway(), 260 - 502), "a record that was let go of is something else now");
}

static void test_lens(void) {
    make_lens();
    step(0, 100), step(0, 100);
    float *scale = &((float *)game_pointer(TO_SCREEN))[0];
    *scale = 820;
    ((float *)game_pointer(TO_CLIP))[0] = 820;
    step(0, 100);
    check(near(seen_halfway(), 100 * 810 / 800.0f), "a camera that only changes its lens is mixed too");
    make_lens();
}

static void shadow_step(float body_z) {
    ShadowSolid solid = {.body = BODY, .view = VIEW, .to_screen = TO_SCREEN, .to_clip = TO_CLIP};
    shadow_between_next();
    step(0, 0);
    for (int i = 0; i < SHADOW_POINTS; i++)
        for (int k = 0; k < 3; k++)
            solid.points[i][k] = i >> k & 1 ? 5 : -5;
    for (int i = 0; i < 4; i++)
        solid.bone[i][i] = solid.onto_floor[i][i] = 1;
    solid.bone[3][2] = body_z;
    memcpy(game_pointer(SHADOW), &solid, sizeof solid);
    g_renderer_shadow_solid(SHADOW);
    shadow_between_note_face((const ShadowCorner[]){{.point = 0}, {.point = 1}, {.point = 2}}, 3);
}

static uint32_t faces_halfway(void) {
    shapes_clear(&drawn);
    mesh_between_start(mesh_list_before(), mesh_list());
    mesh_between_at(0.5f);
    shadow_between_start();
    shadow_between_add(&drawn, 0.5f);
    return drawn.piece_count;
}

// Of the first corner of the face when the step is over.
static float own_place(void) {
    static ShapeList own;
    shapes_clear(&own);
    mesh_between_at(1);
    shadow_between_add(&own, 1);
    return own.vertices[0].x;
}

static void test_shadows(void) {
    shadow_step(-300), shadow_step(-310);
    check(faces_halfway() == 1, "a shadow is drawn halfway");
    shadow_step(140), shadow_step(-100);
    check(faces_halfway() == 1 && drawn.vertices[0].x == own_place(),
          "one that is too near to the camera halfway is drawn where the step has it: left out, it would flicker");
}

int main(void) {
    if (!game_memory_start())
        return 1;
    make_lens();
    test_bodies();
    test_lens();
    test_shadows();
    printf("%d passed, %d failed\n", passed, failed);
    return failed != 0;
}
