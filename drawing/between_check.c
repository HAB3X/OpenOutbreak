#include "between_check.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../platform/port.h"
#include "mesh_between.h"

typedef enum { SCREEN, CLIP, LIGHT, OTHER, BONE, CUT, FLAT, NUMBERS } Number;
static const char *const names[NUMBERS] = {"place on the screen", "edge of the view", "light", "colour, fog and slide",
                                           "bones", "cut triangles", "flat pieces"};
typedef struct Found {
    uint64_t compared, different;
    double most;                            // apart, as a part of the largest number of the same matrix or colour, or of 1
    // where that was: the step and the mesh or vertex in it, both counted from 0, the number's place in its matrix, and both numbers
    uint64_t step;
    uint32_t item, place;
    float made, wanted;
} Found;
static Found at_end[NUMBERS], at_start[NUMBERS];
static uint32_t item;                       // which mesh or vertex is compared now
static uint64_t steps, meshes, mixed_meshes, lists_differ;
static bool started;

void between_check_start(void) { started = true; }

static void compare(Found *found, const float *a, const float *b, uint32_t count) {
    double largest = 1;
    for (uint32_t i = 0; i < count; i++)
        largest = fmax(largest, fmax(fabs((double)a[i]), fabs((double)b[i])));
    for (uint32_t i = 0; i < count; i++) {
        found->compared++;
        if (memcmp(&a[i], &b[i], sizeof *a) == 0 || a[i] == b[i])
            continue;
        double apart = fabs((double)a[i] - (double)b[i]) / largest;
        found->different++;
        if (!(apart <= found->most)) {
            found->most = apart;
            found->step = steps;
            found->item = item;
            found->place = i;
            found->made = a[i];
            found->wanted = b[i];
        }
    }
}

static void compare_blocks(Found *found, const MeshBlock *a, const MeshBlock *b, bool with_light) {
    const MeshConstants *x = &a->constants, *y = &b->constants;
    compare(&found[SCREEN], x->to_screen[0], y->to_screen[0], 16);
    compare(&found[CLIP], x->to_clip[0], y->to_clip[0], 16);
    if (with_light) {
        compare(&found[LIGHT], x->light[0], y->light[0], 12);
        compare(&found[LIGHT], x->light_colour[0], y->light_colour[0], 12);
        compare(&found[LIGHT], x->light_ambient[0], y->light_ambient[0], 12);
        compare(&found[LIGHT], x->reach, y->reach, 3);
    }
    compare(&found[OTHER], x->fade, y->fade, 4);
    compare(&found[OTHER], x->ambient, y->ambient, 4);
    compare(&found[OTHER], x->fog, y->fog, 2);
    compare(&found[OTHER], x->material, y->material, 4);
    compare(&found[OTHER], x->material_ambient, y->material_ambient, 4);
    compare(&found[OTHER], a->fog_colour, b->fog_colour, 4);
}

// `grows`: a part that was shrunk to nothing has no direction yet, and has one as soon as it is more than that.
static void compare_bones(Found *found, const Bone *a, const Bone *b, uint32_t used, bool grows) {
    static const float NOTHING[3];
    for (int i = 0; i < BONES; i++)
        if (used >> i & 1) {
            compare(found, a[i].place[0], b[i].place[0], 16);
            for (int row = 0; row < 3; row++)
                if (!grows || memcmp(b[i].place[row], NOTHING, sizeof NOTHING) != 0)
                    compare(found, a[i].facing[row], b[i].facing[row], 4);
        }
}

static void check_end(const ShapeList *now) {
    PictureLists made = between_at(NULL, NULL, 1);
    const MeshList *own = mesh_list();
    if (made.meshes->draw_count != own->draw_count || made.shapes->draw_count != now->draw_count || made.shapes->vertex_count != now->vertex_count) {
        lists_differ++;
        return;
    }
    for (uint32_t i = 0; i < own->draw_count; i++) {
        const MeshDraw *a = &made.meshes->draws[i], *b = &own->draws[i];
        item = i;
        if (a->mesh != b->mesh || a->count != b->count) {
            lists_differ++;
            continue;
        }
        compare_blocks(at_end, &made.meshes->blocks[a->block], &own->blocks[b->block], true);
        compare(&at_end[OTHER], made.meshes->blocks[a->block].constants.scroll[0], own->blocks[b->block].constants.scroll[0], 12);
        if (!a->mesh)
            for (uint32_t k = 0; k < a->count; k++)
                compare(&at_end[CUT], made.meshes->ready[a->first + k].place, own->ready[b->first + k].place, 15);
        else if (a->mesh->program->bones)
            compare_bones(&at_end[BONE], &made.meshes->bones[a->bones], &own->bones[b->bones], own->moves[i].slots, false);
    }
    for (uint32_t i = 0; i < now->vertex_count; i++) {
        item = i;
        compare(&at_end[FLAT], &made.shapes->vertices[i].x, &now->vertices[i].x, 5);
        lists_differ += memcmp(made.shapes->vertices[i].colour, now->vertices[i].colour, 4) != 0;
    }
}

// Only what is mixed can be compared with the step before; and its light only where it still is the same light.
// The place of a mesh and that of its camera are both far from the room's origin, and their difference may be small. What is left of it is right only
// to the last bits of what was added up, however small it is itself. Answers the largest number that goes into a mesh's edge of the view.
static float largest_summand(const MeshList *list, uint32_t draw) {
    const MeshMoves *moves = &list->moves[draw];
    const StepCamera *camera = &list->cameras[moves->camera];
    float place = 0, scale = 0;
    for (int i = 0; i < 3; i++)
        place = fmaxf(place, fmaxf(fabsf(list->places[moves->places][3][i]), fabsf(camera->view[3][i])));
    for (int row = 0; row < 3; row++)
        for (int i = 0; i < 4; i++)
            scale = fmaxf(scale, fabsf(camera->to_clip[row][i]));
    return place * scale;
}

// Takes for right what is off by no more than two steps of a float of that size.
static void allow_last_bits(float *made, const float *wanted, float summand) {
    for (int i = 12; i < 16; i++)           // the row that moves
        if (fabsf(made[i] - wanted[i]) <= 2 * FLT_EPSILON * summand)
            made[i] = wanted[i];
}

static void check_start(void) {
    const float NEARLY_NOTHING = 1e-7f;
    PictureLists made = between_at(NULL, NULL, NEARLY_NOTHING);
    const MeshList *own = mesh_list(), *before = mesh_list_before();
    uint32_t at = 0;
    for (uint32_t i = 0; i < own->draw_count; i++) {
        if (!own->draws[i].mesh)
            continue;
        while (at < made.meshes->draw_count && !made.meshes->draws[at].mesh)
            at++;
        const MeshDraw *draw = &made.meshes->draws[at++];
        int32_t old = mesh_between_partner(i);
        meshes++;
        if (old < 0 || mesh_between_camera_cut(own->moves[i].camera))
            continue;
        mixed_meshes++;
        item = i;
        MeshBlock block = made.meshes->blocks[draw->block];
        const MeshBlock *wanted = &before->blocks[before->draws[old].block];
        allow_last_bits(block.constants.to_clip[0], wanted->constants.to_clip[0], largest_summand(before, (uint32_t)old));
        compare_blocks(at_start, &block, wanted, false);
        if (draw->mesh->program->bones)
            compare_bones(&at_start[BONE], &made.meshes->bones[draw->bones], &before->bones[before->draws[old].bones], own->moves[i].slots, true);
    }
}

void between_check_step(const ShapeList *before, ShapeList *now) {
    if (!started)
        return;
    between_at(before, now, 1);
    check_end(now);
    check_start();
    steps++;
}

static void print(const char *title, const Found *found) {
    printf("  %s\n", title);
    for (int i = 0; i < NUMBERS; i++)
        if (found[i].compared) {
            printf("    %-24s %12llu numbers, %llu differ, at most by %.2g\n", names[i], (unsigned long long)found[i].compared,
                   (unsigned long long)found[i].different, found[i].most);
            if (found[i].different)
                printf("%30sstep %llu, item %u, number %u: %.9g instead of %.9g\n", "", (unsigned long long)found[i].step, found[i].item, found[i].place,
                       (double)found[i].made, (double)found[i].wanted);
        }
}

bool between_check_print(void) {
    if (!started)
        return true;
    printf("pictures between: %llu steps, %llu meshes, %llu of them mixed; %llu lists differ\n", (unsigned long long)steps, (unsigned long long)meshes,
           (unsigned long long)mixed_meshes, (unsigned long long)lists_differ);
    print("at 1, against the step's own", at_end);
    print("at 0, against the step before", at_start);
    double most = 0;
    for (int i = 0; i < NUMBERS; i++)
        most = fmax(most, fmax(at_end[i].different ? 1 : 0, at_start[i].most));
    return steps && !lists_differ && most <= 1e-4;
}
