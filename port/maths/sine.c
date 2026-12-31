/* The game's fast sine and cosine. The original sums powers of the angle on the vector unit, so its answers are not the C
   library's: they differ in the last digits, and every turn in the game is made of them. */
#include "rows.h"

extern f32 gSinCosMinusPi, gSinCosPi;
extern f32 gSinCosFold[4];   /* 1 / pi, pi */
extern f32 gSinCosSeries[4];
extern f32 D_00239CB4, D_00239CD8;   /* the two single functions' own copies of -pi */

static inline f32 fold_angle(f32 x, f32 lowest) {
    s32 halfTurns;

    if (!(x <= lowest) && x < gSinCosPi) {
        return x;
    }
    /* The vector unit keeps whole numbers in 16 bits, so a wild angle folds to the wrong place, as on the PS2. */
    halfTurns = (s16)(((s32)(x * gSinCosFold[0]) + (x > 0.0f)) & ~1);
    return x - (f32)halfTurns * gSinCosFold[1];
}

static inline f32 from_quarter_turn(f32 x) {
    return x < 0.0f ? 1.5707964f + x : 1.5707964f - x;
}

/* The cosine, from the angle's distance to a quarter turn. */
static inline f32 sum_of_powers(f32 x) {
    f32 x2 = x * x;
    f32 a = gSinCosSeries[0] * x, b = gSinCosSeries[1] * x, c = gSinCosSeries[2] * x, d = gSinCosSeries[3] * x;
    f32 x4 = x2 * x2;
    f32 x6 = x2 * x4;
    f32 x8 = x4 * x4;

    return x + x2 * d + x4 * c + x6 * b + x8 * a;
}

static inline f32 sine_from_cosine(f32 cosine, f32 angle) {
    f32 root = vector_root(1.0f - cosine * cosine);

    return angle < 0.0f ? 0.0f - root : 0.0f + root;
}

void flPS2SinCosFast(f32 *out, f32 x) {
    f32 angle = fold_angle(x, gSinCosMinusPi);
    f32 cosine = sum_of_powers(from_quarter_turn(angle));
    Row r = {sine_from_cosine(cosine, angle), 0.0f + cosine, 0.0f, 0.0f};

    *rows_at(out) = r;
}

/* The sine alone. */
f32 func_0018EDB0(f32 x) {
    f32 angle = fold_angle(x, D_00239CB4);

    return sine_from_cosine(sum_of_powers(from_quarter_turn(angle)), angle);
}

/* The cosine alone. */
f32 func_0018EED0(f32 x) {
    return sum_of_powers(from_quarter_turn(fold_angle(x, D_00239CD8)));
}
