/* What the player's controls need to know of a running scenario. */
#ifndef PORT_PLAY_H
#define PORT_PLAY_H

#include "common.h"
#include "input/pad.h"
#include "port/menus/pointer.h"

s32 play_runs(void);                            /* play_state.c: a scenario is up, with or without a screen over it */
s32 struggling_helps(void);                     /* play_state.c: something holds our character, and presses can end it */
s32 play_mode(void);                            /* a MODE_ number of input/mode.h */

s32 our_pages_open(void);                       /* platform/player.c: not in original mode, nor for a script */
s32 type_counts(s32 in_play);                   /* platform/player.c: whether the controller's TYPE counts now */

/* The screens over play, as port/menus/menus.h has it for the menus */
/* The numbers of the inventory's places: a player times 16 with a pocket, or one of these with a row. */
enum { BAG_ITEM = 0x100, ACTION_ITEM = 0x200, OTHER_ITEMS = 0x300, LIST_ITEM = 0x400, PICKED_POCKETS = 0x500, BAG_ROWS = 0x600, BAG_POCKETS = 0x700, KIND_OF_ITEM = 0xF00 };
enum { PART_ITEMS = 1, PART_BAG };              /* Menu.part */
typedef struct PocketPlace {
    s16 x, y, width, height;
} PocketPlace;
/* Where the item of a pocket is drawn: a large one takes a whole row and moves those behind it. `list` is the panel, 0 for our own;
   pocket 4 is the place under our own pockets. */
void pocket_place(s32 list, s32 pocket, PocketPlace *place);
s32 pockets_shown(s32 list);                    /* how many; large items leave room for fewer */
s32 bag_slot(s32 row);                          /* carry_bag.c: where a thing of an open bag is among the extra items */
s32 bag_can_lift(s32 row);
s32 bag_is_carried(void);
void forget_carried(void);                      /* carry.c */
s32 item_is_put(void);                          /* a dropped item is being put where it belongs: the cursor is not the mouse's */
s32 find_inventory(void);                       /* inventory.c */
s32 inventory_has_pages(void);                  /* a page of it could be turned now */
void mark_inventory(s32 item);
void scroll_inventory(s32 lines);
s32 find_question(void);                        /* questions.c */
s32 question_is_up(void);
s32 script_holds_player(void);                  /* our character waits for a question, a lock or a puzzle */
void mark_question(s32 answer);
s32 back_from_question(void);
s32 find_pause(void);                           /* pause_and_map.c */
s32 back_from_pause(void);
s32 find_map(void);
s32 results_are_saved(void);                     /* results.c */
s32 find_results(void);

/* The row of keys under the map: where its signs are asked for, which tells them apart. Where they show is the row's own matter. */
enum { MAP_MOVE_X = 40, MAP_SIZE_X = 160, MAP_LEVEL_X = 300, MAP_FLOOR_X = 400, MAP_BACK_X = 540, MAP_SIGNS_Y = 407, MAP_SIGN_WIDTH = 76 };
s32 has_other_floor(void);              /* pause_and_map.c */

void find_file_keys(void);              /* file_keys.c */
void show_skip_count(void);             /* skip_sign.c */

#endif
