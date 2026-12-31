/* What the plain C versions of the game's vector-unit routines share.

   The PS2's vector unit works on rows of four decimals. A matrix is four rows: 0 to 2 turn and size, 3 moves. The order of
   the sums is the original's, because another order gives another last digit. Adding 0 is the original's way to copy a
   number, and is kept: it turns -0 into 0. */
#pragma once
#include "common.h"

typedef struct {
    f32 x, y, z, w;
} Row;

/* The vector unit reads and writes rows at multiples of 16 bytes: it drops the lowest four bits of any other address. */
static inline Row *rows_at(const void *p) {
    return (Row *)((u32)p & ~15u);
}

/* A place or direction as most of the game keeps it: three decimals, at any address. */
static inline Row row_from3(const f32 *v) {
    Row r = {v[0], v[1], v[2], 0.0f};
    return r;
}

static inline void store3(f32 *out, Row r) {
    out[0] = r.x;
    out[1] = r.y;
    out[2] = r.z;
}

static inline f32 dot3(Row a, Row b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

/* The vector unit takes the root of a negative number as if it were positive. */
static inline f32 vector_root(f32 x) {
    return __builtin_sqrtf(__builtin_fabsf(x));
}

/* 1 / length, from the length squared. */
static inline f32 one_over_root(f32 x) {
    return 1.0f / vector_root(x);
}

static inline Row scale3(Row r, f32 s) {
    r.x *= s;
    r.y *= s;
    r.z *= s;
    return r;
}

static inline Row normalize3(Row r) {
    return scale3(r, one_over_root(dot3(r, r)));
}

/* The direction at right angles to a and b; keeps w. */
static inline Row cross3(Row a, Row b, f32 w) {
    Row r;
    r.x = a.y * b.z - b.y * a.z;
    r.y = a.z * b.x - b.z * a.x;
    r.z = a.x * b.y - b.x * a.y;
    r.w = w;
    return r;
}

/* v through the turn part of m; v's own w stays. */
static inline Row turn3(Row v, const Row *m) {
    Row r;
    r.x = m[0].x * v.x + m[1].x * v.y + m[2].x * v.z;
    r.y = m[0].y * v.x + m[1].y * v.y + m[2].y * v.z;
    r.z = m[0].z * v.x + m[1].z * v.y + m[2].z * v.z;
    r.w = v.w;
    return r;
}

static inline Row through4(Row v, const Row *m) {
    Row r;
    r.x = m[0].x * v.x + m[1].x * v.y + m[2].x * v.z + m[3].x * v.w;
    r.y = m[0].y * v.x + m[1].y * v.y + m[2].y * v.z + m[3].y * v.w;
    r.z = m[0].z * v.x + m[1].z * v.y + m[2].z * v.z + m[3].z * v.w;
    r.w = m[0].w * v.x + m[1].w * v.y + m[2].w * v.z + m[3].w * v.w;
    return r;
}

/* The turn part with rows and columns swapped; each w is 0. */
static inline void swap3(Row out[3], Row a, Row b, Row c) {
    Row x = {0.0f + a.x, 0.0f + b.x, 0.0f + c.x, 0.0f};
    Row y = {0.0f + a.y, 0.0f + b.y, 0.0f + c.y, 0.0f};
    Row z = {0.0f + a.z, 0.0f + b.z, 0.0f + c.z, 0.0f};
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

/* out = a, then b. All of a is read before out is written, so out may be a or b. */
static inline void multiply4(Row *out, const Row *a, const Row *b) {
    Row m[4] = {b[0], b[1], b[2], b[3]};
    Row r0 = through4(a[0], m), r1 = through4(a[1], m), r2 = through4(a[2], m), r3 = through4(a[3], m);
    out[0] = r0;
    out[1] = r1;
    out[2] = r2;
    out[3] = r3;
}
