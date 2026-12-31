// What happens to a whole triangle: a program keeps it, leaves it out, or cuts off what is outside the view.
#include "mesh_programs.h"

#include <math.h>
#include <string.h>

#define FULL 128.0f

typedef struct Edge { int32_t axis; float side; } Edge;         // the view ends where this axis is side * w

// In the programs' order. The nearest comes first, so that later edges never see a corner behind the camera.
static const Edge edges[] = {{2, -1}, {2, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 1}};
enum { EDGES = sizeof edges / sizeof edges[0] };

static bool is_outside(const float clip[4], Edge edge) { return clip[edge.axis] * edge.side > fabsf(clip[3]); }

static bool reaches_outside(const ShadedCorner corners[3]) {
    for (int32_t i = 0; i < 3; i++)
        for (int32_t e = 0; e < EDGES; e++)
            if (is_outside(corners[i].clip, edges[e]))
                return true;
    return false;
}

static bool all_past_one_edge(const ShadedCorner corners[3]) {
    for (int32_t e = 0; e < EDGES; e++)
        if (is_outside(corners[0].clip, edges[e]) && is_outside(corners[1].clip, edges[e]) && is_outside(corners[2].clip, edges[e]))
            return true;
    return false;
}

static bool faces_away(const ShadedCorner corners[3]) {
    float place[3][2];
    for (int32_t i = 0; i < 3; i++)
        for (int32_t k = 0; k < 2; k++)
            place[i][k] = corners[i].screen[k] * (1.0f / corners[i].screen[3]);
    float ax = place[1][0] - place[0][0], ay = place[1][1] - place[0][1];
    float bx = place[2][0] - place[0][0], by = place[2][1] - place[0][1];
    return (bx * ay - ax * by) * corners[2].turn < 0;
}

TriangleFate judge_triangle(const GraphicsProgram *program, const ShadedCorner corners[3]) {
    if (reaches_outside(corners))
        return program->cuts && !all_past_one_edge(corners) ? TRIANGLE_CUT : TRIANGLE_DROPPED;
    return program->back_hidden && faces_away(corners) ? TRIANGLE_DROPPED : TRIANGLE_KEPT;
}

// The numbers a cut blends: the place, the colour, the place in the texture and the shares of the three corners.
enum { SHARES = 10, BLENDED = 13 };
typedef struct CutCorner { float value[BLENDED]; } CutCorner;

static CutCorner crossing(const CutCorner *from, const CutCorner *to, Edge edge) {
    float before = from->value[edge.axis] - from->value[3] * edge.side, after = to->value[edge.axis] - to->value[3] * edge.side;
    float part = fabsf(before / (after - before));
    CutCorner made;
    for (int32_t i = 0; i < BLENDED; i++)
        made.value[i] = (to->value[i] - from->value[i]) * part + from->value[i];
    return made;
}

static int32_t cut_at(Edge edge, const CutCorner *corners, int32_t count, CutCorner *kept) {
    int32_t made = 0;
    for (int32_t i = 0; i < count; i++) {
        const CutCorner *from = &corners[i], *to = &corners[(i + 1) % count];
        bool from_outside = is_outside(from->value, edge), to_outside = is_outside(to->value, edge);
        if (!from_outside)
            kept[made++] = *from;
        if (from_outside != to_outside)
            kept[made++] = crossing(from, to, edge);
    }
    return made;
}

int32_t cut_triangle(const GraphicsProgram *program, const MeshConstants *constants, const ShadedCorner corners[3],
                     ShadedCorner cut[MOST_CORNERS]) {
    CutCorner shapes[2][MOST_CORNERS];
    int32_t count = 3;
    for (int32_t i = 0; i < 3; i++) {
        memcpy(shapes[0][i].value, corners[i].clip, sizeof corners[i].clip);
        for (int32_t k = 0; k < 4; k++)
            shapes[0][i].value[4 + k] = (float)corners[i].colour[k];
        memcpy(shapes[0][i].value + 8, corners[i].texture, sizeof corners[i].texture);
        for (int32_t k = 0; k < 3; k++)
            shapes[0][i].value[SHARES + k] = i == k;
    }
    for (int32_t e = 0; e < EDGES && count > 0; e++)
        count = cut_at(edges[e], shapes[e & 1], count, shapes[~e & 1]);
    for (int32_t i = 0; i < count; i++) {
        const float *value = shapes[EDGES & 1][i].value;
        for (int32_t k = 0; k < 4; k++) {
            cut[i].screen[k] = constants->viewport[0][k] * value[0] + constants->viewport[1][k] * value[1]
                               + constants->viewport[2][k] * value[2] + constants->viewport[3][k] * value[3];
            float colour = value[4 + k];
            cut[i].colour[k] = (int32_t)(k < 3 && colour > FULL ? FULL : colour);
        }
        memcpy(cut[i].clip, value, sizeof cut[i].clip);
        memcpy(cut[i].texture, value + 8, sizeof cut[i].texture);
        memcpy(cut[i].shares, value + SHARES, sizeof cut[i].shares);
        cut[i].fog = program->fog ? corner_fog(constants, cut[i].screen[3]) : 255.0f;
        cut[i].turn = 1;
    }
    return count;
}
