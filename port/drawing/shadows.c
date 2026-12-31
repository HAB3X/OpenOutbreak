/* The shadows characters throw (ingame.c), told to the renderer in place of the PS2's drawing commands.

   Each part of a body has a box of eight points. Its outline, seen from the light, and the same outline dropped onto the floor are the
   two ends of a solid. Where the front of a solid is in front of what the camera sees and its back is not, that dot is in shadow. The
   renderer counts this in a picture of its own. */
#include "common.h"
#include "ps2mem.h"
#include "system.h"
#include "options.h"
#include "object.h"
#include "model.h"
#include "vu0.h"
#include "capcom/render_state.h"
#include "shadow_volume.h"
#include "port/drawing/renderer.h"
#include "port/drawing/shadows.h"

#define PARTS 19
#define POINTS 13               /* of a strip: 4 at the bottom, 4 at the top, 4 ways its sides face, the middle */
#define SIDES 8
#define MIDDLE 12
#define MOST_OUTLINE 24
#define FLOOR 200.0f            /* below the body's first bone */
#define NEAREST -2.0f           /* a solid that comes nearer to the camera is not drawn */
#define MOST_PLACE 0xFFFF       /* the PS2's drawing area in 1/16 dots */

typedef struct {
    u16 bone, strips, first;
} ShadowPart;

typedef struct {
    f32 place[3];
} ShadowPoint;

typedef struct {
    u8 unk0[0x820];
    FlBone *bone[(0x1460 - 0x820) / 4];
    ShadowPart *parts;          /* 0x1460 */
    ShadowPoint *points;
} ShadowModel;

typedef struct {
    s32 object;
    f32 light[3];
} QueuedShadow;

extern QueuedShadow gShadowQueue[];
extern s16 gShadowQueueCount;
extern f32 D_00239E0C;          /* what a height of 0 counts as */
extern f32 gShadowLightPos[4];
extern f32 flPS2VIEWPROJ[4][4];
extern Mat44 flPS2CLIPPROJ;
extern u16 gSceneShadowAlpha[];
void sceVu0DropShadowMatrix(f32 m[4][4], f32 light[4], f32 a, f32 b, f32 c, s32 near_light);

/* The vector routines work on rows at multiples of 16 bytes. */
typedef union {
    f32 row[4];
    u128 whole;
} Place;
typedef union {
    s32 row[4];
    u128 whole;
} ScreenPlace;

static ScreenPlace upper[MOST_OUTLINE], dropped[MOST_OUTLINE];
static f32 upper_exact[MOST_OUTLINE][2], dropped_exact[MOST_OUTLINE][2];

/* What sceVu0RotTransPers works out, without cutting it off. */
static void place_exactly(f32 *out, const Place *in_view) {
    const f32 *v = in_view->row;
    f32 w = flPS2VIEWPROJ[0][3] * v[0] + flPS2VIEWPROJ[1][3] * v[1] + flPS2VIEWPROJ[2][3] * v[2] + flPS2VIEWPROJ[3][3] * v[3];
    s32 k;

    for (k = 0; k < 2; k++) {
        out[k] = 16.0f * (flPS2VIEWPROJ[0][k] * v[0] + flPS2VIEWPROJ[1][k] * v[1] + flPS2VIEWPROJ[2][k] * v[2] + flPS2VIEWPROJ[3][k] * v[3]) / w;
    }
}

static s32 is_on_screen(const ScreenPlace *p) {
    return p->row[0] >= 0 && p->row[0] <= MOST_PLACE && p->row[1] >= 0 && p->row[1] <= MOST_PLACE;
}

/* One face of the solid, as a strip of triangles. The first three corners say which side of it the camera sees. */
static void draw_face(const ScreenPlace **corners, const f32 **exact, const s32 *points, s32 count) {
    ShadowCorner given[4];
    const s32 *a = corners[0]->row, *b = corners[1]->row, *c = corners[2]->row;
    s32 across = a[0] - b[0], down = a[1] - b[1];
    s32 i;

    for (i = 0; i < count; i++) {
        given[i].x = corners[i]->row[0];
        given[i].y = corners[i]->row[1];
        given[i].z = corners[i]->row[2];
        given[i].exact_x = exact[i][0];
        given[i].exact_y = exact[i][1];
        given[i].point = points[i];
    }
    renderer_shadow_face(given, count, across * (a[1] - c[1]) - down * (a[0] - c[0]) < 0);
}

/* The points that are the strip's edge as the light sees it, by which of its four sides face the light. */
static const s8 *outline_of(const ShadowPoint *strip, Mat44 *bone, const s8 **ends, s32 *count) {
    Place side;
    s32 sides = 0;
    s32 i;
    s32 k;

    for (i = 3; i >= -1; i--) {
        const f32 *way = strip[i >= 0 ? SIDES + i : MIDDLE].place;

        for (k = 0; k < 3; k++) {
            side.row[k] = way[k];
        }
        side.row[3] = 0.0f;
        sceVu0ApplyMatrix(side.row, bone->m, side.row);
        if (i >= 0) {
            sides = sides * 2 + (sceVu0InnerProduct(side.row, gShadowLightPos) > 0.0f);
        }
    }
    *ends = D_00358D80[sides].caps;
    *count = D_00358D80[sides].count;
    return sceVu0InnerProduct(side.row, gShadowLightPos) > 0.0f ? D_00358D80[sides].lit : D_00358D80[sides].unlit;
}

static void tell_solid(u32 body, s32 number, const ShadowPoint *strip, Mat44 *bone, Mat44 *onto_floor) {
    ShadowSolid solid;
    s32 i;
    s32 k;

    solid.body = body;
    solid.number = number;
    for (i = 0; i < SHADOW_POINTS; i++) {
        for (k = 0; k < 3; k++) {
            solid.points[i][k] = strip[i].place[k];
        }
    }
    for (i = 0; i < 4; i++) {
        for (k = 0; k < 4; k++) {
            solid.bone[i][k] = bone->m[i][k];
            solid.onto_floor[i][k] = onto_floor->m[i][k];
        }
    }
    solid.view = (u32)PS2_SPR(0x70003F40);
    solid.to_screen = (u32)flPS2VIEWPROJ;
    solid.to_clip = (u32)&flPS2CLIPPROJ;
    renderer_shadow_solid(&solid);
}

static void draw_strip(u32 body, s32 number, const ShadowPoint *strip, Mat44 *bone, Mat44 *onto_floor) {
    const s8 *ends;
    s32 count;
    const s8 *outline = outline_of(strip, bone, &ends, &count);
    f32 (*view)[4] = (f32 (*)[4])PS2_SPR(0x70003F40);
    Place in_view[2][MOST_OUTLINE];
    s32 nearest = -2;
    s32 i;
    s32 k;

    for (i = 0; i < count; i++) {
        Place place, on_floor;

        for (k = 0; k < 3; k++) {
            place.row[k] = strip[outline[i]].place[k];
        }
        place.row[3] = 1.0f;
        sceVu0ApplyMatrix(place.row, bone->m, place.row);
        sceVu0ApplyMatrix(on_floor.row, onto_floor->m, place.row);
        sceVu0ApplyMatrix(in_view[0][i].row, view, place.row);
        sceVu0ApplyMatrix(in_view[1][i].row, view, on_floor.row);
        for (k = 0; k < 2; k++) {
            if (nearest < in_view[k][i].row[2]) {
                nearest = in_view[k][i].row[2];
            }
        }
    }
    if (nearest > NEAREST) {
        return;
    }
    for (i = 0; i < count; i++) {
        sceVu0RotTransPers(upper[i].row, flPS2VIEWPROJ, in_view[0][i].row, 1);
        sceVu0RotTransPers(dropped[i].row, flPS2VIEWPROJ, in_view[1][i].row, 1);
        place_exactly(upper_exact[i], &in_view[0][i]);
        place_exactly(dropped_exact[i], &in_view[1][i]);
        if (!is_on_screen(&upper[i]) || !is_on_screen(&dropped[i])) {
            return;
        }
    }
    tell_solid(body, number, strip, bone, onto_floor);
    for (i = 0; i < count; i += 2) {
        const ScreenPlace *side[4];
        const f32 *exact[4];
        s32 points[4];

        for (k = 0; k < 2; k++) {
            side[2 * k] = &upper[i + k];
            side[2 * k + 1] = &dropped[i + k];
            exact[2 * k] = upper_exact[i + k];
            exact[2 * k + 1] = dropped_exact[i + k];
            points[2 * k] = outline[i + k];
            points[2 * k + 1] = outline[i + k] + SHADOW_DROPPED;
        }
        draw_face(side, exact, points, 4);
    }
    count = *ends++;
    for (i = 0; i < count; i++, ends += 3) {
        const ScreenPlace *end[3];
        const f32 *exact[3];
        s32 points[3];

        for (k = 0; k < 3; k++) {
            end[k] = &upper[ends[k]];
            exact[k] = upper_exact[ends[k]];
            points[k] = outline[ends[k]];
        }
        draw_face(end, exact, points, 3);
    }
}

s32 draw_drop_shadow(DrawObjFull *object) {
    ShadowModel *model = *(ShadowModel **)&object->model;
    Mat44 bone, onto_floor;
    f32 floor = model->bone[0]->world[3][1] - FLOOR;
    s32 number = 0;
    s32 i;
    s32 k;

    if (floor == 0.0f) {
        floor = D_00239E0C;
    }
    sceVu0DropShadowMatrix(onto_floor.m, gShadowLightPos, 0.0f, 1.0f / floor, 0.0f, 0);
    for (i = 0; i < PARTS; i++) {
        const ShadowPart *part = &model->parts[i];

        if (part->strips != 0) {
            flmatCopy(&bone, (Mat44 *)model->bone[part->bone]);
            for (k = 0; k < part->strips; k++) {
                draw_strip((u32)object, number++, &model->points[part->first + k * POINTS], &bone, &onto_floor);
            }
        }
    }
    return 1;
}

void Shadow_DrawQueued(void) {
    s32 i;
    s32 k;

    if (gOptions.unk45 != 1) {
        return;
    }
    flSetRenderState(RS_TEX_FILTER, RF_TEX_NEAREST);
    if (gShadowQueueCount == 0) {
        return;
    }
    renderer_shadows_begin();
    for (i = 0; i < gShadowQueueCount; i++) {
        QueuedShadow *shadow = &gShadowQueue[i];
        s32 object = shadow->object;

        if (object != 0) {
            shadow->object = 0;
            for (k = 0; k < 3; k++) {
                gShadowLightPos[k] = shadow->light[k];
            }
            gShadowLightPos[3] = 1.0f;
            draw_drop_shadow((DrawObjFull *)object);
        }
    }
    gShadowQueueCount = 0;
    renderer_shadows_end(gSceneShadowAlpha[0]);
}
