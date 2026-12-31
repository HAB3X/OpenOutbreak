// The shadows characters throw. A second picture counts, dot by dot, the faces of the shadows' solids that lie in front of what the camera
// sees: each front adds one step, each back takes one away. What is left above the start is in shadow, and is taken from the picture.
#include "shadows.h"

#include <string.h>

#include "../platform/port.h"
#include "picture_settings.h"
#include "renderer.h"
#include "shadow_between.h"

// The PS2 counts in steps of 0x38 from 0x80, and adds and takes away so that one step or several leave 0x38, and none leaves 0. Its
// picture has 5 bits a colour. Ours has 8, so the sum differs a little to come to the same.
enum { START = 0x80, STEP = 0x38, TO_THE_TOP = 0xFF - START - STEP, TAKEN = START + TO_THE_TOP };
enum { PS2_MIDDLE = 2048, STEPS_A_DOT = 16 };

static const Blend REPLACE = {BLEND_ADD, FACTOR_ONE, FACTOR_ZERO}, ADD = {BLEND_ADD, FACTOR_ONE, FACTOR_ONE},
                   TAKE = {BLEND_TARGET_LESS_SOURCE, FACTOR_ONE, FACTOR_ONE};

static ShapeLook look_with(Blend blend, bool counting) {
    int32_t width, height;
    renderer_game_size(&width, &height);
    return (ShapeLook){.settings = {blend, DEPTH_ALWAYS, false, true}, .scissor = {0, 0, width, height},
                       .effects = ALPHA_ALWAYS << EFFECT_ALPHA_TEST_SHIFT, .into_second = counting};
}

static void whole_picture(const ShapeLook *look, uint32_t grey) {
    float width = (float)look->scissor.width, height = (float)look->scissor.height;
    ShapeCorner corners[2] = {{0}, {.x = width, .y = height, .s = width, .t = height, .colour = 0x80000000 | grey * 0x010101}};
    renderer_add_shape(look, SHAPE_BOX, corners);
}

void GAME_CALL g_renderer_shadows_begin(void) {
    ShapeLook look = look_with(REPLACE, true);
    whole_picture(&look, START);
}

ShapeLook shadow_face(const ShadowCorner *from, int32_t count, bool front, ShapeCorner to[4]) {
    ShapeLook look = look_with(front ? ADD : TAKE, true);
    look.settings.depth_test = DEPTH_ABOVE;
    bool exact = picture_settings().shadows != SHADOWS_ORIGINAL;
    for (int32_t i = 0; i < count; i++) {
        to[i].x = (exact ? from[i].exact_x : (float)from[i].x) / STEPS_A_DOT - PS2_MIDDLE + (float)look.scissor.width / 2;
        to[i].y = (exact ? from[i].exact_y : (float)from[i].y) / STEPS_A_DOT - PS2_MIDDLE + (float)look.scissor.height / 2;
        to[i].z = from[i].z;
        to[i].s = to[i].t = 0;
        to[i].colour = 0x80000000 | STEP * 0x010101;
    }
    return look;
}

void GAME_CALL g_renderer_shadow_face(uint32_t corners, int32_t count, int32_t front) {
    ShadowCorner from[4];
    ShapeCorner to[4];
    memcpy(from, game_pointer(corners), (size_t)count * sizeof *from);
    ShapeLook look = shadow_face(from, count, front != 0, to);
    shadow_between_note_face(from, count);
    renderer_add_shape(&look, count == 3 ? SHAPE_TRIANGLE : SHAPE_STRIP, to);
}

void GAME_CALL g_renderer_shadows_end(uint32_t darkness) {
    ShapeLook up = look_with(ADD, true), down = look_with(TAKE, true), over = look_with(TAKE, false);
    whole_picture(&up, TO_THE_TOP);
    whole_picture(&down, TAKEN);
    over.texture = SECOND_PICTURE;
    over.effects |= EFFECT_TEXTURE | EFFECT_SHARP | EFFECT_CLAMP | (picture_settings().shadows == SHADOWS_SOFT ? EFFECT_SOFT : 0);
    whole_picture(&over, darkness > 0xFF ? 0xFF : darkness);
}
