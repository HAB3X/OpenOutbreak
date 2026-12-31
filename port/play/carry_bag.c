/* Things dragged out of Yoko's knapsack, David's tools and Cindy's herb case. */
#include "options.h"
#include "object.h"
#include "enums/character.h"
#include "game.h"
#include "item_screen_control.h"
#include "port/menus/menus.h"
#include "port/play/carry.h"
#include "port/play/play.h"

extern UiScreen *gUiScreen;
extern DrawObjFull gPlayers[];
extern u8 *gItemActionLists[];
s32 ItemSlot_TestFlags(s32 slot, u32 flags);
s32 Char_GetItemRoom(DrawObjFull *o);

enum { NOT_OPEN, HELD, OPENS_LIST, CHOOSES_LINE, SHOWS_POCKETS, GOES_BACK };
enum { ASKS_POCKET = 8, LARGE_ITEM = 0x20000, KINDS_A_HERB = 9, LONGEST = 40 };           /* UiScreen.step 8 to 10: a pocket is chosen */

static struct { u8 step, row, what, pause, dropped; s16 left, x, y; } bag;

s32 bag_slot(s32 row) { return gPlayers[gGame.playerNo].character == CHARACTER_CINDY ? row * KINDS_A_HERB + 1 : row + 1; }

static s32 has_line(u8 id, u8 what) {
    s32 list = ((s8 *)ItemSlot_GetInfo(id))[0x10];
    u8 *line;

    if (list <= 0) {                            /* the spanner and the tape have none */
        return 0;
    }
    for (line = gItemActionLists[list]; *line != 0xFF && *line != what; line++) {
    }
    return *line == what;
}

/* The line of its list that takes a thing out, 0 for none: Alyssa's picks stay where they are, and of David's tools some are only for the hand. */
static s32 way_out(s32 row) {
    u8 id = gPlayers[gGame.playerNo].extraItems[bag_slot(row)];

    if (id == 0) {
        return 0;
    }
    switch (gPlayers[gGame.playerNo].character) {
    case CHARACTER_YOKO:
        return SWAP;
    case CHARACTER_CINDY:
        return TAKE_OUT;
    case CHARACTER_DAVID:
        return has_line(id, COMBINE) ? COMBINE : has_line(id, EQUIP) ? EQUIP : 0;
    }
    return 0;
}

s32 bag_can_lift(s32 row) { return way_out(row) != 0; }

s32 bag_is_carried(void) { return bag.step != NOT_OPEN && bag.step != GOES_BACK && !bag.dropped; }

void bag_lift(s32 row) {
    bag.what = way_out(row);
    bag.step = bag.what == EQUIP ? HELD : OPENS_LIST;       /* our name is there without asking */
    bag.row = row;
    bag.pause = 0;
    bag.dropped = 0;
    bag.left = LONGEST;
}

void bag_let_go(s32 x, s32 y) {
    bag.dropped = 1;
    bag.x = x;
    bag.y = y;
    bag.left = LONGEST;
}

void bag_put_back(void) {
    if (bag_is_carried()) {
        bag.step = bag.step == HELD ? NOT_OPEN : GOES_BACK;
        bag.left = LONGEST;
    }
}

void bag_leave(void) {
    bag.step = NOT_OPEN;
    bag.pause = 0;
}

static s32 has_room(DrawObjFull *player, u8 id, u8 instead) {
    s32 room = Char_GetItemRoom(player);

    if (instead != 0) {
        room += ItemSlot_TestFlags(instead, LARGE_ITEM) ? 2 : 1;
    }
    return room >= (ItemSlot_TestFlags(id, LARGE_ITEM) ? 2 : 1);
}

s32 bag_find_targets(Target *targets, u8 id) {
    DrawObjFull *player = &gPlayers[gGame.playerNo];
    s32 count = 0;
    s32 i;

    if (bag.what == EQUIP && player->handItem != id) {
        add_own_card(targets, &count);
        return count;
    }
    if (bag.step != SHOWS_POCKETS) {
        return 0;
    }
    for (i = 0; i < pockets_shown(0); i++) {
        u8 there = player->items[i];
        s32 takes = bag.what == COMBINE  ? go_together(id, there)
                    : bag.what == SWAP ? (there == 0 || there != player->handItem) && has_room(player, id, there)
                                       : there == 0;            /* a herb there would go into the case instead */
        if (takes) {
            add_pocket(targets, &count, i, bag.what);
        }
    }
    return count;
}

static s32 choose_pocket(void) {
    Target targets[POCKETS];
    Target *t = target_at(targets, bag_find_targets(targets, gPlayers[gGame.playerNo].extraItems[bag_slot(bag.row)]), bag.x, bag.y);

    if (t == NULL) {
        bag.step = GOES_BACK;
        return 0;
    }
    gMenu.boxItem = t->to;
    gUiScreen->slot = t->to;
    bag.step = NOT_OPEN;
    return PAD_CIRCLE;
}

static s32 next_press(void) {
    switch (bag.step) {
    case HELD:
        if (bag.dropped) {
            Target card;
            s32 count = 0;

            add_own_card(&card, &count);
            bag.step = target_at(&card, count, bag.x, bag.y) != NULL ? OPENS_LIST : NOT_OPEN;
        }
        return 0;
    case OPENS_LIST:
        if (gMenu.partStep != AT_ROWS) {
            bag.step = NOT_OPEN;
            return 0;
        }
        gMenu.boxRow = bag.row;
        bag.step = CHOOSES_LINE;
        return PAD_CIRCLE;
    case CHOOSES_LINE:
        if (gMenu.partStep != AT_ROW_ITEM || gUiScreen->step != LIST_IS_UP) {
            return 0;
        }
        if (!find_line(bag.what)) {
            bag.step = GOES_BACK;
            return 0;
        }
        bag.step = bag.what == EQUIP ? GOES_BACK : SHOWS_POCKETS;
        return PAD_CIRCLE;
    case SHOWS_POCKETS:
        return bag.dropped && gUiScreen->step >= ASKS_POCKET ? choose_pocket() : 0;
    case GOES_BACK:
        if (gMenu.partStep != AT_ROW_ITEM) {
            bag.step = NOT_OPEN;
        } else if (gUiScreen->step == LIST_IS_UP || gUiScreen->step >= ASKS_POCKET) {
            return PAD_CROSS;
        }
    }
    return 0;
}

s32 bag_press(void) {
    s32 press = 0;

    if (bag.step == NOT_OPEN && !bag.pause) {
        return -1;
    }
    /* While it is only held, it may take as long as the player likes. */
    if (gMenu.open != 1 || gMenu.page != 0 || (((bag.step != SHOWS_POCKETS && bag.step != HELD) || bag.dropped) && bag.left-- == 0)) {
        bag_leave();
        return -1;
    }
    if (bag.pause) {
        bag.pause = 0;
    } else {
        press = next_press();
        bag.pause = press != 0;
    }
    return press;
}
