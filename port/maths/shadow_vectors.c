/* The routines of Sony's vector library that the characters' shadows use (ingame.c), in plain C. */
#include "rows.h"

typedef struct {
    s32 x, y, z, w;
} WholeRow;

void sceVu0ApplyMatrix(f32 *out, f32 (*m)[4], f32 *v) {
    *rows_at(out) = through4(*rows_at(v), rows_at(m));
}

/* First m2, then m1. One row at a time, so out may be m2. */
void sceVu0MulMatrix(f32 (*out)[4], f32 (*m1)[4], f32 (*m2)[4]) {
    Row m[4];
    s32 i;

    for (i = 0; i < 4; i++) {
        m[i] = rows_at(m1)[i];
    }
    for (i = 0; i < 4; i++) {
        rows_at(out)[i] = through4(rows_at(m2)[i], m);
    }
}

void sceVu0OuterProduct(f32 *out, f32 *a, f32 *b) {
    *rows_at(out) = cross3(*rows_at(a), *rows_at(b), 0.0f);
}

f32 sceVu0InnerProduct(f32 *a, f32 *b) {
    return dot3(*rows_at(a), *rows_at(b));
}

void sceVu0Normalize(f32 *out, f32 *v) {
    Row r = scale3(*rows_at(v), 1.0f / (0.0f + vector_root(dot3(*rows_at(v), *rows_at(v)))));

    r.w = 0.0f;
    *rows_at(out) = r;
}

/* A place on the screen: x and y in 1/16 dots. z and w too, unless `whole_depth`. */
void sceVu0RotTransPers(s32 *out, f32 (*m)[4], f32 *v, s32 whole_depth) {
    Row r = through4(*rows_at(v), rows_at(m));
    WholeRow *to = (WholeRow *)rows_at(out);

    r = scale3(r, 1.0f / r.w);
    to->x = r.x * 16.0f;
    to->y = r.y * 16.0f;
    to->z = whole_depth ? r.z : r.z * 16.0f;
    to->w = whole_depth ? r.w : r.w * 16.0f;
}

/* The matrix that drops a place onto the plane ax + by + cz = 1, along the light. For a light near by, `light` is its place and each
   place drops along the line from there; for a far one it is a direction, the same for all. */
void sceVu0DropShadowMatrix(f32 (*out)[4], f32 *light, f32 a, f32 b, f32 c, s32 near_light) {
    f32 x = light[0], y = light[1], z = light[2];
    f32 along = a * x + b * y + c * z;

    if (near_light) {
        f32 rest = 1.0f - along;

        out[0][0] = a * x + rest;
        out[1][0] = b * x;
        out[2][0] = c * x;
        out[3][0] = -x;
        out[0][1] = a * y;
        out[1][1] = b * y + rest;
        out[2][1] = c * y;
        out[3][1] = -y;
        out[0][2] = a * z;
        out[1][2] = b * z;
        out[2][2] = c * z + rest;
        out[3][2] = -z;
        out[0][3] = a;
        out[1][3] = b;
        out[2][3] = c;
        out[3][3] = rest - 1.0f;
    } else {
        f32 scale = -1.0f / along;

        out[0][0] = scale * (a * x - along);
        out[1][0] = scale * (b * x);
        out[2][0] = scale * (c * x);
        out[3][0] = scale * -x;
        out[0][1] = scale * (a * y);
        out[1][1] = scale * (b * y - along);
        out[2][1] = scale * (c * y);
        out[3][1] = scale * -y;
        out[0][2] = scale * (a * z);
        out[1][2] = scale * (b * z);
        out[2][2] = scale * (c * z - along);
        out[3][2] = scale * -z;
        out[0][3] = 0.0f;
        out[1][3] = 0.0f;
        out[2][3] = 0.0f;
        out[3][3] = scale * -along;
    }
}
