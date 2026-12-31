/* CUSTOM: Hunted. One enemy comes after the player: a while after he has gone into a room it stands where he came in. It keeps the hurt it was given, and when it is
   beaten another one takes its place after some minutes. It is made as CHEATS makes one, which the players of a match would not see, so this is a rule for
   playing offline. */
#include "enemy.h"
#include "game.h"
#include "object.h"
#include "options.h"
#include "thing.h"
#include "enums/enemy_type.h"
#include "port/play/cheats.h"
#include "port/play/foreign_enemies.h"
#include "port/play/rules.h"

enum { SECOND = 30, BEHIND = 15 * SECOND, FAR_BEHIND = 40 * SECOND, REST = 180 * SECOND, ARRIVES = SECOND / 2, NOBODY = -1 };
#define OUT_OF_REACH 180.0f             /* it does not come in on top of him */

extern DrawObjFull gPlayers[];
extern EnemySet gEnemySets[];
extern Thing *gEnemyList;

static s32 room, arriving, waits, hunter, health;                 /* hunter: its row of the list while it is in the room; health 0: a fresh one comes */
static f32 door[3];

void hunted_begins(void) {
    room = hunter = NOBODY;
    waits = health = 0;
}

static s32 scenario_has(s32 kind) {
    s32 i;

    for (i = 0; i < gGame.enemySetCount && gEnemySets[i].type != kind; i++) {
    }
    return i < gGame.enemySetCount;
}

/* What hunts best among the kinds that this scenario has */
static s32 kind_of_hunter(void) {
    static const u8 kinds[] = {ENEMY_ALPHA_HUNTER, ENEMY_GAMMA_HUNTER, ENEMY_LICKER, ENEMY_DOG, ENEMY_ZOMBIE};
    s32 i;

    for (i = 0; i < sizeof(kinds); i++) {
        if (scenario_has(kinds[i])) {
            return kinds[i];
        }
    }
    return NOBODY;
}

static Thing *the_hunter(void) {
    Thing *t;

    for (t = gEnemyList; t != NULL && t->set != hunter; t = t->next) {
    }
    return hunter == NOBODY ? NULL : t;
}

static void go_into_room(void) {
    if (hunter != NOBODY) {
        waits = BEHIND;
    } else if (waits < FAR_BEHIND) {
        waits = FAR_BEHIND;                             /* longer when the last one was beaten not long ago */
    }
    room = gOptions.room;
    hunter = NOBODY;
    arriving = ARRIVES;
}

static void come_in(const DrawObjFull *player) {
    f32 across = player->pos[0] - door[0], along = player->pos[2] - door[2];
    s32 kind = kind_of_hunter();
    s32 made;
    Thing *t;

    if (across * across + along * along < OUT_OF_REACH * OUT_OF_REACH || kind == NOBODY) {
        return;
    }
    files_begin();
    made = make_enemy(kind, door, player->rot[1], SIDE_ENEMY);
    files_end();
    if (!made) {
        waits = BEHIND;                                 /* the room is full */
        return;
    }
    for (t = gEnemyList; t != NULL; t = t->next) {
        if (t->set >= gGame.enemySetCount && gEnemySets[t->set].pos[0] == (s32)door[0] && gEnemySets[t->set].pos[2] == (s32)door[2]) {
            hunter = t->set;
            if (health > 0) {
                t->hp = health;
            }
        }
    }
}

/* In the first steps of a scenario nobody has been put anywhere yet. */
static s32 is_in_place(const DrawObjFull *player) {
    return player->pos[0] != 0.0f || player->pos[2] != 0.0f;
}

/* Once a step of play */
void hunted_step(void) {
    const DrawObjFull *player = &gPlayers[gGame.playerNo];
    Thing *t;
    s32 i;

    if (!rule_now(RULE_HUNTED) || gGame.msgPlaying != 0 || player->hp <= 0 || !is_in_place(player)) {
        return;
    }
    if (gOptions.room != room) {
        go_into_room();
    }
    if (arriving > 0) {                                 /* the room has changed a little before he stands in it */
        arriving--;
        for (i = 0; i < 3; i++) {
            door[i] = player->pos[i];
        }
        return;
    }
    t = the_hunter();
    if (t != NULL) {
        health = t->hp;
        if (health <= 0) {
            hunter = NOBODY;
            waits = REST;
            health = 0;
        }
    } else if (hunter == NOBODY && (waits == 0 || --waits == 0)) {
        come_in(player);
    }
}
