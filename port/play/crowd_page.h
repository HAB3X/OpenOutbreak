/* The item page when more than three others are in the room: crowd_page_f1.c. A panel's number is the place in UiScreen.players; 0 is the player's own. */
#ifndef PORT_CROWD_PAGE_H
#define PORT_CROWD_PAGE_H

#include "common.h"
#include "port/play/play.h"

enum { CARD_SOLID = 15 };
#ifdef VERSION_F2                    /* its page still has the four boxes and moves on: item_page_people_f2.c */
static inline s32 page_is_crowded(void) { return 0; }
static inline s32 crowd_places(s32 panel) { return 0; }
static inline void crowd_box(s32 panel, s16 *x, s16 *y, s16 *width, s16 *height) {}
static inline void crowd_pocket(s32 panel, s32 pocket, PocketPlace *place) {}
static inline void light_crowd_pocket(s32 panel, s32 pocket, u32 colour) {}
static inline void draw_crowd_box(s32 panel) {}
#else
s32 page_is_crowded(void);
s32 crowd_places(s32 panel);                                   /* how many places the box shows */
void crowd_box(s32 panel, s16 *x, s16 *y, s16 *width, s16 *height);
void crowd_pocket(s32 panel, s32 pocket, PocketPlace *place);
void light_crowd_pocket(s32 panel, s32 pocket, u32 colour);
void draw_crowd_box(s32 panel);
#endif
void draw_card(s32 who, s32 x, s32 y, s32 solid);              /* readout.c: name, state and light; `solid` up to CARD_SOLID */

#endif
