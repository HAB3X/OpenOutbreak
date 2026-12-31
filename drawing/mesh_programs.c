// The graphics programs' list and what they do to one corner. The sums are in the programs' own order, because the last digit depends on it.
#include "mesh_programs.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FULL 128.0f                 // a colour's full strength on the PS2

static const GraphicsProgram programs[] = {
    // number, lights, bones, cuts, back_hidden, then the places
    {0x05, LIGHTS_NONE, .fade = 1, .to_screen = 2, .to_clip = 6},
    {0x07, LIGHTS_THREE_FAR, .to_screen = 1, .to_clip = 5, .light = 9, .scroll = 16},
    {0x08, LIGHTS_ONE_COLOUR, .to_screen = 1, .to_clip = 5, .scroll = 9},
    {0x0A, LIGHTS_NONE, .fade = 1, .to_screen = 2, .to_clip = 6, .scroll = 10},
    {0x0E, LIGHTS_NONE, .cuts = true, .fade = 1, .to_screen = 2, .to_clip = 6, .scroll = 10, .fog = 13, .viewport = 14},
    {0x10, LIGHTS_FAR_AND_NEAR, .bones = true, .cuts = true, .fog = 1, .to_screen = 2, .to_clip = 6, .viewport = 10, .light = 14},
    {0x12, LIGHTS_FAR_AND_NEAR, .back_hidden = true, .fade = 1, .fog = 2, .to_screen = 3, .to_clip = 7, .scroll = 11, .light = 14},
    {0x13, LIGHTS_FAR_AND_NEAR, .bones = true, .back_hidden = true, .fade = 1, .fog = 2, .to_screen = 3, .to_clip = 7, .scroll = 11,
     .light = 14},
    {0x14, LIGHTS_FAR_AND_NEAR, .fade = 1, .fog = 2, .to_screen = 3, .to_clip = 7, .scroll = 11, .light = 14},
    {0x15, LIGHTS_FAR_AND_NEAR, .bones = true, .fade = 1, .fog = 2, .to_screen = 3, .to_clip = 7, .scroll = 11, .light = 14},
    {0x18, LIGHTS_ONE_NEAR, .cuts = true, .fade = 1, .fog = 2, .to_screen = 3, .to_clip = 7, .viewport = 11, .scroll = 15, .light = 18},
    {0x19, LIGHTS_ONE_NEAR, .cuts = true, .fade = 1, .to_screen = 2, .to_clip = 6, .viewport = 10, .scroll = 14, .light = 17},
    {0x1A, LIGHTS_NONE, .cuts = true, .fade = 1, .to_screen = 2, .to_clip = 6, .scroll = 10, .viewport = 13},
};

const GraphicsProgram *graphics_program(uint32_t number) {
    for (size_t i = 0; i < sizeof programs / sizeof programs[0]; i++)
        if (programs[i].number == number)
            return &programs[i];
    return NULL;
}

void read_constants(const GraphicsProgram *program, const float block[][4], MeshConstants *constants, Bone bones[BONES]) {
    enum { ROW = sizeof block[0] };
    static const MeshConstants nothing_changed = {
        .scroll = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}}, .fade = {1, 1, 1, 1}, .fog = {0, 0, 0, 0}};
    *constants = nothing_changed;
    memcpy(constants->ambient, block[0], ROW);
    memcpy(constants->to_screen, block[program->to_screen], 4 * ROW);
    memcpy(constants->to_clip, block[program->to_clip], 4 * ROW);
    if (program->fade)
        memcpy(constants->fade, block[program->fade], ROW);
    if (program->fog)
        memcpy(constants->fog, block[program->fog], ROW);
    if (program->viewport)
        memcpy(constants->viewport, block[program->viewport], 4 * ROW);
    if (program->scroll)
        memcpy(constants->scroll, block[program->scroll], 3 * ROW);
    if (!program->light)
        return;
    const float (*lights)[4] = block + program->light;
    memcpy(constants->light, lights, 3 * ROW);
    if (program->lights == LIGHTS_THREE_FAR) {
        memcpy(constants->light_colour, lights + 3, 3 * ROW);
        memcpy(constants->light_ambient, lights + 6, ROW);
        return;
    }
    int32_t count = program->lights == LIGHTS_ONE_NEAR ? 1 : 3;
    memcpy(constants->reach, lights + 3, (size_t)count * sizeof(float));       // the game leaves the rest of the row as it was
    memcpy(constants->light_colour, lights + 4, (size_t)count * ROW);
    memcpy(constants->light_ambient, lights + 4 + count, (size_t)count * ROW);
    if (program->bones) {
        const float (*first)[4] = lights + 10;
        for (int32_t i = 0; i < BONES; i++) {
            memcpy(bones[i].place, first + 4 * i, 4 * ROW);
            memcpy(bones[i].facing, first + 4 * BONES + 3 * i, 3 * ROW);
        }
    }
}

static float least(float a, float b) { return a < b ? a : b; }
static float most(float a, float b) { return a > b ? a : b; }

float one_over(float value) { return value != 0 ? 1.0f / value : 0x1.fffffep127f; }

static void place_through(const float matrix[4][4], const float place[3], float result[4]) {
    for (int32_t i = 0; i < 4; i++)
        result[i] = matrix[0][i] * place[0] + matrix[1][i] * place[1] + matrix[2][i] * place[2] + matrix[3][i];
}

static void facing_through(const float (*matrix)[4], const float facing[3], float result[3]) {
    for (int32_t i = 0; i < 3; i++)
        result[i] = matrix[0][i] * facing[0] + matrix[1][i] * facing[1] + matrix[2][i] * facing[2];
}

// Moves a corner with its bones, to the camera's space.
static void follow_bones(const Bone *bones, const MeshVertex *vertex, float place[3], float facing[3]) {
    float result[4];
    if (!vertex->blended) {
        const Bone *bone = &bones[vertex->bones[0]];
        place_through(bone->place, vertex->place, result);
        facing_through(bone->facing, vertex->facing, facing);
    } else {
        float matrix[4][4];
        const float *weights = vertex->weights;
        for (int32_t row = 0; row < 4; row++)
            for (int32_t i = 0; i < 4; i++)
                matrix[row][i] = bones[vertex->bones[0]].place[row][i] * weights[0] + bones[vertex->bones[1]].place[row][i] * weights[1]
                                 + bones[vertex->bones[2]].place[row][i] * weights[2] + bones[vertex->bones[3]].place[row][i] * weights[3];
        place_through(matrix, vertex->place, result);
        facing_through(matrix, vertex->facing, facing);
        float scale = one_over(sqrtf(facing[0] * facing[0] + facing[1] * facing[1] + facing[2] * facing[2]));
        for (int32_t i = 0; i < 3; i++)
            facing[i] *= scale;
    }
    memcpy(place, result, 3 * sizeof place[0]);
}

// How much light n reaches a corner: 0 to 1. A near light weakens with distance; *weakened says how much.
static float light_on(const MeshConstants *constants, int32_t n, bool near_light, const float place[3], const float facing[3],
                      float *weakened) {
    float to_light[3] = {constants->light[0][n], constants->light[1][n], constants->light[2][n]};
    *weakened = 1;
    if (near_light) {
        for (int32_t i = 0; i < 3; i++)
            to_light[i] -= place[i];
        float part = one_over(sqrtf(to_light[0] * to_light[0] + to_light[1] * to_light[1] + to_light[2] * to_light[2]));
        for (int32_t i = 0; i < 3; i++)
            to_light[i] *= part;
        *weakened = least(constants->reach[n] * part, 1);
    }
    return most(to_light[0] * facing[0] + to_light[1] * facing[1] + to_light[2] * facing[2], 0);
}

static void three_far_lights(const MeshConstants *constants, const float place[3], const float facing[3], float colour[3]) {
    float amount[3], unused;
    for (int32_t n = 0; n < 3; n++)
        amount[n] = light_on(constants, n, false, place, facing, &unused);
    for (int32_t i = 0; i < 3; i++) {
        float sum = 0;
        for (int32_t n = 0; n < 3; n++)
            sum += least(constants->material[i] * constants->light_colour[n][i] * FULL, FULL) * amount[n];
        colour[i] = least(sum + least((constants->light_ambient[0][i] + constants->ambient[i]) * constants->material_ambient[i], FULL), FULL);
    }
}

static void one_near_light(const MeshConstants *constants, const float place[3], const float facing[3], const float own[4],
                           float colour[3]) {
    float weakened, amount = light_on(constants, 0, true, place, facing, &weakened);
    for (int32_t i = 0; i < 3; i++) {
        float lit = least(constants->light_colour[0][i] * FULL, FULL) * amount + constants->light_ambient[0][i] * own[i];
        colour[i] = least(lit * weakened + constants->ambient[i] * own[i], FULL);
    }
}

static void far_and_near_lights(const MeshConstants *constants, const float place[3], const float facing[3], float colour[3]) {
    float amount[3], weakened[3];
    for (int32_t n = 0; n < 3; n++)
        amount[n] = light_on(constants, n, n > 0, place, facing, &weakened[n]) * weakened[n];
    for (int32_t i = 0; i < 3; i++) {
        float sum = 0;
        for (int32_t n = 0; n < 3; n++)
            sum += least(constants->material[i] * constants->light_colour[n][i] * FULL, FULL) * amount[n];
        for (int32_t n = 0; n < 3; n++)
            sum += least(constants->material_ambient[i] * constants->light_ambient[n][i], FULL) * weakened[n];
        colour[i] = least(sum + least(constants->material_ambient[i] * constants->ambient[i], FULL), FULL);
    }
}

float corner_fog(const MeshConstants *constants, float w) {
    return most(least((constants->fog[0] - w) * constants->fog[1] * 255.0f, 255.0f), 0);
}

void shade_corner(const GraphicsProgram *program, const MeshConstants *constants, const Bone *bones, const MeshVertex *vertex,
                  ShadedCorner *corner) {
    float place[3], facing[3], colour[4];
    memcpy(place, vertex->place, sizeof place);
    memcpy(facing, vertex->facing, sizeof facing);
    memcpy(colour, vertex->colour, sizeof colour);
    if (program->bones)
        follow_bones(bones, vertex, place, facing);
    place_through(constants->to_screen, place, corner->screen);
    place_through(constants->to_clip, place, corner->clip);
    for (int32_t i = 0; i < 2; i++)
        corner->texture[i] = constants->scroll[0][i] * vertex->texture[0] + constants->scroll[1][i] * vertex->texture[1] + constants->scroll[2][i];

    switch (program->lights) {
    case LIGHTS_NONE:
        break;
    case LIGHTS_ONE_COLOUR:
        for (int32_t i = 0; i < 3; i++)
            colour[i] = least(constants->material[i] * FULL, FULL);
        colour[3] = constants->material[3];
        break;
    case LIGHTS_THREE_FAR:
        three_far_lights(constants, place, facing, colour);
        colour[3] = constants->material[3];
        break;
    case LIGHTS_ONE_NEAR:
        one_near_light(constants, place, facing, vertex->colour, colour);
        colour[3] = least(colour[3], FULL);
        break;
    case LIGHTS_FAR_AND_NEAR:
        far_and_near_lights(constants, place, facing, colour);
        colour[3] = constants->material[3];
        break;
    }
    for (int32_t i = 0; i < 4; i++)
        corner->colour[i] = (int32_t)(colour[i] * constants->fade[i]);
    corner->fog = program->fog ? corner_fog(constants, corner->screen[3]) : 255.0f;
    corner->turn = vertex->turn;
}
