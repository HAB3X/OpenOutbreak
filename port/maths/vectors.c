/* The game's routines on single places and directions (three decimals each). */
#include "rows.h"

void flvecApplyMat33(void *out, const void *v, const void *m) {
    store3(out, turn3(row_from3(v), rows_at(m)));
}

void flvecApplyMat33_2(void *v, const void *m) {
    flvecApplyMat33(v, v, m);
}

/* A place through m and then divided by its w: how a place in the room becomes one on the screen. */
void flvecApplyMatTrans(void *out, const void *v, const void *m) {
    Row r = row_from3(v);

    r.w = 1.0f;
    r = through4(r, rows_at(m));
    r = scale3(r, 1.0f / r.w);
    store3(out, r);
    ((f32 *)out)[3] = r.w;
}

f32 flvecCalcLength(const void *v) {
    Row r = row_from3(v);

    return 0.0f + vector_root(dot3(r, r));
}

f32 flvecCalcDistance(const void *a, const void *b) {
    Row from = row_from3(a), to = row_from3(b), r;

    r.x = from.x - to.x;
    r.y = from.y - to.y;
    r.z = from.z - to.z;
    return 0.0f + vector_root(dot3(r, r));
}

void flvecNormalize(void *v) {
    store3(v, normalize3(row_from3(v)));
}

f32 flvecInnerProduct(const void *a, const void *b) {
    return dot3(row_from3(a), row_from3(b));
}

void flvecOuterProduct(void *out, const void *a, const void *b) {
    store3(out, cross3(row_from3(a), row_from3(b), 0.0f));
}

f32 flSqrt(f32 x) {
    return 0.0f + vector_root(x);
}
