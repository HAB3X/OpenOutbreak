/* Auto Aim: while the weapon is up the character turns to the nearest enemy in sight and keeps to it. The key for aiming, let go and pressed again,
   takes the next one. With the player's own camera the middle of the picture is drawn there gently, and the mouse can still pull it away. */
#include "options.h"
#include "object.h"
#include "enemy.h"
#include "game.h"
#include "gamedecl.h"
#include "port/play/aim_view.h"
#include "port/play/play.h"
#include "port/play/view.h"

extern DrawObjFull gPlayers[];
extern Enemy gEnemyPool[ENEMIES];
f32 flSqrt(f32 v);
void port_draw_aim(s32 x, s32 y, s32 marks);

enum { NOBODY = -1, NO_TARGET = 2, ACTION_AIM = 2, STEP_READY = 1 };      /* DrawObjFull.act: up to STEP_READY the weapon is raised or held */
static const f32 CHEST = 110.0f, FAR = 3000.0f, GENTLY = 0.18f;
static s32 target = NOBODY;

static f32 distance_to(const Enemy *enemy) {
    const f32 *from = gPlayers[gGame.playerNo].pos;
    f32 x = enemy->pos[0] - from[0], y = enemy->pos[1] - from[1], z = enemy->pos[2] - from[2];

    return flSqrt(x * x + y * y + z * z);
}

static s32 can_be_target(s32 i) {
    const Enemy *enemy = &gEnemyPool[i];

    return enemy->active && enemy->visible && enemy->hp > 0 && enemy->room == gPlayers[gGame.playerNo].room && distance_to(enemy) < FAR && can_be_hit(enemy);
}

/* The nearest one that is farther than `after`, but for `other` */
static s32 nearest(f32 after, s32 other) {
    s32 found = NOBODY, i;
    f32 least = FAR;

    for (i = 0; i < ENEMIES; i++) {
        if (i != other && can_be_target(i) && distance_to(&gEnemyPool[i]) >= after && distance_to(&gEnemyPool[i]) < least) {
            least = distance_to(&gEnemyPool[i]);
            found = i;
        }
    }
    return found;
}

static void take_next(void) {
    s32 next = target != NOBODY ? nearest(distance_to(&gEnemyPool[target]), target) : NOBODY;

    if (next == NOBODY) {
        next = nearest(0.0f, target);                       /* after the farthest the nearest again */
    }
    target = next != NOBODY ? next : target;
}

/* Once a step while the key for aiming is held; `next`: it was just pressed again. Answers how high the weapon is to be held, 1, 0 or -1, or NO_TARGET. */
s32 port_auto_aim(s32 next, s32 marks) {
    DrawObjFull *player = &gPlayers[gGame.playerNo];
    f32 place[3];
    f32 x, y, away;

    if (next) {
        take_next();
    }
    if (target == NOBODY || !can_be_target(target)) {
        target = nearest(0.0f, NOBODY);
    }
    if (target == NOBODY) {
        return NO_TARGET;
    }
    if (player->act[0] != ACTION_AIM || player->act[1] > STEP_READY) {
        return 0;                                           /* a shot goes on */
    }
    place[0] = gEnemyPool[target].pos[0];
    place[1] = gEnemyPool[target].pos[1] + CHEST;
    place[2] = gEnemyPool[target].pos[2];
    if (view_counts()) {
        view_leans_to(place, GENTLY);
        return 0;
    }
    if (in_picture(place, &x, &y, &away)) {
        port_draw_aim(x, y, marks);
    }
    return aim_at_place(place, 1);
}
