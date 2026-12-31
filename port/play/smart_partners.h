/* Partner AI, Smart: what its files share. The game's own partners stay as they are; ours only choose, at the points where the game chooses, and
   the game's code then walks, aims and uses items. Most of the choices and their numbers come from our older port, where they were measured. */
#ifndef PORT_SMART_PARTNERS_H
#define PORT_SMART_PARTNERS_H

#include "common.h"
#include "object.h"

/* The game's goals of a partner (choosing_a_goal.c). Up to GOAL_FIGHT one may be cut short; the later ones handle items and help people. */
enum { GOAL_CHOOSE, GOAL_WAIT, GOAL_WALK, GOAL_STAY_BESIDE, GOAL_FIND_PLAYER, GOAL_FIGHT, GOAL_CHANGE_WEAPON = 8, GOAL_HELP = 10, GOAL_BRING_ITEM = 12 };
enum { ACTION_FREE = 1, ACTION_AIMS = 2, ACTION_IS_HELD = 5 };  /* Character.act[0] */

typedef enum Order { ORDER_NONE, ORDER_COME, ORDER_GO, ORDER_HELP, ORDER_WAIT, ORDER_SPLIT_UP } Order;
/* The lines of the choice in partner_orders.c */
enum { TELL_FOLLOW, TELL_WAIT, TELL_ATTACK, TELL_HOLD_FIRE, TELL_GIVE, TELL_SPLIT_UP, ORDERS_TO_CHOOSE };

enum { PEOPLE = 8, CUT_AGAIN_AFTER = 20 };
enum { DYING = 8 };                     /* Character.status: down, can still be helped up */
#define ARMS_LENGTH 280.0f              /* nearer than this a partner who cannot fight steps back */
#define ON_SOMEBODY 180.0f              /* an enemy this near holds somebody, or is about to */

/* What a partner remembers from step to step. Times are in steps, 30 a second. */
typedef struct Mind {
    s32 clock, cut_at;                  /* the goal was last cut short then */
    s32 order_until;
    u8 order, last_call, follows, holds_fire;
    s32 no_way_until;                   /* a locked door is between them */
    s32 comes_to;                       /* the place beside the player that it last set out for, */
    f32 player_was[3];                  /* and where the player was then */
    /* Fighting: smart_partner_fight.c */
    u8 presses;                         /* ours are pressed in this step, not the game's: */
    u32 held, pressed;
    s32 fights, shot_at;                /* number of the enemy, from 1 */
    s32 shot_hp, misses, no_shots_until;
    s32 friend_in_the_way;              /* for so many steps */
    s32 safe_until;                     /* on the way to a safer place */
    s32 steps_away, away_since, blocked_until;
    f32 away_from[3];
    /* Items: smart_partner_items.c */
    s32 room, room_since;
    s32 fetched, fetches_after, gives_after, uses_after;
} Mind;

s32 partners_are_smart(void);
f32 ground_between(const f32 *a, const f32 *b);
s32 in_line_of_fire(const f32 *place);          /* the player aims, and would hit this place */

s32 is_door(s32 room, s32 place);
s32 may_cut(const DrawObjFull *partner, const Mind *mind);
s32 walk_to(DrawObjFull *partner, Mind *mind, s32 room, s32 place);     /* 0: no way there */
s32 walk_to_spot(DrawObjFull *partner, Mind *mind, s32 room, const f32 *spot);

void go_beside_player(DrawObjFull *partner, Mind *mind);

/* smart_partner_fight.c */
enum { WEAPON = 1, HANDGUN = 0x2000, HEAVY_GUNS = 0x4000 | 0x8000, GUNS = HANDGUN | HEAVY_GUNS, CARRIED = 4 };  /* ItemInfo.flags; the pockets */
u32 item_flags(u8 item);
s32 has_loaded_gun(const DrawObjFull *partner);
s32 enemies_about(const DrawObjFull *partner);
f32 clear_of_enemies(s32 room, const f32 *place);              /* how far the nearest one is */
s32 smart_partner_fights(DrawObjFull *partner, Mind *mind);     /* 1: it fights or keeps away, and has no time for anything else */

/* smart_partner_items.c */
s32 fetches(DrawObjFull *partner, Mind *mind);
void smart_partner_uses_items(DrawObjFull *partner, Mind *mind);
s32 smart_partner_shares(DrawObjFull *partner, Mind *mind);     /* 1: it is on its way to give or to fetch something */

s32 gives_something(DrawObjFull *partner);      /* told to: what the player can use best, at once */

void smart_partners_are_told(s32 what);         /* a TELL_ line */
void smart_partner_looks(DrawObjFull *partner); /* after the game's own look round, before it chooses a goal */
void partner_gives_room(DrawObjFull *partner);          /* partner_space.c */

#endif
