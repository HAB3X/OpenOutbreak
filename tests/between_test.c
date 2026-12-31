// Tests of what is known again from one step to the next (drawing/pairs.c) and of the flat pieces between two steps (drawing/flat_between.c).
#include "../drawing/films.h"
#include "../drawing/flat_between.h"
#include "../drawing/pairs.h"
#include "../platform/port.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int passed, failed;

void stop_program(const char *format, ...) {
    printf("stopped: %s\n", format);
    exit(1);
}

static void check(bool good, const char *what) {
    passed += good;
    failed += !good;
    if (!good)
        printf("FAIL: %s\n", what);
}

static void test_pairs(void) {
    int32_t found[4];
    pair_up((const uint64_t[]){7, 5, 9}, 3, (const uint64_t[]){9, 7, 5}, 3, found);
    check(found[0] == 2 && found[1] == 0 && found[2] == 1, "things that change their order are still themselves");
    pair_up((const uint64_t[]){5, 5, 9}, 3, (const uint64_t[]){9, 5, 5}, 3, found);
    check(found[0] == 2 && found[1] == 0 && found[2] == 1, "equal things keep their order");
    pair_up((const uint64_t[]){5, 5, 9}, 3, (const uint64_t[]){5, 9}, 2, found);
    check(found[0] == -1 && found[1] == 2, "one fewer of equal things: nobody can say which has gone");
    pair_up(NULL, 0, (const uint64_t[]){5}, 1, found);
    check(found[0] == -1, "what has just come was nothing before");
}

void renderer_game_size(int32_t *width, int32_t *height) { *width = 512, *height = 448; }

// One step after another, each with a few boxes. A box is given by its place, the picture's place in the texture and its alpha.
static ShapeList steps[2];
static unsigned step;

static void next_step(void) {
    step = !step;
    shapes_clear(&steps[step]);
}

static void box(float x, float s, uint32_t alpha, uint32_t effects) {
    ShapeLook look = {.settings = {{BLEND_ADD, FACTOR_ONE, FACTOR_ZERO}, DEPTH_ALWAYS, false, true}, .scissor = {0, 0, 512, 448},
                      .effects = EFFECT_TEXTURE | effects,
                      .picture = 3, .picture_size = {256, 256}};
    ShapeCorner corners[2] = {{.x = x, .y = 100, .s = s, .t = 0}, {.x = x + 32, .y = 132, .s = s + 32, .t = 32, .colour = alpha << 24}};
    shapes_add(&steps[step], &look, SHAPE_BOX, corners);
}

static Vertex halfway(uint32_t which) {
    flat_between_start(&steps[!step], &steps[step]);
    return flat_between_at(0.5f)[which * 6];
}

static bool near(float a, float b) { return fabsf(a - b) < 1e-3f; }

static void test_slides(void) {
    next_step(), box(100, 0, 0x80, 0), halfway(0);
    next_step(), box(120, 0, 0x80, 0);
    check(near(halfway(0).x, 120), "a cursor that goes to another place is not seen between the two");
    next_step(), box(140, 0, 0x80, 0);
    check(near(halfway(0).x, 130), "what goes on sliding is seen halfway");
    next_step(), box(150, 0, 0x80, 0);
    check(near(halfway(0).x, 145), "also when it becomes slower");
    next_step(), box(300, 0, 0x80, 0);
    check(near(halfway(0).x, 300), "a slide that jumps is not");
}

static void test_pictures(void) {
    next_step(), box(100, 0, 0x80, 0), halfway(0);
    next_step(), box(101, 32, 0x80, 0);
    check(near(halfway(0).x, 101) && near(halfway(0).s, 32), "another picture of the sheet, such as another letter, is not mixed");
    next_step(), box(100, 254, 0x80, 0), halfway(0);
    next_step(), box(100, 2, 0x80, 0);
    check(near(halfway(0).s, 0), "a texture that repeats goes on past its edge");
    next_step(), box(100, 254, 0x80, EFFECT_CLAMP), halfway(0);
    next_step(), box(100, 2, 0x80, EFFECT_CLAMP);
    check(near(halfway(0).s, 2), "one that does not repeat has another picture there");
}

static void test_fades(void) {
    next_step(), box(100, 0, 0x40, 0), halfway(0);
    next_step(), box(100, 0, 0x50, 0);
    check(halfway(0).colour[3] == 0x48, "a fade is seen halfway");
    next_step(), box(100, 0, 0x00, 0);
    check(halfway(0).colour[3] == 0x00, "what is switched off is off at once");
}

static void cover(uint8_t red, uint8_t alpha, uint32_t effects) {
    ShapeLook look = {.settings = {{BLEND_ADD, FACTOR_SOURCE_ALPHA, FACTOR_REST_OF_SOURCE_ALPHA}, DEPTH_ALWAYS, false, true}, .scissor = {0, 0, 512, 448},
                      .effects = effects};
    ShapeCorner corners[2] = {{.x = 0, .y = 0}, {.x = 512, .y = 448, .colour = (uint32_t)alpha << 24 | (uint32_t)red << 16}};
    shapes_add(&steps[step], &look, SHAPE_BOX, corners);
}

static void test_covers(void) {
    enum { GROUND = 0, BLACK = 1 << 8, SHADOWS = 1 << 9 };         // three looks, so that each is known again
    next_step(), cover(0x20, 0x80, GROUND), cover(0, 0x80, BLACK), halfway(0);
    next_step(), cover(0, 0x80, GROUND);
    check(halfway(0).colour[0] == 0, "a ground that turns black as its cover goes does not show its old colour");
    next_step(), cover(0x40, 0x80, GROUND), cover(0, 0x10, BLACK), halfway(0);
    next_step(), cover(0x40, 0x80, GROUND), cover(0, 0x20, BLACK);
    check(halfway(1).colour[3] == 0x18, "a cover that grows darker step by step is seen halfway");
    next_step(), cover(0x40, 0x80, GROUND), cover(0, 0x30, BLACK), cover(0, 0x80, SHADOWS);
    steps[step].pieces[2].fixed = true;
    halfway(0);
    next_step(), cover(0x40, 0x80, GROUND), cover(0, 0x40, BLACK), cover(0, 0x80, SHADOWS);
    steps[step].pieces[2].fixed = true;
    check(halfway(1).colour[3] == 0x38, "also over the layers of a shadow, which are never mixed");
}

// A film with black above and below that grows (films.h), and a caption near its lower edge.
static void film_step(float growth) {
    enum { LINES = 320, HIGH = 448 };
    static char film;
    float half = LINES / 2 * growth;
    ShapeLook look = {.settings = {{BLEND_ADD, FACTOR_ONE, FACTOR_ZERO}, DEPTH_ALWAYS, false, true}, .texture = (GraphicsTexture *)&film, .scissor = {0, 0, 512, HIGH},
                      .effects = EFFECT_TEXTURE, .picture = 7, .picture_size = {512, LINES}};
    ShapeCorner corners[2] = {{.x = 256 - 256 * growth, .y = HIGH / 2 - half}, {.x = 256 + 256 * growth, .y = HIGH / 2 + half, .s = 512, .t = LINES, .colour = 0x80808080}};
    next_step();
    shapes_add(&steps[step], &look, SHAPE_BOX, corners);
    look.texture = (GraphicsTexture *)&steps, look.picture = 3, look.picture_size[0] = look.picture_size[1] = 256;
    shapes_add(&steps[step], &look, SHAPE_BOX, (ShapeCorner[]){{.x = 100, .y = 340}, {.x = 116, .y = 360, .s = 16, .t = 16, .colour = 0x80808080}});
    if (growth > 1)
        film_captions_follow(&steps[step], LINES, growth, (GraphicsTexture *)&film, 512);
}

static void test_films(void) {
    const float growth = 1.25f, down = 160 * 0.25f;
    film_step(1), halfway(0);
    film_step(growth);
    check(near(halfway(0).y, 224 - 200) && near(halfway(1).y, 340 + down), "a film that begins has its size at once, and its caption its place");
    film_step(growth);
    check(near(halfway(0).y, 224 - 200) && near(halfway(1).y, 340 + down), "while it plays both stay");
    film_step(1);
    check(near(halfway(0).y, 64) && near(halfway(1).y, 340), "what comes after it does not shrink there");
}

int main(void) {
    test_pairs();
    test_slides();
    test_pictures();
    test_fades();
    test_covers();
    test_films();
    printf("%d passed, %d failed\n", passed, failed);
    return failed != 0;
}
