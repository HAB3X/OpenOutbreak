#include "mesh_place.h"

#include <math.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF        // one rounding more or less gives another last digit

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void through(const float v[4], const float m[4][4], float result[4]) {
    for (int i = 0; i < 4; i++)
        result[i] = m[0][i] * v[0] + m[1][i] * v[1] + m[2][i] * v[2] + m[3][i] * v[3];
}

static void multiply(const float a[4][4], const float b[4][4], float result[4][4]) {
    for (int row = 0; row < 4; row++)
        through(a[row], b, result[row]);
}

// The PS2 takes the root of a negative number as if it were positive.
static float one_over_length(const float *v) { return one_over(sqrtf(fabsf(dot(v, v)))); }      // of a part that is shrunk to nothing, too

static void to_length_one(float *v) {
    float s = one_over_length(v);
    for (int i = 0; i < 3; i++)
        v[i] *= s;
}

// The way back through a matrix that turns, sizes and moves.
static void undo(const float m[4][4], float back[4][4]) {
    float size[3], away[3] = {0.0f - m[3][0], 0.0f - m[3][1], 0.0f - m[3][2]};
    for (int i = 0; i < 3; i++)
        size[i] = one_over_length(m[i]);
    for (int row = 0; row < 3; row++)
        for (int i = 0; i < 3; i++)
            back[row][i] = size[i] * m[i][row];
    for (int i = 0; i < 3; i++)
        back[3][i] = back[0][i] * away[0] + back[1][i] * away[1] + back[2][i] * away[2];
    for (int row = 0; row < 4; row++) {
        for (int i = 0; i < 3; i++)
            back[row][i] *= size[i];
        back[row][3] = row == 3 ? 1.0f : 0.0f;
    }
}

static void set_light(MeshConstants *constants, int n, const float v[3]) {
    for (int i = 0; i < 3; i++)
        constants->light[i][n] = 0.0f + v[i];
}

// A light's way, as the mesh sees it: `along` are the mesh's own three directions.
static void place_way(MeshConstants *constants, int n, const float way[3], const float along[3][3]) {
    float v[3];
    for (int i = 0; i < 3; i++)
        v[i] = along[i][0] * way[0] + along[i][1] * way[1] + along[i][2] * way[2];
    to_length_one(v);
    set_light(constants, n, v);
}

static void place_near(MeshConstants *constants, int n, const float place[3], const float back[4][4]) {
    const float at[4] = {place[0], place[1], place[2], 1.0f};
    float v[4];
    through(at, back, v);
    set_light(constants, n, v);
}

// With bones, the camera's space takes the place of the mesh's own.
static void place_lights(const GraphicsProgram *program, const MeshMoves *moves, const float place[4][4], const float view[4][4], MeshConstants *constants) {
    if (program->lights == LIGHTS_NONE || program->lights == LIGHTS_ONE_COLOUR)
        return;
    float back[4][4], along[3][3];
    if (program->bones)
        memcpy(back, view, sizeof back);
    else
        undo(place, back);
    for (int row = 0; row < 3; row++)
        for (int i = 0; i < 3; i++)
            along[row][i] = program->bones ? view[i][row] : place[row][i];
    int far = program->lights == LIGHTS_THREE_FAR ? 3 : program->lights == LIGHTS_FAR_AND_NEAR ? 1 : 0, all = program->lights == LIGHTS_ONE_NEAR ? 1 : 3;
    for (int n = 0; n < far; n++)
        place_way(constants, n, moves->way[n], along);
    for (int n = far; n < all; n++)
        place_near(constants, n, moves->place[n], back);
}

void place_mesh(const GraphicsProgram *program, const MeshMoves *moves, const float (*places)[4][4], const StepCamera *camera, MeshConstants *constants,
                Bone *bones) {
    if (program->bones) {
        memcpy(constants->to_screen, camera->to_screen, sizeof constants->to_screen);
        memcpy(constants->to_clip, camera->to_clip, sizeof constants->to_clip);
        for (int i = 0; i < BONES; i++) {
            if (!(moves->slots >> i & 1))
                continue;
            multiply(*places++, camera->view, bones[i].place);
            for (int row = 0; row < 3; row++) {
                memcpy(bones[i].facing[row], bones[i].place[row], 3 * sizeof(float));
                bones[i].facing[row][3] = 0;
                to_length_one(bones[i].facing[row]);
            }
        }
        place_lights(program, moves, NULL, camera->view, constants);
        return;
    }
    float to_camera[4][4];
    multiply(*places, camera->view, to_camera);
    multiply(to_camera, camera->to_screen, constants->to_screen);
    multiply(to_camera, camera->to_clip, constants->to_clip);
    place_lights(program, moves, *places, camera->view, constants);
}

static const float FARTHEST_SHADOW = 6000;     // from the flash; no room is larger

void place_lamps(const GraphicsProgram *program, const float (*places)[4][4], const StepCamera *camera, const Lamp *lamps, uint32_t count, MeshLamps *result) {
    float back[4][4];
    if (program->bones)
        memcpy(back, camera->view, sizeof back);
    else
        undo(*places, back);
    const float (*lens)[4] = camera->to_screen;
    *result = (MeshLamps){.count = count, .throws_shadows = -1, .back_from_w = 1 / lens[2][3],
                          .lens = {1 / lens[0][0], 1 / lens[1][1], lens[2][0], lens[2][1]}};
    float most = 0;
    for (uint32_t i = 0; i < count; i++) {
        const float at[4] = {lamps[i].place[0], lamps[i].place[1], lamps[i].place[2], 1};
        float v[4];
        through(at, back, v);
        memcpy(result->lamps[i].place, v, sizeof result->lamps[i].place);
        result->lamps[i].reach = lamps[i].reach;
        result->lamps[i].number = (float)lamps[i].number;
        memcpy(result->lamps[i].colour, lamps[i].colour, sizeof lamps[i].colour);
        result->lamps[i].range = lamps[i].range;
        memcpy(result->lamps[i].ambient, lamps[i].ambient, sizeof lamps[i].ambient);
        float strength = lamps[i].reach * (lamps[i].colour[0] + lamps[i].colour[1] + lamps[i].colour[2]);
        if (!lamps[i].range || strength <= most)
            continue;
        most = strength;
        through(at, camera->view, v);
        memcpy(result->flash, (float[4]){v[0], v[1], v[2], FARTHEST_SHADOW}, sizeof result->flash);
        result->throws_shadows = (int32_t)lamps[i].number;
    }
}
