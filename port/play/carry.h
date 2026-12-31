/* Items on their way with the mouse: carry.c for the pockets, carry_bag.c for what lies in a bag, offer.c for whom an offer is meant. */
#ifndef PORT_PLAY_CARRY_H
#define PORT_PLAY_CARRY_H

#include "common.h"
#include "inventory_ui_screen.h"

/* The numbers of the lists' lines; ASK is ours. TAKE_OUT and SWAP are only in the lists of bags. */
enum { EQUIP = 1, USE = 2, COMBINE = 4, OFFER = 6, USE_ON = 7, SWAP = 8, TAKE_OUT = 10, ASK = 99 };
enum { POCKETS = 4, OWN_THING = 4 };                            /* OWN_THING: the place under the pockets */
enum { AT_CURSOR, AT_ITEM, AT_ROWS, AT_ROW_ITEM };              /* Menu.partStep */
enum { LIST_IS_UP = 1 };                                        /* UiScreen.step */

typedef struct Target {
    s16 x, y, width, height;
    u8 what;                    /* a line of the list */
    u8 to;                      /* the pocket, or the place of a partner's panel */
} Target;

void add_pocket(Target *targets, s32 *count, s32 pocket, s32 what);
void add_own_card(Target *targets, s32 *count);                 /* a weapon dropped on our name is taken in hand */
Target *target_at(Target *targets, s32 count, s32 x, s32 y);
s32 go_together(u8 id, u8 other);               /* whether the game combines the two */
s32 item_has_line(u8 id, u8 what);              /* whether the list of a thing in a pocket has this line; not for 0 */
s32 find_line(u8 what);                         /* puts the list's cursor on the line; 0 when there is none such */

/* A thing lifted from an open bag. The game shows the pockets only once it is asked to take something out: so that is done at once, and
   taken back when the thing goes back. */
s32 bag_find_targets(Target *targets, u8 id);
void bag_lift(s32 row);
void bag_let_go(s32 x, s32 y);
void bag_put_back(void);
void bag_leave(void);
s32 bag_press(void);                            /* the buttons for this step, -1 when no bag is in use */

void offer_is_for(s32 player);                  /* offer.c */
void watch_offer(void);

#endif
