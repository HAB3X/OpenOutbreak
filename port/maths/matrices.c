/* The game's matrix routines in plain C. Names ending in 33 touch only the turn part and leave the move and each w alone. */
#include "rows.h"

extern Row flPS2INITMATRIX[4];   /* changes nothing: no turn, size 1, no move */
void flPS2SinCosFast(f32 *out, f32 x);

void flmatInit(void *m) {
    Row *out = rows_at(m);
    s32 i;

    for (i = 0; i < 4; i++) {
        out[i] = flPS2INITMATRIX[i];
    }
}

void flmatInit33(void *m) {
    Row *out = rows_at(m);
    s32 i;

    for (i = 0; i < 3; i++) {
        out[i].x = 0.0f + flPS2INITMATRIX[i].x;
        out[i].y = 0.0f + flPS2INITMATRIX[i].y;
        out[i].z = 0.0f + flPS2INITMATRIX[i].z;
    }
}

void flmatMakeScale(void *m, f32 x, f32 y, f32 z) {
    Row *out = rows_at(m);

    flmatInit(m);
    out[0].x = 0.0f + x;
    out[1].y = 0.0f + y;
    out[2].z = 0.0f + z;
}

void flmatMakeScale33(void *m, f32 x, f32 y, f32 z) {
    Row *out = rows_at(m);
    f32 w0 = out[0].w + 0.0f, w1 = out[1].w + 0.0f, w2 = out[2].w + 0.0f;

    out[0] = flPS2INITMATRIX[0];
    out[1] = flPS2INITMATRIX[1];
    out[2] = flPS2INITMATRIX[2];
    out[0].x = 0.0f + x;
    out[1].y = 0.0f + y;
    out[2].z = 0.0f + z;
    out[0].w = w0;
    out[1].w = w1;
    out[2].w = w2;
}

void flmatMakeTrans(void *m, f32 x, f32 y, f32 z) {
    Row *out = rows_at(m);

    flmatInit(m);
    out[3].x = 0.0f + x;
    out[3].y = 0.0f + y;
    out[3].z = 0.0f + z;
}

static void turn_matrix(void *m, Row a, Row b, Row c) {
    Row *out = rows_at(m);
    Row turn[3] = {a, b, c};
    s32 i;

    for (i = 0; i < 3; i++) {
        out[i] = turn3(out[i], turn);
    }
}

void flmatRotX33(void *m, f32 angle) {
    f32 t[4] __attribute__((aligned(16)));
    Row a = {1.0f, 0.0f, 0.0f}, b, c;

    flPS2SinCosFast(t, angle);
    b.x = 0.0f, b.y = 0.0f + t[1], b.z = 0.0f + t[0];
    c.x = 0.0f, c.y = 0.0f - t[0], c.z = 0.0f + t[1];
    turn_matrix(m, a, b, c);
}

void flmatRotY33(void *m, f32 angle) {
    f32 t[4] __attribute__((aligned(16)));
    Row a, b = {0.0f, 1.0f, 0.0f}, c;

    flPS2SinCosFast(t, angle);
    a.x = 0.0f + t[1], a.y = 0.0f, a.z = 0.0f - t[0];
    c.x = 0.0f + t[0], c.y = 0.0f, c.z = 0.0f + t[1];
    turn_matrix(m, a, b, c);
}

void flmatRotZ33(void *m, f32 angle) {
    f32 t[4] __attribute__((aligned(16)));
    Row a, b, c = {0.0f, 0.0f, 1.0f};

    flPS2SinCosFast(t, angle);
    a.x = 0.0f + t[1], a.y = 0.0f + t[0], a.z = 0.0f;
    b.x = 0.0f - t[0], b.y = 0.0f + t[1], b.z = 0.0f;
    turn_matrix(m, a, b, c);
}

void flmatRotXYZ33(void *m, f32 x, f32 y, f32 z) {
    flmatRotX33(m, x);
    flmatRotY33(m, y);
    flmatRotZ33(m, z);
}

void flmatRotXZY33(void *m, f32 x, f32 y, f32 z) {
    flmatRotX33(m, x);
    flmatRotZ33(m, z);
    flmatRotY33(m, y);
}

void flmatRotZYX33(void *m, f32 x, f32 y, f32 z) {
    flmatRotZ33(m, z);
    flmatRotY33(m, y);
    flmatRotX33(m, x);
}

void flmatRotZXY33(void *m, f32 x, f32 y, f32 z) {
    flmatRotZ33(m, z);
    flmatRotX33(m, x);
    flmatRotY33(m, y);
}

void flmatSetXYZ33(void *m, f32 x, f32 y, f32 z) {
    flmatInit33(m);
    flmatRotXYZ33(m, x, y, z);
}

void flmatSetXZY33(void *m, f32 x, f32 y, f32 z) {
    flmatInit33(m);
    flmatRotXZY33(m, x, y, z);
}

void flmatSetYXZ33(void *m, f32 x, f32 y, f32 z) {
    flmatInit33(m);
    flmatRotY33(m, y);
    flmatRotX33(m, x);
    flmatRotZ33(m, z);
}

void flmatSetZYX33(void *m, f32 x, f32 y, f32 z) {
    flmatInit33(m);
    flmatRotZYX33(m, x, y, z);
}

void flmatTranspose33(void *m) {
    Row *out = rows_at(m);
    f32 w0 = out[0].w + 0.0f, w1 = out[1].w + 0.0f, w2 = out[2].w + 0.0f;

    swap3(out, out[0], out[1], out[2]);
    out[0].w = w0;
    out[1].w = w1;
    out[2].w = w2;
}

void flmatMul(void *out, const void *a, const void *b) {
    multiply4(rows_at(out), rows_at(a), rows_at(b));
}

void flmatMul2(void *a, const void *b) {
    flmatMul(a, a, b);
}

void flmatMul33(void *lpdst, const void *a, const void *b) {
    Row *out = rows_at(lpdst), *in = rows_at(a), *second = rows_at(b);
    Row m[3] = {second[0], second[1], second[2]};
    Row r0 = turn3(in[0], m), r1 = turn3(in[1], m), r2 = turn3(in[2], m);

    r0.w = out[0].w;
    r1.w = out[1].w;
    r2.w = out[2].w;
    out[0] = r0;
    out[1] = r1;
    out[2] = r2;
}

void flmatMul33_2(void *a, const void *b) {
    flmatMul33(a, a, b);
}

/* The way back through m. It takes m's three axes to be at right angles, as every matrix that only turns, sizes and moves
   has them. */
void flmatInvert(void *lpdst, const void *lpsrc) {
    Row *out = rows_at(lpdst), *m = rows_at(lpsrc);
    Row a = m[0], b = m[1], c = m[2], r[4];
    Row back = {0.0f - m[3].x, 0.0f - m[3].y, 0.0f - m[3].z, flPS2INITMATRIX[3].w};
    Row size = {0.0f + one_over_root(dot3(a, a)), 0.0f + one_over_root(dot3(b, b)), 0.0f + one_over_root(dot3(c, c))};
    s32 i;

    r[0].x = size.x * a.x, r[0].y = size.y * b.x, r[0].z = size.z * c.x, r[0].w = flPS2INITMATRIX[0].w;
    r[1].x = size.x * a.y, r[1].y = size.y * b.y, r[1].z = size.z * c.y, r[1].w = flPS2INITMATRIX[1].w;
    r[2].x = size.x * a.z, r[2].y = size.y * b.z, r[2].z = size.z * c.z, r[2].w = flPS2INITMATRIX[2].w;
    r[3] = turn3(back, r);
    for (i = 0; i < 4; i++) {
        r[i].x *= size.x;
        r[i].y *= size.y;
        r[i].z *= size.z;
        out[i] = r[i];
    }
}

void flmatCopy(void *lpdst, const void *lpsrc) {
    Row *out = rows_at(lpdst), *in = rows_at(lpsrc);
    Row a = in[0], b = in[1], c = in[2], d = in[3];

    out[0] = a;
    out[1] = b;
    out[2] = c;
    out[3] = d;
}

static Row blend3(Row a, f32 weightA, Row b, f32 weightB, f32 w) {
    Row r;

    r.x = a.x * weightA + b.x * weightB;
    r.y = a.y * weightA + b.y * weightB;
    r.z = a.z * weightA + b.z * weightB;
    r.w = w;
    return r;
}

/* A turn and place between a and b, for moving from one animation to the next. The axes are put back at right angles. */
void flmatBlend(void *lpdst, const void *lpsrc1, const void *lpsrc2, f32 weight1, f32 weight2) {
    Row *out = rows_at(lpdst), *a = rows_at(lpsrc1), *b = rows_at(lpsrc2);
    Row x = normalize3(blend3(a[0], weight1, b[0], weight2, 0.0f));
    Row y = normalize3(blend3(a[1], weight1, b[1], weight2, 0.0f));
    Row place = blend3(a[3], weight1, b[3], weight2, 1.0f);
    Row z = normalize3(cross3(x, y, 0.0f));

    out[0] = x;
    out[1] = cross3(z, x, 0.0f);
    out[2] = z;
    out[3] = place;
}

void Mat_ScaleAll(void *m, f32 s) {
    Row *out = rows_at(m);
    s32 i;

    for (i = 0; i < 4; i++) {
        out[i] = scale3(out[i], s);
        out[i].w *= s;
    }
}

void flmatScale33(void *m, f32 s) {
    Row *out = rows_at(m);
    s32 i;

    for (i = 0; i < 3; i++) {
        out[i] = scale3(out[i], s);
    }
}
