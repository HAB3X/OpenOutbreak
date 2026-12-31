/* What the player has added to the disc's game for comfort (platform/comfort.h). 0 is off, and always so in original mode. */
#ifndef PORT_COMFORT_H
#define PORT_COMFORT_H

#include "common.h"
#include "platform/comforts.h"

s32 comfort_now(s32 which);
s32 plays_now(void);                    /* comforts.c: the room is seen and the player has the character: no scene, menu, question or darkness */
/* platform/blocks.c: where the two blocks stand, and how large. What is drawn between block_begins and block_ends is moved there. */
s32 blocks_are_arranged(void);
s32 block_side(s32 which);              /* -1 at the left, 1 at the right, 0 in the middle */
s32 block_is_low(s32 which);            /* it hangs on the lower edge */
s32 allies_shown(void);                 /* ALLIES_OFF, ALLIES_ALWAYS or ALLIES_WHEN_NEEDED */
s32 allies_key_is_held(void);           /* platform/player.c */
s32 block_shows(s32 which);
void block_begins(s32 which, s32 width, s32 height, s32 from_x, s32 from_y);
void block_ends(void);
void blocks_look_for_words(void);
void blocks_forget_words(void);
void show_comforts(void);               /* over the finished room */
void show_readout(void);                /* readout.c */
void show_enemy_health(void);           /* enemy_health.c */
s32 partner_orders_are_up(void);        /* partner_orders.c */
void show_partner_orders(void);

#endif
