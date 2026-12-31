/* Partner AI, Smart: whom a partner fights, when it keeps away, and the shots that cannot wait. Whom comes first: what is on somebody, then what is after
   the player, then what is after the partner. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "enemy.h"
#include "item.h"
#include "relation.h"
#include "sgl.h"
#include "world_state.h"
#include "gamedecl.h"
#include "enums/enemy_type.h"
#include "port/play/smart_partners.h"

extern DrawObjFull gPlayers[];
extern WorldState gWorldState;
extern Enemy gEnemyPool[];
extern s16 gPartnerKeepRange[];                 /* the distance each character likes to keep, 200 to 500 */
void Partner_SetGoal(DrawObjFull *partner, u16 goal);
void Partner_SetAction(DrawObjFull *partner, u16 step);
u16 get_yaw_between_points(const f32 *from, const f32 *to);
s32 room_node_has_action_twelve(DrawObjFull *partner, s32 room, s32 variant, s32 place);

enum { ENEMIES_THERE = 50 };
enum { NOT_COUNTED = 0x100 | 0x200 };                           /* Enemy.enemyFlags: the game's partners pass over these too */
enum { FIGHT_PICKS_ATTACK = 2, FIGHT_ATTACKS = 3 };             /* thinkStep[0] of GOAL_FIGHT; before them it walks to a place by chance */
enum { NEVER_HIT = 0xFF, READY_TO_FIRE = 0x80 };                /* Enemy.noHitTimer; Character.motionKind */
enum { PRESS_FORWARD = 1, PRESS_BACK = 2, PRESS_LEFT = 4, PRESS_RIGHT = 8, PRESS_RUN = 0x10, PRESS_FIRE = 0x20, PRESS_READY = 0x400 };
enum { ON_TARGET = 0x0B00, SHOT_EVERY = 10, MOST_MISSES = 6, LEAVES_IT = 30 * 8, SAFE_PLACE_FOR = 90, TRIES_AWAY = 30, WAITS_FOR_FRIEND = 30, GIVES_UP_AWAY = 60 };

static const f32 AFTER_PLAYER = 900.0f, AFTER_PARTNER = 450.0f, NEAR_PLAYER = 900.0f, NEAR_PARTNER = 600.0f, GO_REACHES = 2000.0f;
static const f32 SHOOTS_FROM = 1300.0f, URGENT = 500.0f, COMES_CLOSE = 450.0f, SAFE = 600.0f, STAYS_WITHIN = 1100.0f, UNBEATABLE_NEAR = 900.0f, WORTH_A_WATCH = 1800.0f;

typedef struct {
    Enemy *enemy;
    f32 worth;
    s32 on_somebody;
} Threat;

static s32 is_threat(const Enemy *enemy, s32 room) { return enemy->active && enemy->hp > 0 && enemy->room == room && (enemy->enemyFlags & NOT_COUNTED) == 0; }

/* Thanatos and the shark only lose time; a shot at them is wasted. */
static s32 cannot_be_beaten(const Enemy *enemy) { return enemy->kind == ENEMY_THANATOS || enemy->kind == ENEMY_NEPTUNE; }

s32 enemies_about(const DrawObjFull *partner) {
    s32 i;

    for (i = 0; i < ENEMIES_THERE; i++) {
        if (is_threat(&gEnemyPool[i], partner->room) && ground_between(gEnemyPool[i].pos, partner->pos) < WORTH_A_WATCH) {
            return 1;
        }
    }
    return 0;
}

u32 item_flags(u8 item) { return item != 0 && gRoomItems[item].active && gRoomItems[item].type != 0xFF ? gItemInfo[gRoomItems[item].type].flags : 0; }

static s32 is_loaded_gun(u8 item, u32 kinds) {
    u32 flags = item_flags(item);

    return (flags & WEAPON) != 0 && (flags & kinds) != 0 && gRoomItems[item].count > 0;
}

/* Another loaded gun of these kinds that the partner carries */
static u8 other_gun(const DrawObjFull *partner, u32 kinds) {
    s32 i;

    for (i = 0; i < CARRIED; i++) {
        if (partner->items[i] != partner->handItem && is_loaded_gun(partner->items[i], kinds)) {
            return partner->items[i];
        }
    }
    return 0;
}

s32 has_loaded_gun(const DrawObjFull *partner) { return is_loaded_gun(partner->handItem, GUNS) || other_gun(partner, GUNS) != 0; }

static s32 may_cut_now(const DrawObjFull *partner, const Mind *mind) {
    return partner->goal <= GOAL_FIGHT && partner->act[0] == ACTION_FREE && mind->clock - mind->cut_at >= CUT_AGAIN_AFTER;
}

static void take_in_hand(DrawObjFull *partner, Mind *mind, u8 item) {
    mind->cut_at = mind->clock;
    partner->wantItem = item;
    Partner_SetAction(partner, 0);
    Partner_SetGoal(partner, GOAL_CHANGE_WEAPON);
}

/* It holds, or is about to hold, somebody of the group. */
static s32 is_on_somebody(const Enemy *enemy, const DrawObjFull *partner) {
    s32 i;

    for (i = 0; i < PEOPLE; i++) {
        const DrawObjFull *who = &gPlayers[i];

        if (who != partner && who->active && who->room == enemy->room && (i == 0 || who->act[0] == ACTION_IS_HELD) &&
            ground_between(who->pos, enemy->pos) < ON_SOMEBODY) {
            return 1;
        }
    }
    return 0;
}

/* What it is worth to fight this one now; 0: leave it alone. */
static f32 worth_of(const Enemy *enemy, const DrawObjFull *partner, s32 order, s32 on_somebody) {
    const DrawObjFull *player = &gPlayers[0];
    f32 to_partner = ground_between(enemy->pos, partner->pos), to_player = player->room == partner->room ? ground_between(enemy->pos, player->pos) : 100000.0f;
    f32 reach = order == ORDER_HELP ? AFTER_PLAYER * 1.5f : AFTER_PLAYER;

    if (on_somebody) {
        return 4000.0f - (to_player < to_partner ? to_player : to_partner);
    }
    if (cannot_be_beaten(enemy)) {
        return 0.0f;
    }
    if (enemy->target == player && to_player < reach) {
        return 3000.0f - to_player;
    }
    if (enemy->target == partner && to_partner < AFTER_PARTNER) {
        return 2000.0f - to_partner;
    }
    if (order == ORDER_COME || (order != ORDER_GO && ground_between(partner->pos, player->pos) > STAYS_WITHIN)) {
        return 0.0f;                    /* back to the player first */
    }
    if (to_player < reach / 2.0f) {
        return 1000.0f - to_player;
    }
    if (to_player < NEAR_PLAYER || to_partner < NEAR_PARTNER) {
        return 600.0f - (to_player < to_partner ? to_player : to_partner) / 2.0f;
    }
    return order == ORDER_GO && to_partner < GO_REACHES ? 500.0f - to_partner / 8.0f : 0.0f;
}

/* The one in hand stays the target while it is worth nearly as much: another one starts the attack anew. */
static Threat worst_threat(const DrawObjFull *partner, const Mind *mind) {
    static const f32 NEARLY = 0.7f;
    Threat worst = {NULL, 0.0f, 0}, now = {NULL, 0.0f, 0};
    s32 i;

    for (i = 0; i < ENEMIES_THERE; i++) {
        Threat one;

        one.enemy = &gEnemyPool[i];
        if (!is_threat(one.enemy, partner->room) || one.enemy->noHitTimer == NEVER_HIT) {
            continue;
        }
        one.on_somebody = is_on_somebody(one.enemy, partner);
        one.worth = worth_of(one.enemy, partner, mind->order, one.on_somebody);
        if (one.worth > worst.worth) {
            worst = one;
        }
        if (i + 1 == mind->fights && one.worth > 0.0f) {
            now = one;
        }
    }
    return now.enemy != NULL && now.worth >= worst.worth * NEARLY && (now.on_somebody || !worst.on_somebody) ? now : worst;
}

/* The nearest enemy within this distance that is on nobody else. What cannot be beaten counts from further off. */
static Enemy *too_close(const DrawObjFull *partner, f32 least) {
    Enemy *nearest = NULL;
    s32 i;

    for (i = 0; i < ENEMIES_THERE; i++) {
        Enemy *enemy = &gEnemyPool[i];
        f32 away;

        if (!is_threat(enemy, partner->room) || is_on_somebody(enemy, partner)) {
            continue;
        }
        away = ground_between(enemy->pos, partner->pos) - (cannot_be_beaten(enemy) ? UNBEATABLE_NEAR - COMES_CLOSE : 0.0f);
        if (away < least) {
            least = away;
            nearest = enemy;
        }
    }
    return nearest;
}

f32 clear_of_enemies(s32 room, const f32 *place) {
    f32 least = 100000.0f;
    s32 i;

    for (i = 0; i < ENEMIES_THERE; i++) {
        if (is_threat(&gEnemyPool[i], room) && ground_between(gEnemyPool[i].pos, place) < least) {
            least = ground_between(gEnemyPool[i].pos, place);
        }
    }
    return least;
}

/* The place of the room furthest from all enemies, but not far from the player. -1: none is better than here. */
static s32 safest_place(DrawObjFull *partner) {
    const DrawObjFull *player = &gPlayers[0];
    const SglRoom *room = &gPartnerRooms[partner->room];
    f32 most = clear_of_enemies(partner->room, partner->pos) + 150.0f;
    s32 i, best = -1;

    if (most < SAFE) {
        most = SAFE;
    }
    for (i = 0; i < room->nplaces; i++) {
        const SglPlace *place = &room->places[i];
        f32 clear;

        if (!place->used || ground_between(place->pos, partner->pos) < 150.0f || is_door(partner->room, i) || in_line_of_fire(place->pos) ||
            (player->room == partner->room && ground_between(place->pos, player->pos) > STAYS_WITHIN) ||
            room_node_has_action_twelve(partner, partner->room, gWorldState.roomVariant[partner->room], i)) {
            continue;
        }
        clear = clear_of_enemies(partner->room, place->pos);
        if (clear >= most) {
            most = clear;
            best = i;
        }
    }
    return best;
}

/* Round the furniture to a safer place, not straight off: that ended in a corner. */
static s32 retreats(DrawObjFull *partner, Mind *mind, f32 near) {
    s32 place;

    if (too_close(partner, near) == NULL) {
        return 0;
    }
    if (mind->clock < mind->safe_until && partner->goal == GOAL_WALK) {
        return 1;
    }
    if (!may_cut_now(partner, mind)) {
        return 0;
    }
    place = safest_place(partner);
    if (place < 0 || !walk_to(partner, mind, partner->room, place)) {
        return 0;
    }
    mind->safe_until = mind->clock + SAFE_PLACE_FOR;
    return 1;
}

static void press(Mind *mind, u32 held, u32 pressed) {
    mind->held = held;
    mind->pressed = pressed;
    mind->presses = 1;
}

static u32 turn_to(const DrawObjFull *partner, u16 heading) { return (u16)(partner->rot[1] - heading) <= 0x8000 ? PRESS_RIGHT : PRESS_LEFT; }

/* Away from an enemy at arm's length: run when facing away, else the quick turn, or a turn. Given up for a while where a wall is behind. */
static s32 steps_away(DrawObjFull *partner, Mind *mind, f32 near) {
    enum { AHEAD = 0x2000, BEHIND = 0x6000 };
    Enemy *enemy = mind->clock < mind->blocked_until ? NULL : too_close(partner, mind->steps_away ? near * 1.6f : near);
    u16 heading;
    s16 off;

    if (enemy == NULL || partner->act[0] != ACTION_FREE) {
        mind->steps_away = 0;
        return 0;
    }
    if (!mind->steps_away || mind->clock >= mind->away_since + TRIES_AWAY) {
        if (mind->steps_away && ground_between(partner->pos, mind->away_from) < 40.0f) {
            mind->blocked_until = mind->clock + GIVES_UP_AWAY;
            mind->steps_away = 0;
            return 0;
        }
        memcpy(mind->away_from, partner->pos, sizeof mind->away_from);
        mind->away_since = mind->clock;
    }
    mind->steps_away = 1;
    heading = get_yaw_between_points(enemy->pos, partner->pos);
    off = heading - partner->rot[1];
    if (off >= -AHEAD && off <= AHEAD) {
        press(mind, PRESS_FORWARD | PRESS_RUN, 0);
    } else if (off >= BEHIND || off <= -BEHIND) {
        press(mind, PRESS_BACK | PRESS_RUN, PRESS_RUN);
    } else {
        press(mind, turn_to(partner, heading), 0);
    }
    return 1;
}

/* Somebody of the group between the partner and what it would shoot at */
static s32 would_hit_a_friend(const DrawObjFull *partner, const Enemy *enemy) {
    f32 reach = ground_between(partner->pos, enemy->pos);
    u16 heading = get_yaw_between_points(partner->pos, enemy->pos);
    s32 i;

    for (i = 0; i < PEOPLE; i++) {
        const DrawObjFull *who = &gPlayers[i];
        s16 off = get_yaw_between_points(partner->pos, who->pos) - heading;
        f32 away = ground_between(partner->pos, who->pos);

        if (who != partner && who->active && who->room == partner->room && away + 40.0f < reach && off < 0x0800 && off > -0x0800) {
            return 1;
        }
    }
    return 0;
}

/* The partner's own shot, at once: the game's attack walks about and waits first. It turns with the weapon down, because with the weapon up left and
   right go from enemy to enemy. Shots that take nothing are given up, and the game's own attack has its turn. */
static void shoots(DrawObjFull *partner, Mind *mind, Enemy *enemy) {
    u16 heading = get_yaw_between_points(partner->pos, enemy->pos);
    s16 off = heading - partner->rot[1];

    if (mind->shot_at != mind->fights || enemy->hp < mind->shot_hp) {
        mind->shot_at = mind->fights;
        mind->misses = 0;
    }
    mind->shot_hp = enemy->hp;
    if (off > ON_TARGET || off < -ON_TARGET) {
        press(mind, turn_to(partner, heading), 0);
    } else if (would_hit_a_friend(partner, enemy)) {
        if (++mind->friend_in_the_way > WAITS_FOR_FRIEND) {     /* a clear shot from somewhere else */
            mind->friend_in_the_way = 0;
            go_beside_player(partner, mind);
            mind->safe_until = mind->clock + SAFE_PLACE_FOR;
        }
    } else if (partner->motionKind == READY_TO_FIRE && mind->clock % SHOT_EVERY == 0) {
        mind->friend_in_the_way = 0;
        press(mind, PRESS_READY | PRESS_FIRE, PRESS_FIRE);
        if (++mind->misses > MOST_MISSES) {
            mind->misses = 0;
            mind->no_shots_until = mind->clock + LEAVES_IT;
        }
    } else {
        press(mind, PRESS_READY, 0);
    }
}

/* The game's own fight, from its choice of an attack on: before that it walks to some place of the room. */
static void attacks(DrawObjFull *partner, Mind *mind, Enemy *enemy) {
    s32 fights = partner->goal == GOAL_FIGHT, step = partner->thinkStep[0];

    partner->dangerEnemy = enemy->index;
    if (fights && step == FIGHT_ATTACKS && partner->watched == (struct Character *)enemy) {
        return;
    }
    if (fights ? step >= FIGHT_PICKS_ATTACK && mind->clock - mind->cut_at < CUT_AGAIN_AFTER : partner->goal == GOAL_CHOOSE || !may_cut(partner, mind)) {
        return;                         /* when a goal is due the game chooses first: helping somebody up goes before a fight */
    }
    mind->cut_at = mind->clock;
    if (!fights) {
        Partner_SetAction(partner, 0);
        Partner_SetGoal(partner, GOAL_FIGHT);
        partner->aiFlags = 0;
        memset(partner->unk_104C, 0, 4);
    }
    partner->watched = (struct Character *)enemy;
    partner->unk_104C[4] = partner->dangerNear;
    partner->thinkStep[0] = FIGHT_PICKS_ATTACK;
}

/* A shell or a magnum's round is too good for an enemy that the next hit of anything ends. */
static s32 spares_ammunition(const DrawObjFull *partner, const Threat *threat) {
    return !threat->on_somebody && is_loaded_gun(partner->handItem, HEAVY_GUNS) && threat->enemy->hp * 6 <= threat->enemy->maxHp;
}

s32 smart_partner_fights(DrawObjFull *partner, Mind *mind) {
    const DrawObjFull *player = &gPlayers[0];
    Threat threat = worst_threat(partner, mind);
    s32 gun = is_loaded_gun(partner->handItem, GUNS);
    s32 armed = gun || ((item_flags(partner->handItem) & (WEAPON | GUNS)) == WEAPON && partner->hp * 2 >= partner->maxHp), strong = partner->hp * 10 >= partner->maxHp * 3;
    f32 keeps = gPartnerKeepRange[partner->character], comes = keeps > COMES_CLOSE ? keeps : COMES_CLOSE;
    s32 rescues = threat.enemy != NULL && threat.on_somebody && (armed || (partner->hp * 2 >= partner->maxHp && too_close(partner, ARMS_LENGTH) == NULL));
    u8 other;

    mind->fights = 0;
    if (mind->holds_fire && threat.enemy != NULL && !threat.on_somebody) {
        threat.enemy = NULL;
    }
    if (!enemies_about(partner)) {
        return 0;
    }
    other = gun ? 0 : other_gun(partner, GUNS);
    if (other == 0 && threat.enemy != NULL && spares_ammunition(partner, &threat)) {
        other = other_gun(partner, HANDGUN);
        if (other == 0) {
            threat.enemy = NULL;
        }
    }
    if (other != 0 && may_cut_now(partner, mind)) {
        take_in_hand(partner, mind, other);
        return 1;
    }
    if (!rescues && (!armed || !strong || threat.enemy == NULL)) {
        if (retreats(partner, mind, comes) || steps_away(partner, mind, ARMS_LENGTH)) {
            return 1;
        }
    }
    if (threat.enemy == NULL || (!rescues && (!armed || !strong))) {
        return 0;
    }
    if (mind->clock < mind->safe_until && partner->goal == GOAL_WALK && !rescues) {
        return 1;                               /* on the way to a safer place, or one with a clear shot */
    }
    mind->steps_away = 0;
    mind->fights = threat.enemy->index + 1;
    attacks(partner, mind, threat.enemy);
    if (gun && mind->clock >= mind->no_shots_until && ground_between(threat.enemy->pos, partner->pos) < SHOOTS_FROM && player->room == partner->room &&
        (threat.on_somebody || ground_between(threat.enemy->pos, player->pos) < URGENT) && partner->act[0] <= ACTION_AIMS &&
        !gPlayerRelations[partner->kind][threat.enemy->index].hidden) {
        shoots(partner, mind, threat.enemy);
    }
    return 1;
}
