/* CUSTOM: the enemies' health, number, speed and sight. Online every player's program does the same with the same numbers, as it does with the list of
   enemies itself. */
#include "enemy.h"
#include "game.h"
#include "object.h"
#include "thing.h"
#include "enums/actor_type.h"
#include "port/play/cheats.h"
#include "port/play/rules.h"

enum { CANNOT_BE_KILLED = 0x7FFF, MOST_HEALTH = 0x7FFE, ALL_SETS = 256 };
enum { ZOMBIE = 1, IS_GONE = 1, NEVER_CALLED = 255 };   /* EnemySet.type, .dead, and a group that no scenario switches on */
enum { COMES_IN = 5 };                                  /* act[0]: through a window, out of the ground */

extern EnemySet gEnemySets[];

void game_Placement_LoadEnemyList(void);
void game_Char_RotatedDisplacement(DrawObjFull *o);
s8 game_Enemy_Notices(Thing *t, void *p, s32 range, s32 b, f32 far);

s32 part_of(s32 number, s32 percent) {
    s32 part = (number * percent + 50) / 100;

    return number > 0 && percent > 0 && part < 1 ? 1 : part;
}

/* A zombie like any other: no script moves it, it follows nobody from room to room, and it can be killed. One that waits hidden is one of them too. */
s32 is_plain_enemy(const EnemySet *set) {
    return set->type == ZOMBIE && set->hp > 0 && set->hp != CANNOT_BE_KILLED && set->always == 0 && set->scripted == 0;
}

/* Spread evenly over the whole scenario: of 50 percent every second one is there. One that is left out counts as beaten wherever the game asks. */
static void leave_out(s32 percent) {
    s32 share = 0;
    s32 i;

    for (i = 0; i < ALL_SETS; i++) {
        EnemySet *set = &gEnemySets[i];

        if (!is_plain_enemy(set)) {
            continue;
        }
        share += percent;
        if (share >= NORMAL) {
            share -= NORMAL;
        } else {
            set->flag = NEVER_CALLED;
            set->dead = IS_GONE;
            set->hp = -1;
        }
    }
}

/* The scenario's list of enemies, read once when it begins. Their health and how each is doing is kept there while nobody is in their room. */
void Placement_LoadEnemyList(void) {
    s32 health = rule_now(RULE_ENEMY_HEALTH);
    s32 i;

    game_Placement_LoadEnemyList();
    shuffle_enemies();
    if (rule_now(RULE_ENEMIES) < NORMAL) {
        leave_out(rule_now(RULE_ENEMIES));
    } else if (rule_now(RULE_ENEMIES) > NORMAL) {
        add_enemies(rule_now(RULE_ENEMIES));
    }
    if (health == NORMAL) {
        return;
    }
    for (i = 0; i < ALL_SETS; i++) {
        EnemySet *set = &gEnemySets[i];

        if (set->hp > 1 && set->hp != CANNOT_BE_KILLED) {              /* 1: whatever hits it kills it */
            s32 changed = part_of(set->hp, health);

            set->hp = set->maxHp = changed < MOST_HEALTH ? changed : MOST_HEALTH;
        }
    }
}

/* ---- Their return ------------------------------------------------------------------------------------------------------------------------------------------ */

enum { TIMER_OFF = 0xFF, LONGEST_WAIT = 0xFE };
extern u8 gEnemySetTimer[];             /* of each row, in steps of five seconds: when it gets up again or comes back */
extern Thing *gEnemyList;
void game_Enemy_StartSetTimerByDifficulty(Thing *t, u8 kind);

void Enemy_StartSetTimerByDifficulty(Thing *t, u8 kind) {
    s32 wait = rule_now(RULE_ENEMIES_RETURN);

    game_Enemy_StartSetTimerByDifficulty(t, kind);
    if (wait > 0 && wait != NORMAL && gEnemySetTimer[t->set] != TIMER_OFF) {
        gEnemySetTimer[t->set] = part_of(gEnemySetTimer[t->set], wait);
    }
}

/* Never: the time of those that are beaten does not pass. Others also wait by these timers, to come out of hiding. */
void hold_beaten_enemies(void) {
    Thing *t;
    s32 i;

    if (rule_now(RULE_ENEMIES_RETURN) != 0) {
        return;
    }
    for (t = gEnemyList; t != NULL; t = t->next) {
        if (t->hp <= 0 && gEnemySetTimer[t->set] != TIMER_OFF) {
            gEnemySetTimer[t->set] = LONGEST_WAIT;
        }
    }
    for (i = 0; i < gGame.enemySetCount; i++) {
        if ((gEnemySets[i].dead & IS_GONE) && gEnemySetTimer[i] != TIMER_OFF) {
            gEnemySetTimer[i] = LONGEST_WAIT;
        }
    }
}

/* ---- Speed and sight ----------------------------------------------------------------------------------------------------------------------------------------- */

/* An enemy goes as far as its motion takes it, so its ground is made longer or shorter; how high it jumps stays. */
void Char_RotatedDisplacement(DrawObjFull *o) {
    s32 speed = rule_now(RULE_ENEMY_SPEED);
    f32 scale = o->moveScale;
    f32 height = o->pos[1];

    if (speed == NORMAL || o->type != ACTOR_TYPE_ENEMY || o->act[0] == COMES_IN || gGame.msgPlaying != 0) {
        game_Char_RotatedDisplacement(o);
        return;
    }
    o->moveScale = scale * speed / 100.0f;
    game_Char_RotatedDisplacement(o);
    o->moveScale = scale;
    o->pos[1] = height + (o->pos[1] - height) * 100.0f / speed;
}

s8 Enemy_Notices(Thing *t, void *p, s32 range, s32 b, f32 far) {
    s32 sight = rule_now(RULE_ENEMY_SIGHT);

    if (((DrawObjFull *)p)->type == ACTOR_TYPE_PLAYER && ((DrawObjFull *)p)->kind == gGame.playerNo && cheat_on(CHEAT_INVISIBLE) && !foe_stands_in()) {
        return 0;
    }
    return game_Enemy_Notices(t, p, range, b, sight == NORMAL ? far : far * sight / 100.0f);
}
