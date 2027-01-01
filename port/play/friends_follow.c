/* CHEATS: friends go with the player from room to room. The game lets go of every enemy as a room is left, so those who were with him are kept in mind. They
   come in where he came in, one after the other, once he has gone on from there, and walk after him. */
#include "enemy.h"
#include "game.h"
#include "object.h"
#include "options.h"
#include "thing.h"
#include "port/play/cheats.h"
#include "port/play/cheat_sides.h"
#include "port/play/foreign_enemies.h"

#define OUT_OF_THE_DOOR 130.0f          /* how far he has to be from it */
enum { SECOND = 30, COMES_AFTER = SECOND / 2, BETWEEN = SECOND / 2, SETTLES = SECOND / 2, REMEMBERED = 2 * SECOND, MOST_FRIENDS = 12, FIRST_LOOK = 1 };

typedef struct Friend { u8 kind, look; s16 health; } Friend;
extern DrawObjFull gPlayers[];
extern Thing *gEnemyList;
static struct {
    Friend all[MOST_FRIENDS];
    s32 count, to_come, waits, settles, room, played, fewer_for;
    f32 door[3];
    s32 heading;
} with_him;

/* The enemies of a room are gone a moment before the room is another one, so fewer than before are believed only after a while. */
static void count_friends(void) {
    Thing *t;
    s32 there = 0;

    for (t = gEnemyList; t != NULL; t = t->next) {
        there += t->active && t->hp > 0 && side_of_enemy(t) == SIDE_FRIEND;
    }
    if (there < with_him.count && there < MOST_FRIENDS && ++with_him.fewer_for < REMEMBERED) {
        return;
    }
    with_him.fewer_for = 0;
    with_him.count = 0;
    for (t = gEnemyList; t != NULL && with_him.count < MOST_FRIENDS; t = t->next) {
        if (t->active && t->hp > 0 && side_of_enemy(t) == SIDE_FRIEND) {
            with_him.all[with_him.count].kind = t->kind;
            with_him.all[with_him.count].look = t->def;
            with_him.all[with_him.count++].health = t->hp;
        }
    }
}

static void comes_in(const Friend *friend) {
    s32 made;
    Thing *t, *last = NULL;

    files_begin();
    made = make_enemy(friend->kind | (friend->look + FIRST_LOOK) << 8, with_him.door, with_him.heading, SIDE_FRIEND);
    files_end();
    for (t = gEnemyList; made && t != NULL; t = t->next) {
        last = t;                                       /* the newest is the last of the list */
    }
    if (last != NULL && last->hp > friend->health) {
        last->hp = friend->health;
    }
}

/* Once a step of play */
void friends_follow_step(void) {
    const DrawObjFull *player = &gPlayers[gGame.playerNo];

    if (gGame.playFrames < with_him.played) {                    /* another scenario */
        with_him.count = with_him.to_come = 0;
        with_him.room = gOptions.room;
    }
    with_him.played = gGame.playFrames;
    if (gGame.msgPlaying != 0 || player->hp <= 0) {
        return;
    }
    if (gOptions.room != with_him.room) {
        with_him.room = gOptions.room;
        with_him.to_come = with_him.count;
        with_him.settles = SETTLES;                              /* the room has changed a little before he stands in it */
        with_him.waits = COMES_AFTER;
    }
    if (with_him.settles > 0) {
        with_him.settles--;
        memcpy(with_him.door, player->pos, sizeof with_him.door);
        with_him.heading = player->rot[1];
        return;
    }
    if (with_him.to_come == 0) {
        count_friends();
        return;
    }
    if (with_him.waits > 0) {
        with_him.waits--;
    } else if (flvecCalcDistance(with_him.door, player->pos) > OUT_OF_THE_DOOR) {
        comes_in(&with_him.all[--with_him.to_come]);
        with_him.waits = BETWEEN;
    }
}
