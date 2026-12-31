// Tests of drawing/ways.c: what is part of the way between two steps.
#include "../drawing/ways.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int passed, failed;

static void check(bool good, const char *what) {
    passed += good;
    failed += !good;
    if (!good)
        printf("FAIL: %s\n", what);
}

static float by_chance(float most) { return ((float)rand() / (float)RAND_MAX * 2 - 1) * most; }

// A turn by degrees about an axis, then a move.
static void turned(float m[4][4], const float axis[3], float degrees, const float place[3]) {
    float length = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]), a = degrees / 57.29578f, c = cosf(a), s = sinf(a);
    float n[3] = {axis[0] / length, axis[1] / length, axis[2] / length};
    const float skew[3][3] = {{0, n[2], -n[1]}, {-n[2], 0, n[0]}, {n[1], -n[0], 0}};
    for (int row = 0; row < 3; row++) {
        for (int i = 0; i < 3; i++)
            m[row][i] = (row == i ? c : 0) + (1 - c) * n[row] * n[i] + s * skew[row][i];
        m[row][3] = 0;
        m[3][row] = place[row];
    }
    m[3][3] = 1;
}

static void times(const float a[4][4], const float b[4][4], float result[4][4]) {
    float r[4][4];
    for (int row = 0; row < 4; row++)
        for (int i = 0; i < 4; i++)
            r[row][i] = a[row][0] * b[0][i] + a[row][1] * b[1][i] + a[row][2] * b[2][i] + a[row][3] * b[3][i];
    memcpy(result, r, sizeof r);
}

static void through(const float m[4][4], const float p[3], float result[3]) {
    for (int i = 0; i < 3; i++)
        result[i] = p[0] * m[0][i] + p[1] * m[1][i] + p[2] * m[2][i] + m[3][i];
}

static float apart(const float *a, const float *b, int count) {
    float most = 0;
    for (int i = 0; i < count; i++)
        most = fmaxf(most, fabsf(a[i] - b[i]));
    return most;
}

static void test_ends(void) {
    bool same = true, near = true;
    for (int i = 0; i < 1000; i++) {
        float a[4][4], b[4][4], r[4][4], axis[3] = {by_chance(1), by_chance(1), by_chance(1)}, place[3] = {by_chance(900), by_chance(900), by_chance(900)};
        turned(a, axis, by_chance(180), place);
        axis[1] += 0.3f, place[0] += by_chance(50);
        turned(b, axis, by_chance(180), place);
        Way way = way_between(a, b, i % 2 ? WAY_STRAIGHT : WAY_ABOUT_JOINT);
        way_at(&way, 0, r);
        same &= memcmp(r, a, sizeof r) == 0;
        way_at(&way, 1, r);
        same &= memcmp(r, b, sizeof r) == 0;
        // The way itself has to lead there, not jump at its end.
        way_at(&way, 0.9999f, r);
        near &= apart(r[0], b[0], 16) < 0.5f;
        way_at(&way, 0.0001f, r);
        near &= apart(r[0], a[0], 16) < 0.5f;
    }
    check(same, "at 0 and 1 a way is at its ends, to the last digit");
    check(near, "a way leads to both of its ends");
}

static void test_joint(void) {
    float joint_moves = 0, bent = 0, uneven = 0;
    for (int i = 0; i < 1000; i++) {
        float a[4][4], b[4][4], turn[4][4], r[4][4], axis[3] = {by_chance(1), by_chance(1), by_chance(1) + 0.1f}, joint[3] = {by_chance(100), by_chance(100), by_chance(100)};
        float degrees = by_chance(100), none[3] = {0}, place[3] = {by_chance(900), by_chance(900), by_chance(900)}, at[3], back[3];
        turned(a, axis, by_chance(180), place);
        through(a, joint, at);
        axis[0] += 0.2f;
        turned(turn, axis, degrees, none);
        times(a, turn, b);
        through(b, joint, back);
        for (int k = 0; k < 3; k++)
            b[3][k] += at[k] - back[k];
        Way way = way_between(a, b, WAY_ABOUT_JOINT);
        way_at(&way, 0.3f, r);
        through(r, joint, back);
        joint_moves = fmaxf(joint_moves, apart(at, back, 3));
        for (int row = 0; row < 3; row++)
            bent = fmaxf(bent, fabsf(sqrtf(r[row][0] * r[row][0] + r[row][1] * r[row][1] + r[row][2] * r[row][2]) - 1));
        float third = fabsf(degrees) * 0.3f;
        Way first = way_between(a, r, WAY_ABOUT_JOINT);
        uneven = fmaxf(uneven, fabsf(way_turn(&first) - third));
    }
    check(joint_moves < 0.02f, "a limb that turns about its joint keeps the joint where it is, however far away the matrix has its middle");
    check(bent < 1e-5f, "a limb keeps its size on the way");
    check(uneven < 0.05f, "a turn goes evenly");
}

static void test_sizes(void) {
    const float up[3] = {0, 1, 0}, here[3] = {1, 2, 3}, there[3] = {5, 2, 3};
    float a[4][4], b[4][4], r[4][4];
    turned(a, up, 0, here);
    turned(b, up, 90, there);
    for (int i = 0; i < 3; i++)
        b[0][i] *= 3, a[2][i] *= -1, b[2][i] *= -1;                  // three times as wide, and both turned inside out
    Way way = way_between(a, b, WAY_STRAIGHT);
    way_at(&way, 0.5f, r);
    check(fabsf(sqrtf(r[0][0] * r[0][0] + r[0][2] * r[0][2]) - 2) < 1e-4f && fabsf(r[3][0] - 3) < 1e-5f, "size and place go straight on");
    float inside_out = r[0][0] * (r[1][1] * r[2][2] - r[1][2] * r[2][1]) - r[0][1] * (r[1][0] * r[2][2] - r[1][2] * r[2][0]) +
                       r[0][2] * (r[1][0] * r[2][1] - r[1][1] * r[2][0]);
    check(fabsf(inside_out + 2) < 1e-4f, "what is inside out stays so");
    memset(a[0], 0, 3 * sizeof a[0]);                               // it had no size yet
    way = way_between(a, b, WAY_STRAIGHT);
    way_at(&way, 0.5f, r);
    check(way_turn(&way) == 0 && fabsf(r[0][2] / b[0][2] - 0.5f) < 1e-4f, "what grows from nothing has the turn it grows to");
}

int main(void) {
    srand(1);
    test_ends();
    test_joint();
    test_sizes();
    printf("%d passed, %d failed\n", passed, failed);
    return failed != 0;
}
