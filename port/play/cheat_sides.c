/* CHEATS: an enemy that fights for the player, and one that minds nobody. Each kind has its own code for choosing somebody and going for him, and all of it asks
   for players and the scenario's people. So while such an enemy takes its step there is nobody in the room, or, for a friend, one alone: another enemy, who
   stands in the player's place. Its blows then count for enemies only. */
#include "game.h"
#include "gamedecl.h"
#include "object.h"
#include "npc.h"
#include "relation.h"
#include "thing.h"
#include "vu0.h"
#include "hit_sweep_types.h"
#include "enums/actor_type.h"
#include "port/play/cheat_sides.h"
#include "port/play/cheats.h"

enum { BODIES = 50, PLAYERS = 8, PEOPLE = 10, CHOICES = 4, CANNOT_BE_KILLED = 0x7FFF, MOST_INTEREST = 0x1FFF };
enum { PLACED_BY_ITSELF = 4, NOT_SEEN_BY_PARTNERS = 0x100, HARD = 2, WHOLE = 0x4000, HELD_THING = 9, ACTION_IS_HELD = 5 };
#define OUT_OF_REACH 99999.0f
#define LEFT_BEHIND 330.0f              /* a friend sets off after the player, and has caught up */
#define CAUGHT_UP 210.0f

typedef struct Blow {
    struct Blow *next;
    u8 unk4[4];
    HitTarget *owner;
} Blow;

extern DrawObjFull gPlayers[];
extern Npc gNpcPool[];
extern Thing *gEnemyList;
extern Blow *gAttackList;
static u8 side_of[BODIES], is_aside[BODIES], comes_along[BODIES], attacks_friend[BODIES], stands_in;
s16 Geom_HeadingTo(const f32 *from, const f32 *to);
void Char_UpdateMatrix(DrawObjFull *o);
void Character_TurnSphereCentre(DrawObjFull *o);
void Enemy_ForgetTargets(Thing *t);
void game_Attacks_UpdateInProgress(void);

/* Those from a cheat have a row behind the scenario's own (cheat_enemies.c). */
Side side_of_enemy(const Thing *t) { return is_from_cheat(t) ? side_of[t->index] : SIDE_ENEMY; }

void enemy_takes_side(Thing *t, Side side) {
    side_of[t->index] = side;
    if (side != SIDE_ENEMY) {
        t->enemyFlags |= NOT_SEEN_BY_PARTNERS;
    } else {
        t->enemyFlags &= ~NOT_SEEN_BY_PARTNERS;
    }
}

/* The nearest living enemy of this side in the room, and how far it is */
static Thing *nearest_of(Side side, const Thing *t, f32 *least) {
    Thing *foe, *best = NULL;

    *least = OUT_OF_REACH;

    for (foe = gEnemyList; foe != NULL; foe = foe->next) {
        f32 far;

        if (foe->active && foe->visible && foe->hp > 0 && foe->hp != CANNOT_BE_KILLED && foe->room == t->room && side_of_enemy(foe) == side &&
            (far = flvecCalcDistance(t->pos, foe->pos)) < *least) {
            *least = far;
            best = foe;
        }
    }
    return best;
}

static Thing *nearest_foe(Thing *t) {
    f32 far;

    return nearest_of(SIDE_ENEMY, t, &far);
}

/* A friend whom this enemy goes for: one nearer than every person. It keeps to him until somebody is clearly nearer, and nobody is let go of half-way through a
   grab. NULL: it goes for people, as ever. */
static Thing *friend_to_attack(Thing *t) {
    static const f32 SEES = 1200.0f, KEEPS_TO_HIM = 1.5f, IN_ITS_GRIP = 200.0f;
    f32 far, people = OUT_OF_REACH;
    Thing *friend = nearest_of(SIDE_FRIEND, t, &far);
    s32 i;

    if (friend == NULL || t->hp <= 0 || t->hp == CANNOT_BE_KILLED || far > SEES) {
        return NULL;
    }
    for (i = 0; i < PLAYERS; i++) {
        const DrawObjFull *person = &gPlayers[i];

        if (person->active && person->hp > 0 && person->room == t->room) {
            f32 away = flvecCalcDistance(t->pos, person->pos);

            if (person->act[0] == ACTION_IS_HELD && away < IN_ITS_GRIP) {
                return NULL;
            }
            people = away < people ? away : people;
        }
    }
    return far < people * (attacks_friend[t->index] ? KEEPS_TO_HIM : 1.0f) ? friend : NULL;
}

/* The foe in the player's place among the players, which every kind of enemy knows how to go for. Only where he is and how he is: the body stays the player's,
   as no other has the bones that the enemies' code asks for. */
static void stand_in(Thing *t, Thing *foe) {
    s32 place = gGame.playerNo;
    DrawObjFull *person = &gPlayers[place];
    Relation *between = &gPlayerRelations[place][t->index];
    s32 i;

    person->active = 1;
    person->visible = 1;
    person->room = foe->room;
    person->status = 0;
    person->motionKind = 0;
    person->damage = 0;
    person->hitPending = 0;
    person->noHitTimer = 0;
    person->hp = person->maxHp = WHOLE;
    for (i = 0; i < 3; i++) {
        person->pos[i] = foe->pos[i];
        person->prevPos[i] = foe->prevPos[i];
        person->rot[i] = foe->rot[i];
    }
    between->dist = flvecCalcDistance(t->pos, foe->pos);
    between->angle = Geom_HeadingTo(foe->pos, t->pos);
    between->hidden = between->unk7 = 0;
    for (i = 0; i < CHOICES; i++) {
        t->unkBB6[i] = place;                           /* the order in which it looks at the players */
    }
    t->interest[0][place] = MOST_INTEREST;
    t->targetChoice = 0;
    t->targetIsNpc = 0;
    t->targetIndex = place;
    t->target = (void *)person;
}

/* What a grab or a bite did, which is no blow of its own and changes the person's health at once */
static void hand_on(Thing *t, Thing *foe) {
    DrawObjFull *person = &gPlayers[gGame.playerNo], *hurt = (DrawObjFull *)foe;
    s32 damage = WHOLE - person->hp + person->damage;

    if (damage > 0) {
        hurt->damage = damage;
        hurt->hitterType = ACTOR_TYPE_ENEMY;
        hurt->hitterIndex = t->index;
        hurt->hitStrength = HARD;
        hurt->hitPending = 1;
    }
}

s32 foe_stands_in(void) { return stands_in; }

/* With no foe about a friend goes after the player as it would after a foe, but stops before it could reach him. */
static s32 goes_after_player(Thing *t) {
    const DrawObjFull *player = &gPlayers[gGame.playerNo];
    f32 far = flvecCalcDistance(t->pos, player->pos);

    comes_along[t->index] = side_of_enemy(t) == SIDE_FRIEND && player->active && player->hp > 0 && player->room == t->room &&
                            far > (comes_along[t->index] ? CAUGHT_UP : LEFT_BEHIND);
    return comes_along[t->index];
}

static void step_on_side(Thing *t) {
    static DrawObjFull player;
    u8 players[PLAYERS], people[PEOPLE];
    Side side = side_of_enemy(t);
    Thing *foe = side == SIDE_FRIEND ? nearest_foe(t) : side == SIDE_ENEMY ? friend_to_attack(t) : NULL;
    s32 follows = foe == NULL && goes_after_player(t);
    s32 i;

    player = gPlayers[gGame.playerNo];
    for (i = 0; i < PLAYERS; i++) {
        players[i] = gPlayers[i].active;
        gPlayers[i].active = 0;
        gPlayerRelations[i][t->index].dist = OUT_OF_REACH;
        gPlayerRelations[i][t->index].hidden = 1;
    }
    for (i = 0; i < PEOPLE; i++) {
        people[i] = gNpcPool[i].active;
        gNpcPool[i].active = 0;
    }
    Enemy_ForgetTargets(t);
    t->targetIsNpc = 0;
    t->target = (void *)&gPlayers[gGame.playerNo];
    t->targetDist = OUT_OF_REACH;
    if (foe != NULL || follows) {
        stand_in(t, foe != NULL ? foe : (Thing *)&player);
    }
    stands_in = foe != NULL || follows;
    ((void (*)(Thing *))t->update)(t);
    stands_in = 0;
    if (foe != NULL) {
        hand_on(t, foe);
    }
    if (foe != NULL || follows) {
        gPlayers[gGame.playerNo] = player;
    }
    for (i = 0; i < PLAYERS; i++) {
        gPlayers[i].active = players[i];
    }
    for (i = 0; i < PEOPLE; i++) {
        gNpcPool[i].active = people[i];
    }
}

/* The game's loop over the enemies passes over those who are not on its side; they take their step after it, with what the loop does around each. */
void sides_step_aside(void) {
    Thing *t;

    for (t = gEnemyList; t != NULL; t = t->next) {      /* while all of them are still there to be seen */
        attacks_friend[t->index] = t->active && side_of_enemy(t) == SIDE_ENEMY && friend_to_attack(t) != NULL;
    }
    for (t = gEnemyList; t != NULL; t = t->next) {
        is_aside[t->index] = t->active && (side_of_enemy(t) != SIDE_ENEMY || attacks_friend[t->index]);
        if (is_aside[t->index]) {
            t->active = 0;
        }
    }
}

void sides_step(void) {
    Thing *t;

    for (t = gEnemyList; t != NULL; t = t->next) {
        if (is_aside[t->index]) {
            t->active = 1;
        }
    }
    for (t = gEnemyList; t != NULL; t = t->next) {
        if (is_aside[t->index]) {
            step_on_side(t);
            if (!(t->enemyFlags & PLACED_BY_ITSELF)) {
                Char_UpdateMatrix((DrawObjFull *)t);
            }
            if (t->unkC8B == 0) {
                t->unkC8B = 1;
                Character_TurnSphereCentre((DrawObjFull *)t);
            }
        }
    }
}

/* ---- Blows and shots under way ---------------------------------------------------------------------------------------------------------------------------------- */

/* Whom a blow is meant for. People: as in the original */
typedef enum Aim { AT_PEOPLE, AT_ENEMIES, AT_FRIENDS, AT_NOBODY } Aim;

static Aim aim_of(const Blow *blow) {
    HitTarget *owner = blow->owner;

    if (owner != NULL && owner->type != ACTOR_TYPE_ENEMY) {
        owner = owner->type == HELD_THING ? owner->holder : NULL;
    }
    if (owner == NULL || owner->type != ACTOR_TYPE_ENEMY) {
        return AT_PEOPLE;
    }
    switch (side_of_enemy((Thing *)owner)) {
    case SIDE_FRIEND:
        return AT_ENEMIES;
    case SIDE_ALONE:
        return AT_NOBODY;
    default:
        return attacks_friend[((Thing *)owner)->index] ? AT_FRIENDS : AT_PEOPLE;
    }
}

static s32 takes_it(const Thing *t, const HitTarget *by) {
    if (by != NULL && by->type == HELD_THING) {
        by = by->holder;
    }
    if (by == NULL || by->type != ACTOR_TYPE_ENEMY) {
        return side_of_enemy(t) != SIDE_FRIEND;                 /* a person's blow or shot */
    }
    return (side_of_enemy(t) == SIDE_FRIEND) != (side_of_enemy((const Thing *)by) == SIDE_FRIEND);
}

/* The game knows one sort of enemy, so a blow for enemies may hit one of its own side. It notes who hit whom, and such a hit is taken back. Friendly Fire would have
   a blow for enemies hit people too, so that rule rests while a friend, or an enemy who goes for one, strikes. */
void Attacks_UpdateInProgress(void) {
    static s32 damage[BODIES];
    static u8 was_hit[BODIES];
    u8 rules = gGame.unkC6;
    Blow *blow;
    Thing *t;

    for (blow = gAttackList; blow != NULL; blow = blow->next) {
        Aim aim = aim_of(blow);

        if (aim != AT_PEOPLE) {
            ((HitSweep *)blow)->targets = aim == AT_NOBODY ? 0 : HIT_TARGET_ENEMY;
            gGame.unkC6 &= ~RULE_HIT_PLAYERS;
        }
    }
    for (t = gEnemyList; t != NULL; t = t->next) {
        was_hit[t->index] = ((HitTarget *)t)->hitPending;
        damage[t->index] = ((HitTarget *)t)->damage;
    }
    game_Attacks_UpdateInProgress();
    gGame.unkC6 = rules;
    for (t = gEnemyList; t != NULL; t = t->next) {
        HitTarget *hurt = (HitTarget *)t;

        if (t->active && hurt->hitPending != was_hit[t->index] && !takes_it(t, hurt->hitBy)) {
            hurt->hitPending = was_hit[t->index];
            hurt->damage = damage[t->index];
        }
    }
}
