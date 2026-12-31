/* Items picked up with the mouse in the inventory and dropped somewhere else. A drop does what the item's own list does: this puts the game's
   cursor where the player would and presses the same buttons, so the game checks, asks, sounds and tells the others as always. Until the drop
   nothing at all has changed. docs/CONTROLS.md says what can be dropped where. */
#include "options.h"
#include "object.h"
#include "enums/character.h"
#include "game.h"
#include "inventory_ui_screen.h"
#include "item_screen_control.h"
#include "sprite2d.h"
#include "menu_draw_player_items_f1_decls.h"
#include "port/menus/health_colors.h"
#include "port/menus/menus.h"
#include "port/play/carry.h"
#include "port/play/crowd_page.h"
#include "port/play/item_page_people.h"
#include "port/play/rules.h"
#include "port/play/play.h"

extern UiScreen *gUiScreen;
extern DrawObjFull gPlayers[];
extern u8 gItemPopupKind[];
extern u8 *gItemActionLists[];
extern u8 gPlayerItemsHidden[];
s16 Item_GetCombineKind(u8 a, u8 b);
u8 ItemMenu_RowHasValue(u8 row, u8 value);
s32 Char_ItemActionBlocked(DrawObjFull *o, u8 what);
s32 Char_ExtraRoomForItem(DrawObjFull *o, s32 item);
s32 get_session_mode_byte(void);
void append_consecutive_item_icon_uploads(s32 first, s32 palette, s32 count, s32 x, s32 y, s32 solid);
void draw_item_atlas_icon(u32 id, s32 b, s32 n, s32 x, s32 y, s32 mode);
void request_bank_zero_sound_event_one(void);   /* the screen's sound for going back */
void request_bank_zero_sound_event_two(void);   /* its cursor sound */

/* The game's own, which ours stand in front of (port/wrapped.tsv) */
void game_send_item_icon_packets(void);
void game_draw_item_icon_entry(s32 unused, s32 x, s32 y, u8 *cell, s32 unused2, s32 mode);
void game_Menu_DrawPlayerItems(s32 player, s32 panel);

enum { LISTS = 8, NOBODY = 0xFF };
enum { CELL = 52, ICON = 48, SOLID = 1, SEE_THROUGH = 0 };
enum { CARD_WIDTH = 112, CARD_HEIGHT = 40, PANEL_HEIGHT = 147, MOST_TARGETS = 16 };
#define WHITE 0xFFFFFFFF
#define CLEAR 0x60FFFFFF
#define GREEN 0xFF00F000        /* as the names of items are written when one is picked up */

static struct { s32 item; u8 id; s16 x, y; } carried;           /* id 0: nothing */
static u8 id_before;                                            /* in the step before */

/* ---- What can go where ---- */

static u8 *things_of(s32 player) { return gPlayers[player].items; }

static s32 is_pocket(s32 item) { return item >= 0 && item < LISTS * 16; }

static u8 lifted_id(s32 item) {
    if (is_pocket(item)) {
        s32 pocket = item & 0xF;

        /* A partner's knapsack is shown under her pockets */
        return pocket < POCKETS ? things_of(item / 16)[pocket] : gPlayers[item / 16].extraItems[pocket - POCKETS + 1];
    }
    if ((item & KIND_OF_ITEM) == BAG_ROWS) {
        return gPlayers[gGame.playerNo].extraItems[bag_slot(item & 0xF)];
    }
    return item == BAG_ITEM ? gPlayers[gGame.playerNo].extraItems[0] : 0;
}

s32 item_has_line(u8 id, u8 what) {
    s32 list = id != 0 ? *(s8 *)((u8 *)ItemSlot_GetInfo(id) + 0x10) : 0;        /* the number of its list of lines, 0 or less for none */

    return list > 0 && ItemMenu_RowHasValue(list, what);
}

static s32 can_do(u8 id, u8 what) { return item_has_line(id, what) && !Char_ItemActionBlocked(&gPlayers[gGame.playerNo], what); }

/* Either of the two may have the line. Loading asks for free hands, as the list does. */
s32 go_together(u8 id, u8 other) {
    return other != 0 && other != id && (item_has_line(id, COMBINE) || item_has_line(other, COMBINE)) && (Item_GetCombineKind(id, other) & 0xFF) != 0 &&
           !(gPlayers[gGame.playerNo].status & VER(0x80, 0x20));
}

static void add(Target *targets, s32 *count, s32 x, s32 y, s32 width, s32 height, s32 what, s32 to) {
    Target *t = &targets[(*count)++];

    t->x = x;
    t->y = y;
    t->width = width;
    t->height = height;
    t->what = what;
    t->to = to;
}

void add_pocket(Target *targets, s32 *count, s32 pocket, s32 what) {
    PocketPlace place;

    pocket_place(0, pocket, &place);
    add(targets, count, place.x, place.y, place.width, CELL, what, pocket);
}

void add_own_card(Target *targets, s32 *count) {
    add(targets, count, D_006FEB30[0][0], D_006FEB30[0][1], CARD_WIDTH, CARD_HEIGHT, EQUIP, 0);
}

static s32 find_targets(Target *targets) {
    s32 me = gGame.playerNo;
    DrawObjFull *player = &gPlayers[me];
    u8 id = carried.id;
    s32 from_pocket = is_pocket(carried.item);
    s32 count = 0;
    s32 i;

    if ((carried.item & KIND_OF_ITEM) == BAG_ROWS) {
        return bag_find_targets(targets, id);
    }
    if (from_pocket && carried.item / 16 != me) {
        for (i = 0; i < POCKETS && !gPlayerItemsHidden[carried.item / 16] && get_session_mode_byte() == 0; i++) {
            add_pocket(targets, &count, i, ASK);
        }
        return count;
    }
    if (can_do(id, EQUIP) && player->handItem != id) {
        add_own_card(targets, &count);
    }
    if (!from_pocket) {
        return count;
    }
    for (i = 0; i < POCKETS; i++) {
        if (go_together(id, player->items[i])) {
            add_pocket(targets, &count, i, COMBINE);
        }
    }
    if (player->character < CHARACTER_YOKO ? go_together(id, player->extraItems[0]) && item_has_line(id, COMBINE)
                                           : item_has_line(id, COMBINE) && Char_ExtraRoomForItem(player, id) > 0 && player->handItem != id) {
        add_pocket(targets, &count, OWN_THING, COMBINE);
    }
    for (i = 1; i < LISTS && can_do(id, OFFER); i++) {
        if (gUiScreen->players[i] != NOBODY) {
            s32 pockets = gUiScreen->itemCount[gUiScreen->players[i]];

            if (page_is_crowded()) {
                s16 x, y, width, height;

                crowd_box(i, &x, &y, &width, &height);
                add(targets, &count, x, y, width, height, OFFER, i);
                continue;
            }
            add(targets, &count, D_006FEB30[i][0], D_006FEB30[i][1], CARD_WIDTH, PANEL_HEIGHT + (pockets > POCKETS ? 2 * CELL : 0), OFFER, i);
        }
    }
    return count;
}

Target *target_at(Target *targets, s32 count, s32 x, s32 y) {
    s32 i;

    for (i = 0; i < count; i++) {
        Target *t = &targets[i];
        if (x >= t->x && x < t->x + t->width && y >= t->y && y < t->y + t->height) {
            return t;
        }
    }
    return NULL;
}

/* ---- On its way ---- */

/* At the start of each step; port_carry says it anew. */
void forget_carried(void) {
    watch_offer();
    id_before = carried.id;
    carried.id = 0;
}

/* The pointer has it at this place now. Answers 0 when it is not there any more, 1, or 2 over a place that takes it. */
s32 port_carry(s32 item, s32 x, s32 y) {
    Target targets[MOST_TARGETS];
    u8 id = lifted_id(item);

    if (id == 0 || (id_before != 0 && (id != id_before || item != carried.item))) {
        return 0;
    }
    if (id_before == 0) {
        request_bank_zero_sound_event_two();
        if ((item & KIND_OF_ITEM) == BAG_ROWS) {
            bag_lift(item & 0xF);
        }
    }
    carried.item = item;
    carried.id = id;
    carried.x = x;
    carried.y = y;
    return target_at(targets, find_targets(targets), x, y) != NULL ? 2 : 1;
}

/* ---- Dropped: the presses ---- */

enum { NOTHING, OPENS_LIST, CHOOSES_LINE, CHOOSES_OTHER, CLOSES_LIST };
enum { OTHER_IS_ASKED = 2, LONGEST = 45 };

static struct { u8 step, what, id, other, to; s16 item; s16 left; u8 pause; } put;

static u8 other_id(s32 to) { return to == OWN_THING ? gPlayers[gGame.playerNo].extraItems[0] : things_of(gGame.playerNo)[to]; }

void port_drop_item(s32 item, s32 x, s32 y) {
    Target targets[MOST_TARGETS];
    Target *t;
    s32 takes = port_carry(item, x, y);

    if (takes && (item & KIND_OF_ITEM) == BAG_ROWS) {           /* its pockets may not have come up yet */
        bag_let_go(x, y);
        return;
    }
    if (takes != 2) {
        request_bank_zero_sound_event_one();
        return;
    }
    t = target_at(targets, find_targets(targets), x, y);
    put.step = OPENS_LIST;
    put.what = t->what;
    put.item = item;
    put.id = carried.id;
    put.to = t->to;
    put.other = t->what == COMBINE ? other_id(t->to) : 0;
    put.left = LONGEST;
    put.pause = 0;
    if (t->what == COMBINE && !item_has_line(put.id, COMBINE)) {          /* the other one has the line */
        put.item = gGame.playerNo * 16 + t->to;
        put.to = item & 0xF;
        put.id = put.other;
        put.other = carried.id;
    }
    carried.id = 0;
}

s32 item_is_put(void) { return put.step != NOTHING; }

static s32 open_list(void) {
    if (gMenu.partStep != AT_CURSOR) {
        put.step = NOTHING;
        return 0;
    }
    if (put.item == BAG_ITEM) {
        gUiScreen->sel = gGame.playerNo;
        gMenu.part = PART_BAG;
        gMenu.boxRow = 0;
    } else {
        gUiScreen->sel = put.item / 16;
        gItemCursor.item = put.item & 0xF;
        gMenu.part = PART_ITEMS;
    }
    put.step = CHOOSES_LINE;
    return PAD_CIRCLE;
}

s32 find_line(u8 what) {
    u8 *line = gItemActionLists[gItemPopupKind[0]];
    s32 i;

    for (i = 0; line[i] != 0xFF && i < 8; i++) {
        if (gMenu.part == PART_BAG ? line[i] == what : gItemCursor.kinds[i] == what) {
            gUiScreen->actionRow = i;
            if (gMenu.part != PART_BAG) {
                gItemCursor.action = i;
            }
            return 1;
        }
    }
    return 0;
}

static s32 choose_line(void) {
    if (gMenu.partStep != AT_ITEM || (put.what != ASK && gUiScreen->step != LIST_IS_UP)) {
        return 0;
    }
    if (lifted_id(put.item) != put.id || (put.what != ASK && !find_line(put.what))) {
        put.step = CLOSES_LIST;
        return 0;
    }
    if (put.what == OFFER) {
        offer_is_for(gUiScreen->players[put.to]);
    }
    put.step = put.what == COMBINE ? CHOOSES_OTHER : put.what == EQUIP ? CLOSES_LIST : NOTHING;
    return PAD_CIRCLE;
}

static s32 choose_other(void) {
    if (gMenu.partStep != AT_ITEM || gUiScreen->step != OTHER_IS_ASKED) {
        return 0;
    }
    put.step = CLOSES_LIST;
    if (lifted_id(put.item) != put.id || other_id(put.to) != put.other) {
        return PAD_CROSS;
    }
    gItemCursor.target = put.to;
    gUiScreen->slot = put.to;
    return PAD_CIRCLE;
}

/* The game leaves the list open after some lines, and after a refusal. */
static s32 close_list(void) {
    if (gMenu.partStep == AT_CURSOR) {
        put.step = NOTHING;
    } else if (gUiScreen->step == LIST_IS_UP && (gMenu.part == PART_BAG || gItemCursor.depth == 1)) {
        put.step = NOTHING;
        return PAD_CROSS;
    }
    return 0;
}

/* The buttons for this step while a dropped item is put where it belongs, -1 when there is none. Each press is followed by a step without. */
s32 port_put_item(void) {
    s32 press;

    if (carried.id == 0) {
        bag_put_back();
    }
    press = bag_press();
    if (press >= 0) {
        return press;
    }
    press = 0;
    if (put.step != NOTHING && (!play_runs() || gMenu.open != 1 || gMenu.page != 0 || put.left-- == 0)) {
        put.step = NOTHING;
    }
    if (put.pause) {
        put.pause = 0;
        return 0;
    }
    switch (put.step) {
    case NOTHING:
        return -1;
    case OPENS_LIST:
        press = open_list();
        break;
    case CHOOSES_LINE:
        press = choose_line();
        break;
    case CHOOSES_OTHER:
        press = choose_other();
        break;
    case CLOSES_LIST:
        press = close_list();
        break;
    }
    put.pause = press != 0;
    return press;
}

/* No more presses: the inventory is being closed. */
void port_leave_item(void) {
    put.step = NOTHING;
    bag_leave();
}

/* ---- Drawn with the game's own pictures ---- */

/* Null for nothing. */
static InvCell *carried_cell(void) {
    if (carried.id == 0) {
        return NULL;
    }
    if (is_pocket(carried.item)) {
        return &gUiScreen->items[carried.item / 16][carried.item & 0xF];
    }
    return &gUiScreen->storage[carried.item == BAG_ITEM ? 0 : bag_slot(carried.item & 0xF)];
}

/* Its pocket keeps a pale picture of it. */
void draw_item_icon_entry(s32 unused, s32 x, s32 y, u8 *cell, s32 unused2, s32 mode) {
    game_draw_item_icon_entry(unused, x, y, cell, unused2, cell == (u8 *)carried_cell() ? SEE_THROUGH : mode);
}

/* Over all other pictures of the page, under the pointer. */
void send_item_icon_packets(void) {
    if (carried_cell() != NULL && gMenu.open == 1) {
        game_draw_item_icon_entry(0, carried.x - ICON / 2, carried.y - ICON / 2, (u8 *)carried_cell(), 0, SOLID);
    }
    game_send_item_icon_packets();
}

static void light(const UiSprite *picture, s32 x, s32 y, u32 colour) {
    UiSprite s = *picture;

    s.x += x;
    s.y += y;
    draw_ui_sprites(&s, 1, colour);
}

/* With the lights that the game puts on the pocket an item goes to; its red would look like a refusal here. */
void Menu_DrawPlayerItems(s32 player, s32 panel) {
    Target targets[MOST_TARGETS];
    Target *over;
    s32 count;
    s32 i;
    s32 k;

    begin_health_plates();
    if (panel > 0 && page_is_crowded()) {
        draw_crowd_box(panel);
    } else {
        game_Menu_DrawPlayerItems(player, panel);
    }
    end_health_plates();
    close_pockets(panel);
#ifdef VERSION_F2
    if (panel == 0) {
        draw_people_arrows();
    }
#endif
    if (carried.id == 0) {
        return;
    }
    count = find_targets(targets);
    over = target_at(targets, count, carried.x, carried.y);
    for (i = 0; i < count; i++) {
        Target *t = &targets[i];
        /* With people online an offer is for all of them */
        s32 lit = over != NULL && (t == over || (t->what == OFFER && over->what == OFFER && get_session_mode_byte() != 0));
        u32 colour = lit ? WHITE : GREEN;

        if (t->what == OFFER ? t->to != panel : panel != 0) {
            continue;
        }
        if (t->what == OFFER) {
            for (k = 0; k < POCKETS; k++) {
                if (page_is_crowded()) {
                    light_crowd_pocket(panel, k, colour);
                    continue;
                }
                light(&D_006FECA0[k], D_006FEBB0[panel][0], D_006FEBB0[panel][1], colour);
            }
        } else if (t->what == EQUIP) {
            light(&D_006FEB60[0], D_006FEB30[0][0], D_006FEB30[0][1], colour & CLEAR);    /* a plate, not a frame: the name shows through */
        } else if (t->to == OWN_THING) {
            light(&D_006FEC7C, 0, 0, colour);
        } else {
            light(&D_006FECA0[t->to], D_006FEBB0[0][0], D_006FEBB0[0][1], colour);
        }
    }
}
