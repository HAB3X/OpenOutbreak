/* The mouse on the inventory: items, special items and files (item_menu_control.c, special_item_list_page.c, file_reader_page_f1.c). */
#include "options.h"
#include "object.h"
#include "enums/character.h"
#include "game.h"
#include "inventory_ui_screen.h"
#include "item_screen_control.h"
#include "port/menus/menus.h"
#include "port/play/crowd_page.h"
#include "port/play/play.h"
#include "port/text/lines.h"

extern UiScreen *gUiScreen;
extern DrawObjFull gPlayers[];
extern u8 gItemPopupKind[];
extern u8 *gItemActionLists[];
extern s16 D_006FF150[][2];                     /* where the cells of each list are: left and right */
extern s16 D_0023B210[];                        /* and how far down, for the upper and the lower row */
extern s16 D_0023B218, D_0023B21A;              /* the cell of our own item */
extern u8 gGamePlayerNo[];
void request_bank_zero_sound_event_two(void);   /* the screen's cursor sound */
void request_bank_zero_sound_event_one(void);   /* and the one for going back */

enum { PAGE_ITEMS, PAGE_SPECIAL, PAGE_FILES, PAGES };                       /* Menu.page */
enum { AT_CURSOR, AT_ITEM, AT_ROWS, AT_ROW_ITEM };                          /* Menu.partStep */
enum { ACTIONS = 1, OTHER_ITEM, COMBINE = 4, LIST_FILLED = 1, LIST_CHOOSING = 2, LIST_OPENED = 3, FILE_OPEN = 3 };
enum { LIST_IS_UP = 1, BAG_COMBINE = 2, BAG_SWAP = 8 };                      /* UiScreen.step while a bag's list is up; from 8 on a pocket is chosen */
enum { CELL = 52, POCKETS = 4, LISTS = 8, NOBODY = 0xFF, LARGE = 0x80 };
enum { ROWS_SHOWN = 6, ROW_Y = 124, ROW_HEIGHT = 24, ACTION_ROWS = 6, ACTION_WIDTH = 112, GIVE = 0xF, GIVE_TO = 0x11 };

/* A player's place in `players` is that of the list on the screen; ours is the first. The numbers are those the game draws its cursor with
   (files_background_f1.c). */
void pocket_place(s32 list, s32 pocket, PocketPlace *place) {
    InvCell *thing = gUiScreen->items[gUiScreen->players[list]];
    s32 cell = 0;

    if (list > 0 && page_is_crowded()) {
        crowd_pocket(list, pocket, place);
        return;
    }
    place->height = CELL;
    if (list == 0 && pocket == POCKETS) {
        place->x = D_0023B218;
        place->y = D_0023B21A;
        place->width = CELL;
        return;
    }
    for (; pocket > 0; pocket--, thing++) {
        cell += thing->present & LARGE ? 2 : 1;
    }
    place->x = D_006FF150[list][cell % 2];
    place->y = D_0023B210[cell / 2];
    place->width = thing->present & LARGE ? 2 * CELL : CELL;
}

s32 pockets_shown(s32 list) {
    InvCell *thing = gUiScreen->items[gUiScreen->players[list]];
    s32 most = list > 0 && page_is_crowded() ? crowd_places(list) : gUiScreen->itemCount[gUiScreen->players[list]];       /* 8 for a partner with a knapsack */
    s32 cells = 0;
    s32 i;

    for (i = 0; cells < most; i++, thing++) {
        cells += thing->present & LARGE ? 2 : 1;
    }
    return i;
}

static void give_pockets(s32 list, s32 first_item) {
    s32 count = pockets_shown(list);
    PocketPlace place;
    s32 i;

    for (i = 0; i < count; i++) {
        pocket_place(list, i, &place);
        point_place(first_item + i, place.x, place.y, place.width, place.height, POINT_ROW, PAD_CIRCLE, 1);
        if (first_item < BAG_ITEM && gUiScreen->items[gUiScreen->players[list]][i].present) {
            point_lifts();
        }
    }
}

/* A bag that is open shows four places where the pockets were. Yoko can take the empty ones as well, for a swap. */
static void give_bag(void) {
    enum { PLACES = 4 };
    s32 i;

    for (i = 0; i < PLACES; i++) {
        if (gUiScreen->storage[bag_slot(i)].present || gPlayers[gGame.playerNo].character == CHARACTER_YOKO) {
            point_place(BAG_ROWS + i, D_006FF150[0][i % 2], D_0023B210[i / 2], CELL, CELL, POINT_ROW, PAD_CIRCLE, 1);
            if (bag_can_lift(i)) {
                point_lifts();
            }
        }
    }
}

static void give_items(void) {
    s32 list;

    point_place(BAG_ITEM, D_0023B218, D_0023B21A, CELL, CELL, POINT_ROW, PAD_CIRCLE, 1);
    if (gUiScreen->storage[0].present) {
        point_lifts();
    }
    for (list = 0; list < LISTS; list++) {
        if (gUiScreen->players[list] != NOBODY) {
            give_pockets(list, gUiScreen->players[list] * 16);
        }
    }
}

/* What can be done with the item: a short list beside it. */
static void give_actions(void) {
    extern s16 D_006FED50[][2];                 /* where each line of the list is */
    u8 *action = gItemActionLists[gItemPopupKind[0]];
    s32 i;

    for (i = 0; i < ACTION_ROWS && action[i] != 0xFF; i++) {
        point_place(ACTION_ITEM + i, D_006FED50[i][0], D_006FED50[i][1], ACTION_WIDTH, ROW_HEIGHT, POINT_ROW, PAD_CIRCLE, 1);
    }
}

static void give_tabs(void) {
    extern s16 D_0023B208[PAGES];               /* where each tab is, from the left */
    s32 i;

    for (i = 0; i < PAGES; i++) {
        if (i != gMenu.page) {
            point_place(0, D_0023B208[i] + 7, 24, 69, 24, POINT_BUTTON, (i - gMenu.page + PAGES) % PAGES == 1 ? PAD_R1 : PAD_L1, 1);
        }
    }
}

/* The pick-up question: the pocket that the thing goes into, and the thing itself, which turns in the circle at the lower left. */
static void find_pick_up(void) {
    point_menu(PICK_UP, MENU_READY, 0, 0, 0);
    give_pockets(0, PICKED_POCKETS);
    if (gUiScreen->players[0] == gGame.playerNo && gPlayers[gGame.playerNo].character >= CHARACTER_YOKO) {
        point_place(PICKED_POCKETS + POCKETS, D_0023B218, D_0023B21A, CELL, CELL, POINT_ROW, PAD_CIRCLE, 1);
    }
    point_place(0, 42, 328, 86, 86, POINT_BUTTON, PAD_CIRCLE, 1);
}

static s32 asks_to_pick_up(void) {
    return gMenu.part == PART_ITEMS && gMenu.partStep == AT_ROWS;
}

/* "Combine them?" On the disc No takes the thing all the same and puts the one from the pocket down for it, though nothing says so. A player
   who says No loses what they held that way. So No goes back to the choice of a pocket, and nothing is changed. Answers whether it did. */
s32 port_takes_no_back(void) {
    enum { ASKS = 2, CHOOSES = 1 };

    if (!play_runs() || gMenu.open != 1 || gMenu.page != PAGE_ITEMS || !asks_to_pick_up() || gGame.pickUpStep < ASKS || gGame.pickUpAnswer != 0) {
        return 0;
    }
    gGame.pickUpStep = CHOOSES;
    request_bank_zero_sound_event_one();
    return 1;
}

s32 inventory_has_pages(void) {
    if (gMenu.page == PAGE_ITEMS) {
        return bag_is_carried() || gMenu.partStep == AT_CURSOR || (gMenu.part == PART_BAG && gMenu.partStep == AT_ROWS);
    }
    return gMenu.step != LIST_OPENED;
}

static void find_item_page(void) {
    if (asks_to_pick_up()) {
        find_pick_up();
        return;
    }
    if (bag_is_carried()) {
        point_menu(INVENTORY, MENU_READY, 0, 0, 0);
        give_bag();                             /* for the pointer it still lies there */
        return;
    }
    if (gMenu.partStep == AT_CURSOR || gMenu.partStep == AT_ROWS) {
        point_menu(INVENTORY, MENU_READY, 0, 0, 0);
        if (gMenu.partStep == AT_CURSOR) {
            give_items();
        } else {
            give_bag();
        }
        give_tabs();
        return;
    }
    point_menu(INVENTORY_ACTIONS, MENU_READY, 0, 0, 0);
    if (gMenu.part == PART_ITEMS && gItemCursor.depth == OTHER_ITEM) {
        if (gItemCursor.kinds[gItemCursor.action] == COMBINE) {
            give_pockets(0, OTHER_ITEMS);
        }
        return;
    }
    if (gMenu.part == PART_BAG && gUiScreen->step != LIST_IS_UP) {
        if (gUiScreen->step == BAG_COMBINE && gPlayers[gGame.playerNo].character == CHARACTER_CINDY) {
            give_bag();
        } else if (gUiScreen->step == BAG_COMBINE || gUiScreen->step >= BAG_SWAP) {
            give_pockets(0, BAG_POCKETS);
        }
        return;
    }
    give_actions();
}

/* The lists of special items and of files show six rows. */
static void find_list_page(void) {
    s32 waits = gMenu.step == LIST_CHOOSING || (gMenu.step == LIST_FILLED && gUiScreen->entryCount == 0);      /* an empty one stays there */
    s32 i;

    point_menu(INVENTORY_LIST, waits ? MENU_READY : MENU_BUSY, 0, 0, 0);
    point_scrolls();
    for (i = 0; i < ROWS_SHOWN && gUiScreen->scroll + i < gUiScreen->entryCount; i++) {
        point_place(LIST_ITEM + i, 132, ROW_Y + i * ROW_HEIGHT, 376, ROW_HEIGHT, POINT_ROW, PAD_CIRCLE, 1);
    }
    point_place(0, 140, 92, 24, 24, POINT_HELD, PAD_UP, 1);
    point_place(0, 140, 284, 24, 24, POINT_HELD, PAD_DOWN, 1);
    if (gUiScreen->entryCount == 0 && gMenu.step == LIST_FILLED && english_shows()) {
        /* The disc leaves an empty list empty. */
        set_active_font_draw_order(-2);
        set_font_square_size(20);
        set_active_font_palette_index(0);
        set_active_font_packed_rgba(0x80808080);
        set_active_font_cursor_xy(168, ROW_Y);
        draw_text_at_cursor("Nothing yet");
    }
    give_tabs();
}

s32 find_inventory(void) {
    if (gMenu.open != 1) {
        return 0;
    }
    if (gMenu.page == PAGE_ITEMS) {
        find_item_page();
    } else if (gMenu.page == PAGE_FILES && gMenu.step == FILE_OPEN) {
        /* An open file: its left and right side turn its pages */
        point_menu(OPEN_FILE, MENU_READY, PAD_LEFT, PAD_RIGHT, 0);
        point_place(0, 0, 60, 160, 300, POINT_BUTTON, PAD_LEFT, 1);
        point_place(0, 480, 60, 160, 300, POINT_BUTTON, PAD_RIGHT, 1);
        find_file_keys();
    } else {
        find_list_page();
    }
    return 1;
}

static s32 put(u8 *cursor, s32 value) {
    s32 moved = *cursor != value;

    *cursor = value;
    return moved;
}

void mark_inventory(s32 item) {
    s32 row = item & 0xF;
    s32 moved = 0;

    if (item_is_put()) {
        return;
    }
    switch (item & KIND_OF_ITEM) {
    case 0:
        moved = put(&gUiScreen->sel, item / 16) | put(&gItemCursor.item, row) | put(&gMenu.part, PART_ITEMS);
        break;
    case BAG_ITEM:
        moved = put(&gUiScreen->sel, gGame.playerNo) | put(&gMenu.part, PART_BAG) | put(&gMenu.boxRow, 0);
        break;
    case ACTION_ITEM:
        if (gMenu.part == PART_BAG || gItemPopupKind[0] == GIVE || gItemPopupKind[0] == GIVE_TO) {
            moved = put(&gUiScreen->actionRow, row);
        } else {
            moved = put(&gItemCursor.action, row);
        }
        break;
    case OTHER_ITEMS:
        moved = put(&gItemCursor.target, row);
        break;
    case BAG_ROWS:
        moved = gMenu.partStep == AT_ROWS ? put(&gMenu.boxRow, row) : put(&gUiScreen->slot, row);
        break;
    case BAG_POCKETS:
        moved = put(&gMenu.boxItem, row) | put(&gUiScreen->slot, row);
        break;
    case PICKED_POCKETS:
        moved = put(&gItemCursor.item, row);
        break;
    case LIST_ITEM:
        moved = put(&gUiScreen->row, row);
        break;
    }
    if (moved) {
        request_bank_zero_sound_event_two();
    }
}

void scroll_inventory(s32 lines) {
    if (gMenu.page != PAGE_ITEMS && gMenu.step == LIST_CHOOSING) {
        gUiScreen->scroll = scrolled(gUiScreen->scroll, lines, gUiScreen->entryCount - ROWS_SHOWN);
    }
}
