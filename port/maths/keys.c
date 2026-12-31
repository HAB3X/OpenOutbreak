/* The value between two keys of an animation. */
#include "common.h"

/* In a straight line. */
f32 flFCVFcurveInterpolateLinear(f32 time, f32 value0, f32 time0, f32 value1, f32 time1) {
    f32 one = 1.0f / (time1 - time0);
    f32 slope = (value1 - value0) * one;
    f32 start = (time1 * value0 - time0 * value1) * one;

    return slope * time + start;
}

/* On a curve that leaves the first key and reaches the second with the given slopes. */
f32 flFCVFcurveInterpolateHermite(f32 time, f32 value0, f32 time0, f32 slope0, f32 value1, f32 time1, f32 slope1) {
    f32 t = time - time0;
    f32 one = 0.0f + 1.0f / (time1 - time0);
    f32 one2 = one * one;
    f32 t2 = t * t;
    f32 square = t2 * one;
    f32 cube = t2 * t * one2;
    f32 twoCubes = 2.0f * cube * one;
    f32 threeSquares = 3.0f * t2 * one2;

    return value0 * (twoCubes - threeSquares + 1.0f) + value1 * (threeSquares - twoCubes)
         + slope0 * (cube - square - square + t) + slope1 * (cube - square);
}
