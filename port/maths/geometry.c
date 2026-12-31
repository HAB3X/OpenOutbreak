/* Sums on places and directions, from SUBMAIN. The results go through a local first, so out may be a or b. */
#include "rows.h"

void Vec3_Add(f32 *out, const f32 *a, const f32 *b) {
    Row r = {a[0] + b[0], a[1] + b[1], a[2] + b[2]};

    store3(out, r);
}

void Vec3_Sub(f32 *out, const f32 *a, const f32 *b) {
    Row r = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};

    store3(out, r);
}

void PointToPoint(f32 *out, const f32 *a, const f32 *b) {
    Vec3_Sub(out, a, b);
}

/* Two decimals only: a place on the floor. */
void sub_xz(f32 *out, const f32 *a, const f32 *b) {
    f32 x = a[0] - b[0], z = a[1] - b[1];

    out[0] = x;
    out[1] = z;
}

void Vec3_Scale(f32 *out, const f32 *v, f32 s) {
    store3(out, scale3(row_from3(v), s));
}
