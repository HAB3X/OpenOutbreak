/* Partner AI, Smart: what a partner should do now. Each looks round once a step (func_00822520, wrapped in offer.c); then smart_partner_looks
   chooses, and hands the choice to the game as a goal. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "sgl.h"
#include "world_state.h"
#include "gamedecl.h"
#include "port/play/comfort.h"
#include "port/play/smart_partners.h"

extern DrawObjFull gPlayers[];
extern WorldState gWorldState;
s32 get_session_mode_byte(void);
f32 flSqrt(f32 v);
void Partner_SetGoal(DrawObjFull *partner, u16 goal);
void Partner_QueueAdLib(DrawObjFull *partner, u32 what);
s32 Partner_ServiceInventoryEvents(DrawObjFull *partner);
void Partner_SetAction(DrawObjFull *partner, u16 step);
s32 set_single_actor_navigation_destination(DrawObjFull *partner, f32 *place, s32 room);
SglLink *find_single_cross_room_link_by_triplet(s32 room, s32 variant, s32 place);
s32 room_node_has_action_twelve(DrawObjFull *partner, s32 room, s32 variant, s32 place);
void game_dispatch_actor_action_unless_paused(DrawObjFull *partner);
s8 game_choose_weighted_admitted_room_node(DrawObjFull *partner, s32 not, s32 room, s32 inside);
u16 get_yaw_between_points(const f32 *from, const f32 *to);

enum { WISHES = 8, WISH_FIGHT = 3, WISH_WAIT = 4 };
enum { CALL_GO = 2, CALL_THIS_WAY = 4, CALL_HELP_ME = 5, CALL_BY_NAME = 8 };    /* Character.unk1075; the name of partner n is 8 + n */
enum { STEP_WALKS_ROUTE = 2, WALK_IS_ON_THE_WAY = 1 };                          /* Character.aiStep; thinkStep[0] of GOAL_WALK */
enum { AT_A_DOOR = 0x10000, IN_A_SCENE = 0x4000000 };                           /* Character.flags */
enum { WALKING = 1, RUNNING = 3 };                                              /* Character.motionKind */
enum { ORDER_LASTS = 30 * 25, UNTIL_THE_NEXT = 0x40000000, WAS_CALLED = 10, ARMS_ITSELF = 150, LOOKS_AGAIN = 90, KEEPS_WALKING = 60, CHOOSES_AGAIN = 90, LOOKS_AT_ITEMS = 1 | 2 | 4 | 8 };

/* A character is about 100 wide. A partner sets off beyond the first distance and is content within the second. */
static const f32 FAR = 700.0f, NEAR = 300.0f, FAR_WHEN_CALLED = 260.0f, NEAR_WHEN_CALLED = 150.0f;
static const f32 BESIDE = 200.0f, TOUCHING = 100.0f, IN_THE_DOOR = 150.0f, SHOT_REACHES = 900.0f;

static Mind minds[PEOPLE];
static s32 played;                      /* gGame.playFrames at the last look */

s32 partners_are_smart(void) { return comfort_now(COMFORT_PARTNERS) && get_session_mode_byte() == 0; }

f32 ground_between(const f32 *a, const f32 *b) {
    f32 x = a[0] - b[0], z = a[2] - b[2];

    return flSqrt(x * x + z * z);
}

static f32 off_by(f32 v) { return v < 0.0f ? -v : v; }

s32 in_line_of_fire(const f32 *place) {
    enum { HALF_WIDTH = 0x0C00 };       /* 17 degrees to each side */
    DrawObjFull *player = &gPlayers[0];
    s16 off = get_yaw_between_points(player->pos, place) - player->rot[1];

    return player->act[0] == ACTION_AIMS && off < HALF_WIDTH && off > -HALF_WIDTH && ground_between(player->pos, place) < SHOT_REACHES;
}

s32 is_door(s32 room, s32 place) { return find_single_cross_room_link_by_triplet(room, gWorldState.roomVariant[room], place) != NULL; }

/* No walk about the room leads out of it: a partner changes rooms to be with the player, not by chance. */
s8 choose_weighted_admitted_room_node(DrawObjFull *partner, s32 not, s32 room, s32 inside) {
    return game_choose_weighted_admitted_room_node(partner, not, room, partners_are_smart() && minds[partner->kind].order != ORDER_SPLIT_UP ? 1 : inside);
}

/* The player's calls, and a partner's name, count for a while. */
static void hear(DrawObjFull *partner, Mind *mind) {
    s32 call = gPlayers[0].unk1075, order = ORDER_NONE;

    if (call != mind->last_call) {
        if (call == CALL_GO) {
            order = ORDER_GO;
        } else if (call == CALL_THIS_WAY || call == CALL_BY_NAME + partner->kind) {
            order = ORDER_COME;
        } else if (call == CALL_HELP_ME) {
            order = ORDER_HELP;
        }
    }
    mind->last_call = call;
    if (order != ORDER_NONE) {
        mind->order = order;
        mind->order_until = mind->clock + ORDER_LASTS;
    } else if (mind->clock >= mind->order_until) {
        mind->order = ORDER_NONE;
    }
}

s32 may_cut(const DrawObjFull *partner, const Mind *mind) { return partner->goal <= GOAL_FIGHT && mind->clock - mind->cut_at >= CUT_AGAIN_AFTER; }

/* To this spot, round whatever stands in between, as the game's own GOAL_WALK goes to a place that it picked by chance. */
s32 walk_to_spot(DrawObjFull *partner, Mind *mind, s32 room, const f32 *spot) {
    f32 to[3];

    memcpy(to, spot, sizeof to);
    mind->cut_at = mind->clock;
    Partner_SetAction(partner, 0);
    Partner_SetGoal(partner, GOAL_WALK);
    if (set_single_actor_navigation_destination(partner, to, room) == -1) {
        Partner_SetGoal(partner, GOAL_CHOOSE);
        return 0;
    }
    Partner_SetAction(partner, STEP_WALKS_ROUTE);
    partner->thinkStep[0] = WALK_IS_ON_THE_WAY;
    partner->holdTimer = KEEPS_WALKING;
    return 1;
}

s32 walk_to(DrawObjFull *partner, Mind *mind, s32 room, s32 place) { return walk_to_spot(partner, mind, room, gPartnerRooms[room].places[place].pos); }

/* The choice of partner_orders.c. Follow Me takes back everything said before. */
void smart_partners_are_told(s32 what) {
    static const u8 ORDERS[ORDERS_TO_CHOOSE] = {ORDER_COME, ORDER_WAIT, ORDER_GO, ORDER_NONE, ORDER_NONE, ORDER_SPLIT_UP};
    s32 i, one_is_called = 0;

    for (i = 1; i < PEOPLE; i++) {
        one_is_called |= gPlayers[i].active && gPlayers[i].unk1088 != 0;
    }
    for (i = 1; i < PEOPLE; i++) {
        DrawObjFull *partner = &gPlayers[i];
        Mind *mind = &minds[i];

        if (!partner->active || !partner->isNpc || partner->hp <= 0 || (one_is_called && partner->unk1088 == 0)) {
            continue;
        }
        Partner_QueueAdLib(partner, WAS_CALLED);
        if (what == TELL_GIVE) {
            if (gives_something(partner)) {
                return;
            }
        } else if (what == TELL_HOLD_FIRE) {
            mind->holds_fire = 1;
        } else {
            mind->holds_fire = 0;
            mind->order = ORDERS[what];
            mind->order_until = UNTIL_THE_NEXT;
        }
    }
}

static s32 is_taken(const DrawObjFull *partner, s32 room, s32 place) {
    s32 i;

    for (i = 1; i < PEOPLE; i++) {
        const DrawObjFull *other = &gPlayers[i];

        if (other != partner && other->active && ((other->room == room && other->waitPlace == place) ||
                                                  (other->goal == GOAL_WALK && other->goalRoom == room && other->goalPlace == place))) {
            return 1;
        }
    }
    return 0;
}

/* The best place to stand beside the player: near, on the same floor, not in a door, not before the player's weapon, and nobody else's. -1: none. */
static s32 place_beside_player(DrawObjFull *partner) {
    DrawObjFull *player = &gPlayers[0];
    const SglRoom *room = &gPartnerRooms[player->room];
    f32 least = 1500.0f;
    s32 i, best = -1;

    for (i = 0; i < room->nplaces; i++) {
        const SglPlace *place = &room->places[i];
        f32 away = ground_between(place->pos, player->pos), cost;

        if (!place->used || away < TOUCHING || in_line_of_fire(place->pos) || is_door(player->room, i) || is_taken(partner, player->room, i) ||
            room_node_has_action_twelve(partner, player->room, gWorldState.roomVariant[player->room], i)) {
            continue;
        }
        cost = off_by(away - BESIDE) + 3.0f * off_by(place->pos[1] - player->pos[1]);
        if (partner->room == player->room) {
            cost += ground_between(place->pos, partner->pos) / 4.0f;
        }
        if (cost < least) {
            least = cost;
            best = i;
        }
    }
    return best;
}

static s32 stands_in_the_way(const DrawObjFull *partner) {
    DrawObjFull *player = &gPlayers[0];
    s32 player_moves = player->motionKind == WALKING || player->motionKind == RUNNING;
    s16 off = get_yaw_between_points(player->pos, partner->pos) - player->rot[1];

    if (partner->room != player->room || partner->goal == GOAL_WALK || partner->act[0] != ACTION_FREE) {
        return 0;
    }
    return in_line_of_fire(partner->pos) || (player_moves && ground_between(partner->pos, player->pos) < TOUCHING && off < 0x2000 && off > -0x2000) ||
           (partner->waitPlace >= 0 && is_door(partner->room, partner->waitPlace) &&
            ground_between(partner->pos, gPartnerRooms[partner->room].places[partner->waitPlace].pos) < IN_THE_DOOR);
}

void go_beside_player(DrawObjFull *partner, Mind *mind) {
    s32 place;

    if (!may_cut(partner, mind) || mind->clock < mind->no_way_until) {
        return;
    }
    memcpy(mind->player_was, gPlayers[0].pos, sizeof mind->player_was);
    place = place_beside_player(partner);
    mind->comes_to = place;
    if ((place < 0 || !walk_to(partner, mind, gPlayers[0].room, place)) && partner->goal != GOAL_STAY_BESIDE) {
        mind->cut_at = mind->clock;
        mind->no_way_until = mind->clock + LOOKS_AGAIN;
        Partner_SetAction(partner, 0);
        Partner_SetGoal(partner, GOAL_STAY_BESIDE);     /* the game's own way */
    }
}

/* With enemies about it stays by the player, looks after its items, and gives the game a chance now and then to choose better: helping somebody up. */
static void stands_guard(DrawObjFull *partner, Mind *mind) {
    s32 i;

    for (i = 0; i < WISHES; i++) {
        partner->weights[i] = i == WISH_WAIT ? 0xFF : 0;
    }
    if (partner->goal == GOAL_CHOOSE || !may_cut(partner, mind) || (partner->goal == GOAL_WAIT && mind->clock - mind->cut_at < CHOOSES_AGAIN)) {
        return;
    }
    mind->cut_at = mind->clock;
    partner->inventoryEvents = LOOKS_AT_ITEMS;
    if (!Partner_ServiceInventoryEvents(partner)) {
        Partner_SetAction(partner, 0);
        Partner_SetGoal(partner, GOAL_CHOOSE);
    }
}

/* The game sends anybody into a fight whom an enemy comes near, however badly hurt. */
static void starts_no_other_fight(DrawObjFull *partner, Mind *mind) {
    if (mind->fights != 0) {
        return;
    }
    partner->weights[WISH_FIGHT] = 0;
    if (partner->goal == GOAL_FIGHT && may_cut(partner, mind)) {
        mind->cut_at = mind->clock;
        Partner_SetAction(partner, 0);
        Partner_SetGoal(partner, GOAL_CHOOSE);
    }
}

/* The nearer partner helps a player who is down, unless an enemy is still on them: that one goes first. */
static s32 helps_up(DrawObjFull *partner, Mind *mind) {
    const DrawObjFull *player = &gPlayers[0];

    if ((player->status & DYING) == 0 || partner->room != player->room || partner->unk1081 != 0 || clear_of_enemies(player->room, player->pos) < ON_SOMEBODY) {
        return 0;
    }
    if (partner->goal != GOAL_HELP && may_cut(partner, mind)) {
        mind->cut_at = mind->clock;
        Partner_SetAction(partner, 0);
        Partner_SetGoal(partner, GOAL_HELP);    /* thinkStep[3] is 0 then: because the player is dying */
    }
    return partner->goal == GOAL_HELP;
}

/* Whether the partner should come to the player: from far, and then until near. */
static s32 should_follow(DrawObjFull *partner, Mind *mind) {
    DrawObjFull *player = &gPlayers[0];
    s32 called = mind->order == ORDER_COME || mind->order == ORDER_HELP;
    f32 away = ground_between(partner->pos, player->pos);

    if (partner->room != player->room || away > (called ? FAR_WHEN_CALLED : FAR)) {
        mind->follows = 1;
    } else if (away < (called ? NEAR_WHEN_CALLED : NEAR)) {
        mind->follows = 0;
    }
    return mind->follows;
}

/* On the way to something else, or to where the player no longer is. From another room it goes on: there each new start costs it the way so far. */
static s32 goes_elsewhere(const DrawObjFull *partner, const Mind *mind) {
    DrawObjFull *player = &gPlayers[0];

    if (partner->goal == GOAL_STAY_BESIDE) {
        return 0;
    }
    return partner->goal != GOAL_WALK || partner->thinkStep[0] != WALK_IS_ON_THE_WAY || partner->goalRoom != player->room || partner->goalPlace != mind->comes_to ||
           (partner->room == player->room && ground_between(mind->player_was, player->pos) > NEAR);
}

void smart_partner_looks(DrawObjFull *partner) {
    DrawObjFull *player = &gPlayers[0];
    Mind *mind = &minds[partner->kind];

    if (gGame.playFrames < played) {
        memset(minds, 0, sizeof minds);         /* another scenario, or a saved one */
    }
    played = gGame.playFrames;
    mind->clock++;
    mind->presses = 0;
    if (!partners_are_smart() || partner->hp <= 0 || !player->active || (partner->flags & (AT_A_DOOR | IN_A_SCENE))) {
        return;
    }
    hear(partner, mind);
    if (mind->room != partner->room) {
        mind->room = partner->room;
        mind->room_since = mind->clock;
    }
    if (partner->act[0] == ACTION_IS_HELD) {
        return;
    }
    smart_partner_uses_items(partner, mind);
    if (!has_loaded_gun(partner) && enemies_about(partner) && may_cut(partner, mind) && clear_of_enemies(partner->room, partner->pos) > ARMS_LENGTH &&
        fetches(partner, mind)) {
        mind->safe_until = mind->clock + ARMS_ITSELF;           /* no other walk before that */
        return;
    }
    if (helps_up(partner, mind)) {
        return;
    }
    if (smart_partner_fights(partner, mind)) {
        starts_no_other_fight(partner, mind);
        return;
    }
    starts_no_other_fight(partner, mind);
    if (mind->order == ORDER_WAIT) {
        mind->presses = 1;                      /* nothing: it stands where it is */
        mind->held = mind->pressed = 0;
    } else if (mind->order == ORDER_SPLIT_UP) {
        smart_partner_shares(partner, mind);    /* and else the game's own ways, through doors too */
    } else if (should_follow(partner, mind)) {
        if (goes_elsewhere(partner, mind)) {
            go_beside_player(partner, mind);
        }
    } else if (stands_in_the_way(partner)) {
        go_beside_player(partner, mind);
    } else if (smart_partner_shares(partner, mind)) {
        return;
    } else if (enemies_about(partner)) {
        stands_guard(partner, mind);
    }
}

/* A partner's moves in this step, the last thing the game does for one. What our own shots and steps press stands in place of what these pressed. */
void dispatch_actor_action_unless_paused(DrawObjFull *partner) {
    Mind *mind = &minds[partner->kind];

    game_dispatch_actor_action_unless_paused(partner);
    partner_gives_room(partner);
    if (!mind->presses) {
        return;
    }
    mind->presses = 0;
    partner->ctrl.cur = mind->held;
    partner->ctrl.pressed = mind->pressed;
    partner->ctrl.lmag = partner->ctrl.langle = partner->ctrl.lx = partner->ctrl.ly = 0;
}
