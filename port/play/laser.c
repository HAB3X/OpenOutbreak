/* The laser of aiming at the pointer: from the muzzle along the barrel, which is the way the shot goes (char_fire_held_weapon_f1.c), to the first
   thing it meets. It lies in the room, so whatever stands before it hides it. */
#include "char_fire_held_weapon_f2.h"
#include "char_fire_held_weapon_f1_decls.h"
#include "options.h"
#include "enemy.h"
#include "camera.h"
#include "game.h"
#include "system.h"
#include "capcom/render_state.h"
#include "port/drawing/renderer.h"
#include "port/play/aim_view.h"

extern DrawObjFull gPlayers[];
extern Enemy gEnemyPool[ENEMIES];
f32 Angle_Sin16(s32 angle);
f32 Angle_Cos16(s32 angle);
s32 Grid_FirstTriangleHit(f32 *from, f32 *to, f32 *hit, f32 *normal, s32 a, s32 b, u8 *kind);
s32 Grid_ShortenSegment(f32 *from, f32 *to, f32 *hit, f32 *normal, s32 mask, s32 b, s32 *kind);

enum { ACTION_AIM = 2, STEP_READY = 1, IS_GUN = 0x10, PLAYERS = 8, PIECES = 24, EDGES = 8 };
static const f32 FAR = 3000.0f, BODY = 180.0f, THICK = 35.0f, SURFACE = 22.0f, BEFORE_WALL = 6.0f, TOWARDS_CAMERA = 25.0f;
static const f32 ALIGNED = 0.96f;                   /* 16 degrees: the hands are never quite still */
static const f32 DOT = 5.0f;                        /* half as wide, in dots of 640 */
#define CORE_COLOUR 0xFFB0A0
#define SOFT_COLOUR 0xFF2018

typedef struct Dot {
    f32 x, y;
    u32 z;
} Dot;

/* As a shot asks (Contact_SweepSegment): first the room's walls and doors, then on what is left of the way its faces. */
s32 find_wall(f32 *from, f32 *to, f32 *hit) {
    enum { STOPS_SHOT = 0x2FFFF };
    f32 end[3], normal[3];
    s32 kind;
    u8 face;
    s32 found = Grid_ShortenSegment(from, to, hit, normal, STOPS_SHOT, 0, &kind) == 1;

    if (Grid_FirstTriangleHit(from, found ? hit : to, end, normal, 0, 0, &face) == 1) {
        hit[0] = end[0];
        hit[1] = end[1];
        hit[2] = end[2];
        found = 1;
    }
    return found;
}

/* The muzzle and the way of the barrel, one long; 0 for no gun that is held ready. */
s32 gun_line(DrawObjFull *player, f32 *muzzle, f32 *way) {
    static const f32 along[3] = {0.0f, 0.0f, 1.0f};
    FireWeapon *weapon = &gWeapons[(u16)player->weaponKind];
    FireModel *model = D_003967EC[(u8)player->handItem].model;
    Mat44 turned;
    s32 i;

    if (player->act[0] != ACTION_AIM || player->act[1] != STEP_READY || player->handItem == 0 || model == NULL || !(weapon->flags & IS_GUN)) {
        return 0;
    }
    flvecApplyMat33(muzzle, weapon->muzzle, model->mtx);
    flmatInit(&turned);
    flmatRotY33(&turned, D_00239E94);
    flmatRotX33(&turned, gQuarterTurn);
    flmatMul33_2(&turned, model->mtx);
    flvecApplyMat33(way, along, &turned);
    for (i = 0; i < 3; i++) {
        muzzle[i] += model->pos[i];
    }
    return 1;
}

/* The same, but 0 also for a gun that does not point where the character aims: raised, being loaded or on its way up or down. */
static s32 find_barrel(DrawObjFull *player, s32 height, f32 *muzzle, f32 *way) {
    f32 slope = height != 0 ? 0.70711f : 1.0f;

    return gun_line(player, muzzle, way) &&
           way[0] * Angle_Sin16(player->rot[1]) * slope + way[1] * height * 0.70711f + way[2] * Angle_Cos16(player->rot[1]) * slope > ALIGNED;
}

/* How far along the way the skin of somebody is who stands in it; `best` when nobody nearer. */
static f32 reach(const f32 *from, const f32 *way, const f32 *body, f32 best) {
    f32 x = body[0] - from[0];
    f32 z = body[2] - from[2];
    f32 flat = way[0] * way[0] + way[2] * way[2];
    f32 part = (x * way[0] + z * way[2]) / flat;
    f32 height = from[1] + way[1] * part - body[1];

    x -= way[0] * part;
    z -= way[2] * part;
    return part > 0.0f && part < best && x * x + z * z < THICK * THICK && height > 0.0f && height < BODY ? part - SURFACE : best;
}

f32 end_of_shot(DrawObjFull *player, f32 *from, const f32 *way, s32 *on_enemy) {
    f32 to[3], hit[3];
    f32 far = FAR;
    s32 i;

    *on_enemy = 0;
    for (i = 0; i < 3; i++) {
        to[i] = from[i] + way[i] * FAR;
    }
    if (find_wall(from, to, hit)) {
        far = (hit[0] - from[0]) * way[0] + (hit[1] - from[1]) * way[1] + (hit[2] - from[2]) * way[2] - BEFORE_WALL;
    }
    for (i = 0; i < ENEMIES; i++) {
        Enemy *enemy = &gEnemyPool[i];

        if (enemy->active && enemy->hp > 0 && enemy->room == player->room) {
            f32 nearer = reach(from, way, enemy->pos, far);

            *on_enemy |= nearer < far;
            far = nearer;
        }
    }
    for (i = 0; i < PLAYERS; i++) {
        DrawObjFull *other = &gPlayers[i];

        if (other->active && other != player && other->room == player->room) {
            far = reach(from, way, other->pos, far);
        }
    }
    return far;
}

/* The place, with the depth the room is drawn with there. */
static s32 dot_at(const f32 *place, Dot *dot) {
    f32 away;

    if (!in_picture(place, &dot->x, &dot->y, &away) || away <= gCamera.near) {
        return 0;
    }
    dot->z = flPs2State.zMax * (gCamera.near / (gCamera.far - gCamera.near)) * (gCamera.far / away - 1.0f);
    return 1;
}

static void set_corner(ShapeCorner *c, f32 x, f32 y, u32 z, u32 colour, s32 alpha) {
    c->x = x * flPs2State.width / 640.0f;
    c->y = y;
    c->z = z;
    c->s = 0.0f;
    c->t = 0.0f;
    c->colour = (u32)alpha << 24 | colour;
}

/* A piece of the ray: soft, bright, soft. */
static void draw_piece(const Dot *a, const Dot *b, f32 across, f32 down, s32 alpha, s32 alpha_after) {
    static const f32 edges[4] = {-1.9f, -0.45f, 0.45f, 1.9f};       /* dots of 640 from the middle */
    ShapeCorner c[4];
    s32 i;

    for (i = 0; i < 3; i++) {
        s32 left = i != 0, right = i != 2;                          /* bright, or faded away */

        set_corner(&c[0], a->x + across * edges[i], a->y + down * edges[i], a->z, left ? CORE_COLOUR : SOFT_COLOUR, left ? alpha : 0);
        set_corner(&c[1], a->x + across * edges[i + 1], a->y + down * edges[i + 1], a->z, right ? CORE_COLOUR : SOFT_COLOUR, right ? alpha : 0);
        set_corner(&c[2], b->x + across * edges[i], b->y + down * edges[i], b->z, left ? CORE_COLOUR : SOFT_COLOUR, left ? alpha_after : 0);
        set_corner(&c[3], b->x + across * edges[i + 1], b->y + down * edges[i + 1], b->z, right ? CORE_COLOUR : SOFT_COLOUR, right ? alpha_after : 0);
        renderer_shape(SHAPE_STRIP, c, 0);
    }
}

/* Light on a skin or a wall: it is drawn a little before the place, or half of it would be inside. */
static void draw_glow(const f32 *place, f32 size) {
    ShapeCorner c[3];
    Dot at;
    f32 nearer[3];
    f32 away;
    s32 i;

    if (!in_picture(place, &at.x, &at.y, &away)) {
        return;
    }
    for (i = 0; i < 3; i++) {
        nearer[i] = place[i] + ((&gCamera.pos.x)[i] - place[i]) * TOWARDS_CAMERA / away;
    }
    if (!dot_at(nearer, &at)) {
        return;
    }
    for (i = 0; i < EDGES; i++) {
        s32 angle = i * (0x10000 / EDGES), after = angle + 0x10000 / EDGES;

        set_corner(&c[0], at.x, at.y, at.z, CORE_COLOUR, 0x80);
        set_corner(&c[1], at.x + size * Angle_Cos16(angle), at.y + size * Angle_Sin16(angle), at.z, SOFT_COLOUR, 0);
        set_corner(&c[2], at.x + size * Angle_Cos16(after), at.y + size * Angle_Sin16(after), at.z, SOFT_COLOUR, 0);
        renderer_shape(SHAPE_TRIANGLE, c, 0);
    }
}

void draw_laser(s32 height) {
    enum { STRONG = 0x68, WEAK = 0x20 };
    DrawObjFull *player = &gPlayers[gGame.playerNo];
    f32 from[3], way[3], place[3];
    f32 far, across, down, length;
    Dot last, next;
    s32 seen = 0;
    s32 on_enemy;
    s32 i;
    s32 k;

    if (!find_barrel(player, height, from, way)) {
        return;
    }
    far = end_of_shot(player, from, way, &on_enemy);
    for (i = 0; i <= PIECES; i++) {
        s32 now;

        for (k = 0; k < 3; k++) {
            place[k] = from[k] + way[k] * far * i / PIECES;
        }
        now = dot_at(place, &next);
        if (now && seen) {
            across = next.y - last.y;
            down = last.x - next.x;
            length = flSqrt(across * across + down * down);
            if (length > 0.01f) {
                draw_piece(&last, &next, across / length, down / length, STRONG - (STRONG - WEAK) * (i - 1) / PIECES,
                           STRONG - (STRONG - WEAK) * i / PIECES);
            }
        }
        seen = now;
        last = next;
    }
    if (seen && far < FAR) {
        draw_glow(place, DOT);
    }
}
