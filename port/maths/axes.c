/* Matrices built from two directions: the first is kept, the second only says which way round the other axes go. */
#include "rows.h"

static void store_axes(void *m, Row x, Row y, Row z) {
    Row *out = rows_at(m);

    x.w = y.w = z.w = 0.0f;
    out[0] = x;
    out[1] = y;
    out[2] = z;
    ((f32 *)m)[15] = 1.0f;
}

void Mat_MakeBasisXAxisXY(void *m, const void *a, const void *b) {
    Row x = normalize3(row_from3(a)), y = normalize3(row_from3(b));
    Row z = normalize3(cross3(x, y, 0.0f));

    store_axes(m, x, cross3(z, x, 0.0f), z);
}

void Mat_BuildBasisXZ(void *m, const void *a, const void *b) {
    Row x = normalize3(row_from3(a)), z = normalize3(row_from3(b));
    Row y = normalize3(cross3(z, x, 0.0f));

    store_axes(m, x, y, cross3(x, y, 0.0f));
}

void Mat_MakeBasisYAxisYZ(void *m, const void *a, const void *b) {
    Row y = normalize3(row_from3(a)), z = normalize3(row_from3(b));
    Row x = normalize3(cross3(y, z, 0.0f));

    store_axes(m, x, y, cross3(x, y, 0.0f));
}

void Mat_MakeBasisZAxisZY(void *m, const void *dir, const void *up) {
    Row y = normalize3(row_from3(up)), z = normalize3(row_from3(dir));
    Row x = normalize3(cross3(y, z, 0.0f));

    store_axes(m, x, cross3(z, x, 0.0f), z);
}
