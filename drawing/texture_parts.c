#include "texture_parts.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/port.h"

typedef struct Place {
    float s, t;
    uint32_t vertex;
} Place;
typedef struct Box { float left, top, right, bottom; } Box;

// Each vertex points to another of its part, or to itself when it stands for the part.
static uint32_t part_of(uint32_t *points_to, uint32_t vertex) {
    while (points_to[vertex] != vertex)
        vertex = points_to[vertex] = points_to[points_to[vertex]];
    return vertex;
}

static void join(uint32_t *points_to, uint32_t a, uint32_t b) { points_to[part_of(points_to, a)] = part_of(points_to, b); }

static int by_place(const void *a, const void *b) {
    const Place *one = a, *other = b;
    if (one->s != other->s)
        return one->s < other->s ? -1 : 1;
    return one->t < other->t ? -1 : one->t > other->t;
}

static uint32_t as_part(const Box *box) {
    const float NONE = 1.0f / 512;
    bool repeats = box->left < -NONE || box->top < -NONE || box->right > 1 + NONE || box->bottom > 1 + NONE;
    if (repeats)
        return WHOLE_TEXTURE;
    const float sides[4] = {box->left, box->top, box->right, box->bottom};
    uint32_t part = 0;
    for (int i = 0; i < 4; i++)
        part |= (uint32_t)lroundf(fminf(fmaxf(sides[i], 0), 1) * 255) << 8 * i;
    return part;
}

void find_texture_parts(MeshVertex *all_vertices, uint32_t first, uint32_t vertex_count, const uint32_t *corners, uint32_t corner_count) {
    MeshVertex *vertices = all_vertices + first;
    uint32_t *points_to = malloc((vertex_count + 1) * sizeof *points_to);
    Place *places = malloc((vertex_count + 1) * sizeof *places);
    Box *boxes = malloc((vertex_count + 1) * sizeof *boxes);
    if (!points_to || !places || !boxes)
        stop_program("no memory for the texture places of %u corners", vertex_count);
    for (uint32_t i = 0; i < vertex_count; i++) {
        points_to[i] = i;
        places[i] = (Place){vertices[i].texture[0], vertices[i].texture[1], i};
        boxes[i] = (Box){INFINITY, INFINITY, -INFINITY, -INFINITY};
    }
    for (uint32_t i = 0; i + 2 < corner_count; i += 3) {
        join(points_to, corners[i] - first, corners[i + 1] - first);
        join(points_to, corners[i] - first, corners[i + 2] - first);
    }
    qsort(places, vertex_count, sizeof *places, by_place);
    for (uint32_t i = 1; i < vertex_count; i++)
        if (by_place(&places[i - 1], &places[i]) == 0)
            join(points_to, places[i - 1].vertex, places[i].vertex);
    for (uint32_t i = 0; i < vertex_count; i++) {
        Box *box = &boxes[part_of(points_to, i)];
        const float *at = vertices[i].texture;
        *box = (Box){fminf(box->left, at[0]), fminf(box->top, at[1]), fmaxf(box->right, at[0]), fmaxf(box->bottom, at[1])};
    }
    for (uint32_t i = 0; i < vertex_count; i++)
        vertices[i].part = as_part(&boxes[part_of(points_to, i)]);
    free(boxes);
    free(places);
    free(points_to);
}
