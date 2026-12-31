/* CUSTOM: what enemies do to people, the infection, healing, going down, and the partners. Each player's own program settles that for its own character,
   and online tells the others how he is. */
#include "game.h"
#include "gamedecl.h"
#include "item.h"
#include "object.h"
#include "enums/actor_type.h"
#include "port/play/cheats.h"
#include "port/play/rules.h"

enum { MOST_DAMAGE = 0x7FFF, MOST_VIRUS = 0xFFFF, ADDS = 0, TAKES_HEALTH = 0, CARRIED_OVER = 0 };

s8 game_Char_ChangeHealthIfOurs(DrawObjFull *o, s32 delta, s32 mode);
void game_Char_TakePendingHit(DrawObjFull *o);
void game_Char_TakeHitByKind(DrawObjFull *o, u8 kind);
s32 game_Player_UpdateVirus(DrawObjFull *o);
s32 game_adjust_virus_gauge_with_gates(DrawObjFull *o, u16 amount, s8 mode);
s32 game_Item_ApplyHealthEffects(ItemSlot *it, DrawObjFull *user);
void game_initialize_or_restore_actor_slot_models(DrawObjFull *obj, u8 kind);
s32 Player_SetHealthClass(DrawObjFull *obj);

static s32 at_most(s32 number, s32 most) {
    return number < most ? number : most;
}

/* ---- What enemies do ------------------------------------------------------------------------------------------------------------------------- */

static s32 being_bitten;                /* the hurt of a bite or a grip goes its own way through Char_TakeHitByKind */

static s32 is_from_enemy(const DrawObjFull *o) {
    return o->hitterType == ACTOR_TYPE_ENEMY || (o->hitterType > ACTOR_TYPE_ENEMY && o->hitterOwnerType == ACTOR_TYPE_ENEMY);
}

void Char_TakePendingHit(DrawObjFull *o) {
    s32 strength = rule_now(RULE_ENEMY_DAMAGE);

    if (strength != NORMAL && o->hitPending && o->damage > 0 && is_from_enemy(o)) {
        o->damage = at_most(part_of(o->damage, strength), MOST_DAMAGE);
    }
    game_Char_TakePendingHit(o);
}

void Char_TakeHitByKind(DrawObjFull *o, u8 kind) {
    being_bitten = 1;
    game_Char_TakeHitByKind(o, kind);
    being_bitten = 0;
}

s8 Char_ChangeHealthIfOurs(DrawObjFull *o, s32 delta, s32 mode) {
    s32 strength = rule_now(RULE_ENEMY_DAMAGE);

    if (mode == TAKES_HEALTH && delta > 0 && cheat_protects(o)) {
        return 0;
    }
    if (strength != NORMAL && being_bitten && mode == TAKES_HEALTH && delta > 0) {
        delta = at_most(part_of(delta, strength), MOST_DAMAGE);
    }
    return game_Char_ChangeHealthIfOurs(o, delta, mode);
}

/* ---- The infection ---------------------------------------------------------------------------------------------------------------------------- */

/* What the time brings. It is little at once, so what a part of a point leaves over is kept for the next time. */
s32 Player_UpdateVirus(DrawObjFull *o) {
    static s32 left_over;               /* hundredths of a point */
    s32 speed = rule_now(RULE_INFECTION);
    s32 before = o->virus;
    s32 answer = game_Player_UpdateVirus(o);
    s32 rise = o->virus - before;

    if (rise > 0 && cheat_on(CHEAT_NO_VIRUS)) {
        o->virus = 0;
        return answer;
    }
    if (speed != NORMAL && answer == 0 && rise > 0) {
        left_over += rise * speed;
        o->virus = before + left_over / 100;
        left_over %= 100;
    }
    return answer;
}

/* What a hit or a bite brings */
s32 adjust_virus_gauge_with_gates(DrawObjFull *o, u16 amount, s8 mode) {
    s32 speed = rule_now(RULE_INFECTION);

    if (mode == ADDS && (cheat_on(CHEAT_NO_VIRUS) || cheat_protects(o))) {
        return 0;
    }
    if (speed != NORMAL && mode == ADDS) {
        amount = at_most(part_of(amount, speed), MOST_VIRUS);
    }
    return game_adjust_virus_gauge_with_gates(o, amount, mode);
}

/* ---- Healing ------------------------------------------------------------------------------------------------------------------------------------ */

/* The game fills up to the full health and forgets the rest, so for this once it is told that there is room for all. */
s32 Item_ApplyHealthEffects(ItemSlot *it, DrawObjFull *user) {
    s32 strength = rule_now(RULE_HEALING);
    s32 before;
    s32 most;
    s32 answer;

    if (strength == NORMAL || user == NULL || user->hp >= user->maxHp) {
        return game_Item_ApplyHealthEffects(it, user);
    }
    before = user->hp;
    most = user->maxHp;
    user->maxHp = MOST_DAMAGE;
    answer = game_Item_ApplyHealthEffects(it, user);
    user->maxHp = most;
    if (user->hp > before) {
        user->hp = at_most(before + part_of(user->hp - before, strength), most);
        Player_SetHealthClass(user);
    }
    return answer;
}

/* ---- Going down, and bleeding ------------------------------------------------------------------------------------------------------------------- */

#ifdef VERSION_F2
enum { LIES_DYING = 0x8, IS_LOST = 0x40, BLEEDS = 2, MOVES = 1, USES = 2 };              /* Character.status, .act[0] */
#else
enum { LIES_DYING = 0x18, IS_LOST = 0x100, BLEEDS = 2, MOVES = 1, USES = 2 };
#endif
void game_Char_CheckDeath(DrawObjFull *o);
void game_Char_UpdateBleedPoison(DrawObjFull *o);
s32 is_session_offline(void);
s32 is_locally_controlled_actor(DrawObjFull *o);

/* Without health a character falls and lies there, and a partner can still help it up. With One Life the game is told that this time is over. */
void Char_CheckDeath(DrawObjFull *o) {
    s32 is_ours = is_session_offline() == 1 || is_locally_controlled_actor(o) == 1;

    if (is_ours && o->hp == 0 && gGame.msgPlaying == 0 && (o->act[0] == MOVES || o->act[0] == USES)) {
        if (rule_now(RULE_ONE_LIFE) && (o->status & LIES_DYING)) {
            o->status = (o->status & ~LIES_DYING) | IS_LOST;
        }
        if (rule_now(RULE_BLEED_OUT) != NORMAL && o->deathWait > 1) {
            o->deathWait--;                             /* the game takes another one */
        }
    }
    game_Char_CheckDeath(o);
}

void Char_UpdateBleedPoison(DrawObjFull *o) {
    game_Char_UpdateBleedPoison(o);
    if (rule_now(RULE_BLEED_OUT) != NORMAL && (o->status & BLEEDS) && o->bleedHurtWait > 1) {
        o->bleedHurtWait--;
    }
}

/* ---- Partners ------------------------------------------------------------------------------------------------------------------------------------ */

/* A character is set up when its model is loaded, and again for a scene. Whoever is there already only goes back to a place; then the full health is not
   written, which shows here. */
void initialize_or_restore_actor_slot_models(DrawObjFull *obj, u8 kind) {
    s32 health = rule_now(RULE_PARTNER_HEALTH);
    s32 before = obj->maxHp;

    if (health == NORMAL || !obj->isNpc) {
        game_initialize_or_restore_actor_slot_models(obj, kind);
        return;
    }
    obj->maxHp = 0;
    game_initialize_or_restore_actor_slot_models(obj, kind);
    if (obj->maxHp == 0) {
        obj->maxHp = before;
        return;
    }
    obj->maxHp = at_most(part_of(obj->maxHp, health), MOST_DAMAGE);
    if (D_002F88D0[CARRIED_OVER] == 0 || obj->hp > obj->maxHp) {
        obj->hp = obj->maxHp;
    }
    Player_SetHealthClass(obj);
}

enum { GOAL_NONE, GOAL_BRINGS_ITEM = 12 };
void game_Partner_SetGoal(DrawObjFull *obj, u16 goal);

void Partner_SetGoal(DrawObjFull *obj, u16 goal) {
    if (goal == GOAL_BRINGS_ITEM && rule_now(RULE_PARTNERS) == PARTNERS_KEEP_THEIR_OWN) {
        goal = GOAL_NONE;
    }
    game_Partner_SetGoal(obj, goal);
}
