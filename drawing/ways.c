#include "ways.h"

#include <math.h>
#include <string.h>

static const double NOTHING = 1e-6, HARDLY_TURNED = 1e-4;

float mixed(float from, float to, float part) { return from + (to - from) * part; }

static double dot(const double *a, const double *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void cross(const double *a, const double *b, double *result) {
    double r[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    memcpy(result, r, sizeof r);
}

static void row_of(const float m[4][4], int row, double result[3]) {
    for (int i = 0; i < 3; i++)
        result[i] = m[row][i];
}

// Three axes at right angles and of length 1, the first along row `a` of the matrix, the second near row `b`. False when those have no two directions.
static bool axes_of(const float m[4][4], int a, int b, double axes[3][3]) {
    double x[3], y[3], across[3];
    row_of(m, a, x);
    row_of(m, b, y);
    double first = sqrt(dot(x, x));
    if (!(first > NOTHING))
        return false;
    for (int i = 0; i < 3; i++)
        axes[0][i] = x[i] / first;
    double along = dot(y, axes[0]);
    for (int i = 0; i < 3; i++)
        across[i] = y[i] - along * axes[0][i];
    double second = sqrt(dot(across, across));
    if (!(second > NOTHING) || second < 1e-3 * sqrt(dot(y, y)))
        return false;
    for (int i = 0; i < 3; i++)
        axes[1][i] = across[i] / second;
    cross(axes[0], axes[1], axes[2]);
    return true;
}

// The turn whose axes these are, as x, y, z and the cosine of half its angle.
static void quaternion_of(const double a[3][3], double q[4]) {
    double all = a[0][0] + a[1][1] + a[2][2];
    if (all > 0) {
        double s = sqrt(all + 1) * 2;
        q[3] = s / 4;
        q[0] = (a[1][2] - a[2][1]) / s;
        q[1] = (a[2][0] - a[0][2]) / s;
        q[2] = (a[0][1] - a[1][0]) / s;
        return;
    }
    int i = a[0][0] > a[1][1] ? (a[0][0] > a[2][2] ? 0 : 2) : (a[1][1] > a[2][2] ? 1 : 2), j = (i + 1) % 3, k = (i + 2) % 3;
    double s = sqrt(fmax(1 + a[i][i] - a[j][j] - a[k][k], 0)) * 2;
    q[i] = s / 4;
    q[j] = (a[i][j] + a[j][i]) / s;
    q[k] = (a[i][k] + a[k][i]) / s;
    q[3] = (a[j][k] - a[k][j]) / s;
}

static void axes_from(const double q[4], double a[3][3]) {
    double x = q[0], y = q[1], z = q[2], w = q[3];
    a[0][0] = 1 - 2 * (y * y + z * z), a[0][1] = 2 * (x * y + z * w), a[0][2] = 2 * (x * z - y * w);
    a[1][0] = 2 * (x * y - z * w), a[1][1] = 1 - 2 * (x * x + z * z), a[1][2] = 2 * (y * z + x * w);
    a[2][0] = 2 * (x * z + y * w), a[2][1] = 2 * (y * z - x * w), a[2][2] = 1 - 2 * (x * x + y * y);
}

// What is left of the matrix without its turn: a size, and a lean where the game has one.
static void size_of(const float m[4][4], const double turn[4], double size[3][3]) {
    double a[3][3];
    axes_from(turn, a);
    for (int row = 0; row < 3; row++) {
        double v[3];
        row_of(m, row, v);
        for (int i = 0; i < 3; i++)
            size[row][i] = dot(v, a[i]);
    }
}

static double length4(const double q[4]) { return sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]); }

static bool find_turns(Way *way) {
    static const int pairs[3][2] = {{0, 1}, {1, 2}, {2, 0}};
    double a[3][3], b[3][3];
    for (int i = 0; i < 3; i++) {
        bool first = axes_of(way->from, pairs[i][0], pairs[i][1], a), second = axes_of(way->to, pairs[i][0], pairs[i][1], b);
        if (!first && !second)
            continue;
        // What has no size at one end has the turn of the other.
        quaternion_of(first ? a : b, way->turn_from);
        quaternion_of(second ? b : a, way->turn_to);
        return true;
    }
    return false;
}

// Where the turn from the one to the other has its point that stays, and how far it moves along its own axis.
static void find_pivot(Way *way) {
    const double *a = way->turn_from, *b = way->turn_to;
    // The turn between, in the room: from `from` back to no turn, then to `to`.
    double axis[3] = {b[0] * a[3] - a[0] * b[3], b[1] * a[3] - a[1] * b[3], b[2] * a[3] - a[2] * b[3]}, turned[3], move[3], sideways[3], around[3];
    cross(b, a, turned);
    for (int i = 0; i < 3; i++) {
        axis[i] -= turned[i];
        move[i] = (double)way->to[3][i] - way->from[3][i];
    }
    double size = sqrt(dot(axis, axis));
    if (way->half_angle < HARDLY_TURNED || !(size > NOTHING)) {
        memcpy(way->along, move, sizeof move);
        return;
    }
    for (int i = 0; i < 3; i++)
        axis[i] /= size;
    double along = dot(move, axis), reach = 1 / tan(way->half_angle);
    for (int i = 0; i < 3; i++) {
        way->along[i] = along * axis[i];
        sideways[i] = move[i] - way->along[i];
    }
    cross(axis, sideways, around);
    for (int i = 0; i < 3; i++)
        way->pivot[i] = (sideways[i] + reach * around[i]) / 2;
}

Way way_between(const float from[4][4], const float to[4][4], WayKind kind) {
    Way way = {.still = memcmp(from, to, 16 * sizeof(float)) == 0};
    memcpy(way.from, from, sizeof way.from);
    memcpy(way.to, to, sizeof way.to);
    if (way.still)
        return way;
    way.turns = find_turns(&way);
    if (way.turns) {
        const double *a = way.turn_from;
        double *b = way.turn_to, same = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
        if (same < 0)
            for (int i = 0; i < 4; i++)
                b[i] = -b[i];
        // The angle from the distance: a cosine near 1 has no digits left for a small one.
        double apart[4] = {b[0] - a[0], b[1] - a[1], b[2] - a[2], b[3] - a[3]}, half = length4(apart) / 2;
        way.half_angle = 2 * asin(half > 1 ? 1 : half);
        size_of(way.from, way.turn_from, way.size_from);
        size_of(way.to, way.turn_to, way.size_to);
    }
    if (way.turns && kind == WAY_ABOUT_JOINT)
        find_pivot(&way);
    else
        for (int i = 0; i < 3; i++)
            way.along[i] = (double)to[3][i] - from[3][i];
    return way;
}

static void turn_at(const Way *way, double part, double q[4]) {
    double before = 1 - part, after = part, whole = sin(way->half_angle);
    if (way->half_angle > HARDLY_TURNED) {
        before = sin(before * way->half_angle) / whole;
        after = sin(after * way->half_angle) / whole;
    }
    for (int i = 0; i < 4; i++)
        q[i] = way->turn_from[i] * before + way->turn_to[i] * after;
    double length = length4(q);
    for (int i = 0; i < 4; i++)
        q[i] /= length;
}

// The pivot's arm as it has turned by now: the way back to no turn, then the present one.
static void turned_arm(const Way *way, const double now[3][3], double arm[3]) {
    double back[3][3], local[3];
    axes_from(way->turn_from, back);
    for (int i = 0; i < 3; i++)
        local[i] = dot(way->pivot, back[i]);
    for (int i = 0; i < 3; i++)
        arm[i] = local[0] * now[0][i] + local[1] * now[1][i] + local[2] * now[2][i];
}

void way_at(const Way *way, float part, float result[4][4]) {
    if (way->still || part <= 0 || part >= 1) {
        memcpy(result, part >= 1 ? way->to : way->from, sizeof way->to);
        return;
    }
    for (int row = 0; row < 4; row++)
        for (int i = 0; i < 4; i++)
            result[row][i] = mixed(way->from[row][i], way->to[row][i], part);
    if (!way->turns)
        return;
    double q[4], turn[3][3], arm[3];
    turn_at(way, part, q);
    axes_from(q, turn);
    for (int row = 0; row < 3; row++) {
        double size[3];
        for (int i = 0; i < 3; i++)
            size[i] = way->size_from[row][i] + (way->size_to[row][i] - way->size_from[row][i]) * part;
        for (int i = 0; i < 3; i++)
            result[row][i] = (float)(size[0] * turn[0][i] + size[1] * turn[1][i] + size[2] * turn[2][i]);
    }
    turned_arm(way, turn, arm);
    for (int i = 0; i < 3; i++)
        result[3][i] = (float)(way->from[3][i] + (way->pivot[i] - arm[i]) + way->along[i] * part);
}

float way_turn(const Way *way) { return way->turns ? (float)(way->half_angle * 2 * 57.29578) : 0; }

float way_length(const Way *way, const float point[3]) {
    float sum = 0;
    for (int i = 0; i < 3; i++) {
        float move = way->to[3][i] - way->from[3][i];
        for (int row = 0; row < 3; row++)
            move += point[row] * (way->to[row][i] - way->from[row][i]);
        sum += move * move;
    }
    return sqrtf(sum);
}
