/* Matrices and lights as the game hands them to the graphics programs. */
#include "system.h"
#include "capcom/model_2.h"
#include "ps2mem.h"
#include "capcom/fllight.h"
#include "engine_decls.h"
#include "projection_decls.h"
#include "rows.h"

#define UV_SCROLL PS2_SPR(0x70003FC0)      /* how far sliding textures have moved */
#define MATRIX_SLOTS PS2_SPR(0x70003700)

extern FLLight flLIGHT[3];
void flmatInvert(void *out, const void *m);

void flPS2matMul(f32 *out, const f32 *a, const f32 *b) {
    multiply4(rows_at(out), rows_at(a), rows_at(b));
}

/* ab = a, then b; out = ab, then c. */
void flPS2matMul2(f32 *out, f32 *ab, f32 *a, f32 *b, f32 *c) {
    flPS2matMul(ab, a, b);
    flPS2matMul(out, ab, c);
}

/* m = a, then b; n = m's three axes at length 1, for normals. */
void flPS2matMulNormalize33(f32 *n, f32 *m, const f32 *a, const f32 *b) {
    Row *out = rows_at(n), axes[3];
    s32 i;

    flPS2matMul(m, a, b);
    for (i = 0; i < 3; i++) {
        axes[i] = rows_at(m)[i];
        axes[i].w = 0.0f;
    }
    for (i = 0; i < 3; i++) {
        out[i] = normalize3(axes[i]);
    }
}

/* Three light directions, turned into the model's own space. */
void PS2SHADER_ADD_LIGHTVECD3(f32 *out, f32 *model, f32 *dirs) {
    Row *m = rows_at(model), *d = rows_at(dirs), back[3], a, b, c;

    swap3(back, m[0], m[1], m[2]);
    a = normalize3(turn3(d[0], back));
    b = normalize3(turn3(d[1], back));
    c = normalize3(turn3(d[2], back));
    /* The original leaves in each w whatever the vector unit held before; nothing sets it. */
    swap3(rows_at(out), a, b, c);
}

/* One point light's place in the model's own space, and how fast it fades. */
void PS2SHADER_ADD_LIGHTVECP1(f32 *out, f32 *fade, const f32 *m, const f32 *place) {
    Row back[4], p, *to = rows_at(out);

    flmatInvert(back, m);
    p = through4(*rows_at(place), back);
    to[0].x = 0.0f + p.x, to[0].y = 0.0f, to[0].z = 0.0f, to[0].w = 1.0f;
    to[1].x = 0.0f + p.y, to[1].y = 0.0f, to[1].z = 0.0f, to[1].w = 1.0f;
    to[2].x = 0.0f + p.z, to[2].y = 0.0f, to[2].z = 0.0f, to[2].w = 1.0f;
    fade[0] = flPS2ATTENUATION1[0];
}

static void one_direction_two_places(f32 *out, f32 *fade, const Row *turn, const Row *through, const Row *lights) {
    Row direction = normalize3(turn3(lights[0], turn));
    Row a = through4(lights[1], through), b = through4(lights[2], through);
    f32 w0 = through[0].w, w1 = through[1].w, w2 = through[2].w;
    Row *to = rows_at(out);

    swap3(to, direction, a, b);
    to[0].w = w0;
    to[1].w = w1;
    to[2].w = w2;
    fade[0] = 0.0f;
    fade[1] = flPS2ATTENUATION1[1];
    fade[2] = flPS2ATTENUATION1[2];
}

/* One direction and two point lights, turned into the model's own space. */
void PS2SHADER_ADD_LIGHTVECD1P2(f32 *out, f32 *fade, const f32 *m, const f32 *lights) {
    Row turn[3], back[4];

    flmatInvert(back, m);
    swap3(turn, rows_at(m)[0], rows_at(m)[1], rows_at(m)[2]);
    one_direction_two_places(out, fade, turn, back, rows_at(lights));
}

/* The same for a matrix that already leads into the model's space. */
void PS2SHADER_ADD_LIGHTVECD1P2_2(f32 *out, f32 *fade, const f32 *m, const f32 *lights) {
    one_direction_two_places(out, fade, rows_at(m), rows_at(m), rows_at(lights));
}

static Row colour_row(const FLColor *colour) {
    return *(const Row *)colour;
}

static f32 at_most(f32 x, f32 most) {
    return x < most ? x : most;
}

static Row bright(Row colour, f32 most) {
    colour.x = at_most(colour.x * most, most);
    colour.y = at_most(colour.y * most, most);
    colour.z = at_most(colour.z * most, most);
    colour.w = 128.0f;
    return colour;
}

static void store_diffuse(Row *to) {
    s32 i;

    for (i = 0; i < 3; i++) {
        to[i] = colour_row(&flLIGHT[i].diffuse);
        to[i].w = 0.0f;
    }
}

/* Three lights' colours, then their ambient light in one sum. */
void PS2SHADER_ADD_LIGHTCOL3(f32 *out, f32 most) {
    Row *to = rows_at(out);
    Row a = colour_row(&flLIGHT[0].ambient), b = colour_row(&flLIGHT[1].ambient), c = colour_row(&flLIGHT[2].ambient);

    store_diffuse(to);
    a.x = a.x + b.x + c.x;
    a.y = a.y + b.y + c.y;
    a.z = a.z + b.z + c.z;
    to[3] = bright(a, most);
}

/* Three lights' colours, then the ambient light of each. */
void PS2SHADER_ADD_LIGHTCOL3_2(f32 *out, f32 most) {
    Row *to = rows_at(out);
    s32 i;

    store_diffuse(to);
    for (i = 0; i < 3; i++) {
        to[3 + i] = bright(colour_row(&flLIGHT[i].ambient), most);
    }
}

void PS2SHADER_ADD_UVSCROLL(f32 *out) {
    Row *to = rows_at(out), *scroll = rows_at(UV_SCROLL);

    to[0] = scroll[0];
    to[1] = scroll[1];
    to[2] = scroll[3];
}

typedef struct {
    Row row[4];
} Matrix;

/* Copies the matrix slots whose bit is set in mask. */
void PS2SHADER_FLMATRIX_COPY(u128 *out, u32 mask) {
    Matrix *to = (Matrix *)rows_at(out), *slots = MATRIX_SLOTS;
    s32 i;

    for (i = 0; i < 32; i++) {
        if (mask & (1u << i)) {
            to[i] = slots[i];
        }
    }
}
