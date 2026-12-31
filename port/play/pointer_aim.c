/* Aiming at the pointer: the character turns to what lies under it, as fast as a quick turn, and holds the weapon high or low when that is
   where it lies. An enemy counts from head to foot; else it is the place on the floor. */
#include "options.h"
#include "object.h"
#include "enemy.h"
#include "camera.h"
#include "game.h"
#include "gamedecl.h"
#include "sprite2d.h"
#include "system.h"
#include "capcom/render_state.h"
#include "port/play/aim_view.h"
#include "port/play/comfort.h"
#include "port/play/photo.h"
#include "port/play/play.h"
#include "port/play/view.h"

extern DrawObjFull gPlayers[];
extern Enemy gEnemyPool[50];
s16 Geom_HeadingTo(const f32 *a, const f32 *b);
s32 Sprite2D_DrawRectScreen(Rect2D *r);
void flSinCos(f32 *sine, f32 *cosine, f32 angle);
f32 Angle_Sin16(s32 angle);
f32 Angle_Cos16(s32 angle);
f32 flSqrt(f32 v);

enum { TURN = 0x1111, ACROSS = 320, DOWN = 224 };                 /* 24 degrees a step; half the picture */
enum { MARK_CROSS = 1, MARK_LASER = 2, MARK_OF_VIEW = 4 };
static const f32 WEAPON = 140.0f, BODY = 180.0f, THICK = 0.22f, FAR = 3000.0f, TOO_NEAR = 30.0f, AHEAD = 300.0f;
static const f32 STEEP = 0.4f;                      /* up or down against the way there: the game tilts by 45 degrees, half of that is nearer */
#define WHITE 0xE0F0F0F0
#define ORANGE 0xF0FF9820                           /* as the pointer over a thing that can be clicked */
#define SHADE 0x60080E20

static struct { f32 to[3]; s32 on_enemy, height; } aim;
static struct { s16 x, y; s32 marks; } shown;     /* for one step */
void game_DrawCb_RunFrame(void);
extern u32 flSystemRenderOperation;               /* the drawing settings, the RF_ parts of it */
enum { ZTEST_AT = 12 };

static f32 lens(void) {
    f32 sine, cosine;

    flSinCos(&sine, &cosine, gCamera.fov * 3.14159265f / 360.0f);
    return cosine / sine;
}

s32 in_picture(const f32 *place, f32 *x, f32 *y, f32 *away) {
    f32 seen[3];
    s32 i;

    for (i = 0; i < 3; i++) {
        seen[i] = place[0] * gViewMatrix.m[0][i] + place[1] * gViewMatrix.m[1][i] + place[2] * gViewMatrix.m[2][i] + gViewMatrix.m[3][i];
    }
    if (seen[2] > -1.0f) {
        return 0;
    }
    *away = -seen[2];
    *x = ACROSS + ACROSS * seen[0] * lens() / (4.0f / 3.0f) / -seen[2];
    *y = DOWN - DOWN * seen[1] * lens() / -seen[2];
    return 1;
}

/* The way from the camera through a dot of the picture. */
static void way_through(f32 x, f32 y, f32 *way) {
    f32 seen[3];
    s32 i;

    seen[0] = (x - ACROSS) / ACROSS * (4.0f / 3.0f) / lens();
    seen[1] = (DOWN - y) / DOWN / lens();
    seen[2] = -1.0f;
    for (i = 0; i < 3; i++) {
        way[i] = seen[0] * gViewMatrix.m[i][0] + seen[1] * gViewMatrix.m[i][1] + seen[2] * gViewMatrix.m[i][2];
    }
}

static void weapon_place(f32 *place) {
    DrawObjFull *player = &gPlayers[gGame.playerNo];

    place[0] = player->pos[0];
    place[1] = player->pos[1] + WEAPON;
    place[2] = player->pos[2];
}

/* A wall between the two stops a shot. */
s32 can_be_hit(const Enemy *enemy) {
    f32 from[3], to[3], hit[3];

    weapon_place(from);
    to[0] = enemy->pos[0];
    to[1] = enemy->pos[1] + BODY / 2.0f;
    to[2] = enemy->pos[2];
    return !find_wall(from, to, hit);
}

/* The living enemy that is drawn under the pointer, the nearest to the camera of several. */
static Enemy *enemy_at(f32 x, f32 y, f32 *height) {
    Enemy *found = NULL;
    f32 largest = 0.0f;
    s32 i;

    for (i = 0; i < ENEMIES; i++) {
        Enemy *enemy = &gEnemyPool[i];
        f32 head[3];
        f32 foot_x, foot_y, head_x, head_y, size, away;

        if (!enemy->active || enemy->hp <= 0 || enemy->room != gPlayers[gGame.playerNo].room) {
            continue;
        }
        head[0] = enemy->pos[0];
        head[1] = enemy->pos[1] + BODY;
        head[2] = enemy->pos[2];
        if (!in_picture(enemy->pos, &foot_x, &foot_y, &away) || !in_picture(head, &head_x, &head_y, &away)) {
            continue;
        }
        size = foot_y - head_y;
        if (size > largest && y > head_y && y < foot_y && x > foot_x - size * THICK && x < foot_x + size * THICK &&
            can_be_hit(enemy)) {
            largest = size;
            found = enemy;
            *height = enemy->pos[1] + BODY * (foot_y - y) / size;
        }
    }
    return found;
}

static void find_place(f32 x, f32 y, const f32 *from) {
    f32 way[3];
    f32 height, part, flat;
    s32 i;
    Enemy *enemy = enemy_at(x, y, &height);

    aim.on_enemy = enemy != NULL;
    if (enemy != NULL) {
        aim.to[0] = enemy->pos[0];
        aim.to[1] = height;
        aim.to[2] = enemy->pos[2];
        return;
    }
    way_through(x, y, way);
    part = way[1] != 0.0f ? (from[1] - WEAPON - gCamera.pos.y) / way[1] : 0.0f;
    flat = flSqrt(way[0] * way[0] + way[2] * way[2]);
    if (part <= 0.0f || part * flat > FAR) {
        part = flat > 0.0f ? FAR / flat : 0.0f;                 /* over the horizon: only the direction counts */
    }
    for (i = 0; i < 3; i++) {
        aim.to[i] = i == 1 ? from[1] : (&gCamera.pos.x)[i] + way[i] * part;
    }
}

/* Where the pointer starts when the weapon comes up: ahead of the character, so that nobody turns by itself. The place across, times 0x10000,
   and the one down. */
s32 port_pointer_start(void) {
    DrawObjFull *player = &gPlayers[gGame.playerNo];
    f32 place[3];
    f32 x = ACROSS;
    f32 y = DOWN;
    f32 away;

    weapon_place(place);
    place[1] -= WEAPON;
    place[0] += AHEAD * Angle_Sin16(player->rot[1]);
    place[2] += AHEAD * Angle_Cos16(player->rot[1]);
    in_picture(place, &x, &y, &away);
    x = x < 0.0f ? 0.0f : x > 2 * ACROSS ? 2 * ACROSS : x;
    y = y < 0.0f ? 0.0f : y > 2 * DOWN ? 2 * DOWN : y;
    return (s32)x << 16 | (s32)y;
}

static s32 turn_to_place(DrawObjFull *player, const f32 *from) {
    f32 across = aim.to[0] - from[0];
    f32 along = aim.to[2] - from[2];
    f32 flat = flSqrt(across * across + along * along);
    s32 turn;

    aim.height = 0;
    if (flat < TOO_NEAR) {
        return 0;
    }
    turn = (s16)(Geom_HeadingTo(player->pos, aim.to) - player->rot[1]);
    player->rot[1] += turn > TURN ? TURN : turn < -TURN ? -TURN : turn;
    if (aim.on_enemy) {                             /* a place on the floor only gives the direction */
        aim.height = aim.to[1] - from[1] > STEEP * flat ? 1 : aim.to[1] - from[1] < -STEEP * flat ? -1 : 0;
    }
    return aim.height;
}

/* Turns the character towards the pointer. Answers how high the weapon is to be held: 1, 0 or -1. */
s32 port_aim_at(s32 x, s32 y) {
    f32 from[3];

    weapon_place(from);
    find_place(x, y, from);
    return turn_to_place(&gPlayers[gGame.playerNo], from);
}

s32 aim_at_place(const f32 *place, s32 on_enemy) {
    f32 from[3];
    s32 i;

    weapon_place(from);
    for (i = 0; i < 3; i++) {
        aim.to[i] = place[i];
    }
    aim.on_enemy = on_enemy;
    return turn_to_place(&gPlayers[gGame.playerNo], from);
}

static void box(s32 x0, s32 y0, s32 x1, s32 y1, u32 colour) {
    Rect2D r;

    r.x0 = x0;
    r.y0 = y0;
    r.x1 = x1;
    r.y1 = y1;
    r.color = colour;
    Sprite2D_DrawRectScreen(&r);
}

void draw_crosshair(s32 x, s32 y, s32 on_enemy, s32 is_dot) {
    enum { ARM = 9, GAP = 3 };
    u32 colour = on_enemy ? ORANGE : WHITE;
    s32 edge;

    for (edge = 1; edge >= 0; edge--) {                         /* first a dark edge, for a bright room */
        u32 c = edge ? SHADE : colour;

        if (is_dot) {
            box(x - 1 - edge, y - 1 - edge, x + 1 + edge, y + 1 + edge, c);
            continue;
        }
        box(x - ARM - edge, y - 1 - edge, x - GAP + edge, y + 1 + edge, c);
        box(x + GAP - edge, y - 1 - edge, x + ARM + edge, y + 1 + edge, c);
        box(x - 1 - edge, y - ARM - edge, x + 1 + edge, y - GAP + edge, c);
        box(x - 1 - edge, y + GAP - edge, x + 1 + edge, y + ARM + edge, c);
    }
}

void port_draw_aim(s32 x, s32 y, s32 marks) {
    shown.x = x;
    shown.y = y;
    shown.marks = marks;
}

/* All that the game draws of the room and over it, and then the marks. */
void DrawCb_RunFrame(void) {
    u32 before;

    game_DrawCb_RunFrame();
    show_comforts();
    if (view_draws() && !photo_is_on() && view_shows_crosshair() && view_setting(VIEW_CROSSHAIR)) {
        shown.x = ACROSS;
        shown.y = DOWN;
        shown.marks = MARK_OF_VIEW;
    }
    if (shown.marks == 0) {
        return;
    }
    before = flSystemRenderOperation;
    flSetRenderState(RS_BLEND_OP, RF_BLEND_OP_ADD);
    flSetRenderState(RS_ZWRITE, 0);
    if (shown.marks & MARK_LASER) {
        flSetRenderState(RS_BLEND, RS_FACTOR_SRC_ALPHA | RS_BLEND_DST(RS_FACTOR_ONE));      /* light is added */
        flSetRenderState(RS_ZTEST, RS_CMP_LEQUAL);
        draw_laser(aim.height);
    }
    flSetRenderState(RS_BLEND, RS_BLEND_ALPHA);
    flSetRenderState(RS_ZTEST, RS_CMP_ALWAYS);
    if (shown.marks == MARK_OF_VIEW) {
        draw_crosshair(ACROSS, DOWN, view_aim_is_on_enemy(), view_setting(VIEW_CROSSHAIR) == 2);
    }
    if (shown.marks & MARK_CROSS) {
        draw_crosshair(shown.x, shown.y, aim.on_enemy, 0);
    }
    /* What is drawn next goes by these */
    flSetRenderState(RS_BLEND_OP, before & RF_BLEND_OP_MASK);
    flSetRenderState(RS_BLEND, before & RF_BLEND_MASK);
    flSetRenderState(RS_ZTEST, (before & RF_ZTEST_MASK) >> ZTEST_AT);
    flSetRenderState(RS_ZWRITE, (before & RF_ZWRITE) != 0);
    shown.marks = 0;
}
