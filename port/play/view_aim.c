/* Aiming with the player's own camera: the character turns to what lies in the middle of the picture, and the barrel is held as high as it takes. The game
   itself moves the barrel evenly between high and low, and a shot leaves along it, so any height between the two is one that it knows. */
#include "options.h"
#include "object.h"
#include "enemy.h"
#include "camera.h"
#include "game.h"
#include "gamedecl.h"
#include "ctrl_bits.h"
#include "port/play/aim_view.h"
#include "port/play/play.h"
#include "port/play/view.h"

extern DrawObjFull gPlayers[];
s16 Geom_HeadingTo(const f32 *a, const f32 *b);
f32 flSqrt(f32 v);
f32 flArcTan2(f32 y, f32 x);
s32 port_is_aiming(void);

enum { ACTION_AIM = 2 };
enum { TURN = 0x1111, HIGHEST = 0x1FFF, MOST_CORRECTED = 0xE00, TOO_NEAR = 60 };       /* 24 degrees a step; 45; 20 */
static const f32 WEAPON = 140.0f, FAR = 3000.0f, HALF_TURN = 32768.0f, PI = 3.14159265f;
static const f32 LEARNS = 0.25f;                    /* of what the barrel is off by, in each step */

static struct { s32 aims, shows, on_enemy; f32 to[3]; f32 beside, above; s32 pitch; } aim;

s32 view_aims(void) { return aim.aims; }
s32 view_shows_crosshair(void) { return aim.shows; }
s32 view_aim_is_on_enemy(void) { return aim.on_enemy; }

static s32 pitch_to(const f32 *from, const f32 *to) {
    f32 x = to[0] - from[0];
    f32 z = to[2] - from[2];

    return (s32)(flArcTan2(to[1] - from[1], flSqrt(x * x + z * z)) / PI * HALF_TURN);
}

/* What the middle of the picture shows, looked for from beside the character on: nothing between it and the camera counts. */
static void find_middle(DrawObjFull *player, const f32 *eye, const f32 *way) {
    f32 from[3];
    f32 before = (player->pos[0] - eye[0]) * way[0] + (player->pos[1] + WEAPON - eye[1]) * way[1] + (player->pos[2] - eye[2]) * way[2];
    f32 far;
    s32 i;

    before = before > 0.0f ? before + TOO_NEAR : TOO_NEAR;
    for (i = 0; i < 3; i++) {
        from[i] = eye[i] + way[i] * before;
    }
    far = end_of_shot(player, from, way, &aim.on_enemy);
    for (i = 0; i < 3; i++) {
        aim.to[i] = from[i] + way[i] * far;
    }
}

/* Once a step, before the game takes it. `eye` and `way` are the camera's. */
void view_aim_step(DrawObjFull *player, const f32 *eye, const f32 *way) {
    f32 muzzle[3], barrel[3], along[3], from[3];
    s32 turn, i;

    aim.aims = port_is_aiming() && view_counts();
    /* It stays through a shot, until the weapon goes down. */
    aim.shows = aim.aims ? gun_line(player, muzzle, barrel) : aim.shows && player->act[0] == ACTION_AIM && view_counts();
    if (!aim.aims) {
        aim.beside = aim.above = 0.0f;
        return;
    }
    find_middle(player, eye, way);
    from[0] = player->pos[0];
    from[1] = player->pos[1] + WEAPON;
    from[2] = player->pos[2];
    /* The hands hold the barrel a little beside the way the character faces, each weapon otherwise: the difference is seen and made good. */
    if (gun_line(player, muzzle, barrel)) {
        f32 origin[3] = {0.0f, 0.0f, 0.0f};
        s32 off_beside, off_above;

        for (i = 0; i < 3; i++) {
            along[i] = aim.to[i] - muzzle[i];
        }
        off_beside = (s16)(Geom_HeadingTo(origin, along) - Geom_HeadingTo(origin, barrel));
        off_above = pitch_to(origin, along) - pitch_to(origin, barrel);
        if (off_beside < MOST_CORRECTED && off_beside > -MOST_CORRECTED && off_above < MOST_CORRECTED && off_above > -MOST_CORRECTED) {
            aim.beside += off_beside * LEARNS;
            aim.above += off_above * LEARNS;
        }
        aim.beside = aim.beside > MOST_CORRECTED ? MOST_CORRECTED : aim.beside < -MOST_CORRECTED ? -MOST_CORRECTED : aim.beside;
        aim.above = aim.above > MOST_CORRECTED ? MOST_CORRECTED : aim.above < -MOST_CORRECTED ? -MOST_CORRECTED : aim.above;
    }
    turn = (s16)(Geom_HeadingTo(player->pos, aim.to) + (s32)aim.beside - player->rot[1]);
    player->rot[1] += turn > TURN ? TURN : turn < -TURN ? -TURN : turn;
    aim.pitch = pitch_to(from, aim.to) + (s32)aim.above;
    aim.pitch = aim.pitch > HIGHEST ? HIGHEST : aim.pitch < -HIGHEST ? -HIGHEST : aim.pitch;
}

void game_Player_UpdateGunElevation(DrawObjFull *player, s32 smooth);
void Player_UpdateGunElevation(DrawObjFull *player, s32 smooth) {
    if (!aim.aims || player != &gPlayers[gGame.playerNo] || player->isNpc) {
        game_Player_UpdateGunElevation(player, smooth);
        return;
    }
    player->aimPitch = aim.pitch;
}
