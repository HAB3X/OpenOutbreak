/* A weapon changed with the wheel, and a pocket's thing used with one key, without opening the inventory. The game's own "Equip" and "Use" do
   it, as from the list in the inventory: they check whether the character is free for it, sound, and tell the other players. */
#include "options.h"
#include "object.h"
#include "enums/character.h"
#include "game.h"
#include "item.h"
#include "inventory_ui_screen.h"
#include "item_screen_control.h"
#include "port/menus/menus.h"
#include "port/play/carry.h"
#include "port/play/play.h"
#include "port/text/lines.h"

extern DrawObjFull gPlayers[];
extern ItemSlot gRoomItems[];
ItemInfo *ItemSlot_GetInfo(s32 i);
s32 Char_ItemActionBlocked(DrawObjFull *o, u8 what);
s32 Player_CanOpenMap(DrawObjFull *p);
s32 ItemMenu_LoadActions(DrawObjFull *o);
u8 ItemMenu_RunSelected(DrawObjFull *o);
u8 run_item_action_handler(s32 i, DrawObjFull *o, u8 *a);
void fill_item_cell_text(ItemSlot *slot, InvCell *out);
s32 item_shows_count(u32 flags, u16 content);
void request_bank_zero_sound_event_three(void);                 /* the inventory's sound for "no" */
void set_active_font_draw_order(s32 order);
void set_active_font_palette_index(s32 index);

enum { ACTION_AIM = 2, WAITS = 30, SHOWN = 45, LONGEST_USE = 90, TOOLS = 4, MOST_WEAPONS = POCKETS + TOOLS };

static struct { u8 id, line, runs; s16 left; } wanted;          /* id 0: nothing */
static struct { char line[96]; s16 left; } shown;

static DrawObjFull *me(void) { return &gPlayers[gGame.playerNo]; }

/* The weapons in the order in which the inventory shows them: the pockets, then what is the character's own. */
static s32 list_weapons(u8 *ids) {
    DrawObjFull *player = me();
    s32 first = player->character == CHARACTER_DAVID ? 1 : 0;   /* 0 is the bag itself */
    s32 count = 0;
    s32 i;

    for (i = 0; i < POCKETS; i++) {
        if (item_has_line(player->items[i], EQUIP)) {
            ids[count++] = player->items[i];
        }
    }
    for (i = first; i <= first * TOOLS; i++) {
        if (player->character <= CHARACTER_DAVID && item_has_line(player->extraItems[i], EQUIP)) {
            ids[count++] = player->extraItems[i];
        }
    }
    return count;
}

static void want(u8 id, u8 line) {
    wanted.id = id;
    wanted.line = line;
    wanted.runs = 0;
    wanted.left = WAITS;
}

/* From the weapon that is wanted already, so that a quick turn goes on by as many as it has notches. */
static void turn_weapon(s32 by) {
    u8 ids[MOST_WEAPONS];
    s32 count = list_weapons(ids);
    u8 from = wanted.id != 0 && wanted.line == EQUIP ? wanted.id : me()->handItem;
    s32 at;

    if (count == 0) {
        return;
    }
    for (at = 0; at < count && ids[at] != from; at++) {
    }
    if (at == count) {
        at = by > 0 ? -1 : count;                               /* empty hands: the first, or the last */
    }
    at = ((at + by) % count + count) % count;
    if (ids[at] != me()->handItem) {
        want(ids[at], EQUIP);
    } else {
        wanted.id = 0;
    }
}

static void take_pocket(s32 pocket) {
    u8 id = me()->items[pocket];

    if (item_has_line(id, EQUIP)) {
        if (id != me()->handItem) {
            want(id, EQUIP);
        }
    } else if (item_has_line(id, USE)) {
        want(id, USE);
    } else if (item_has_line(id, USE_ON)) {
        want(id, USE_ON);
    } else {
        request_bank_zero_sound_event_three();
    }
}

/* Answers whether it is over. */
static s32 run_line(void) {
    DrawObjFull *player = me();
    s32 i;

    for (i = 0; i < POCKETS && player->items[i] != wanted.id; i++) {
    }
    if (i == POCKETS) {
        for (i = 0; i <= TOOLS; i++) {
            if (player->extraItems[i] == wanted.id && wanted.line == EQUIP) {
                run_item_action_handler(EQUIP, player, &player->extraItems[i]);
            }
        }
        return 1;
    }
    if (!wanted.runs) {
        gItemCursor.item = i;
        gItemCursor.target = 0;
        gItemCursor.unk5 = 0;
        ItemMenu_LoadActions(player);
        for (i = 0; i < 8 && gItemCursor.kinds[i] != wanted.line; i++) {
        }
        gItemCursor.action = i;
        wanted.runs = 1;
        wanted.left = LONGEST_USE;
    }
    return ItemMenu_RunSelected(player);
}

/* What is taken or used, and how much is left in it. A thing that is used up has no name any more, so it is asked for before. */
static void note_name(u8 id) {
    InvCell cell;

    memset(&cell, 0, sizeof cell);
    fill_item_cell_text(&gRoomItems[id], &cell);
    strcpy(shown.line, english_line(cell.name));
    if (wanted.line == EQUIP && item_shows_count(ItemSlot_GetInfo(id)->flags, cell.content)) {
        sprintf(shown.line + strlen(shown.line), "  %d", cell.count);
    }
    shown.left = SHOWN;
}

static void show_name(void) {
    enum { MIDDLE = 320, Y = 380, LETTER = 20 };

    set_active_font_draw_order(-2);
    set_font_square_size(LETTER);
    set_active_font_palette_index(0);
    set_active_font_packed_rgba(0x80808080);
    set_active_font_cursor_xy(MIDDLE - text_width(shown.line, LETTER) / 2, Y);
    draw_text_at_cursor(shown.line);
}

/* What the inventory does is asked for only where the inventory could be opened: somebody who lies on the ground would be on their feet at once. */
static s32 may_begin(void) { return Player_CanOpenMap(me()) == 1 && !Char_ItemActionBlocked(me(), wanted.line); }

/* Once a step in play. `turn`: notches of the wheel, more than 0 for the next weapon. `pocket`: 1 to 4, or 0. */
void port_quick_items(s32 turn, s32 pocket) {
    if (turn != 0) {
        turn_weapon(turn);
    }
    if (pocket != 0) {
        take_pocket(pocket - 1);
    }
    if (wanted.id != 0 && (wanted.runs || may_begin())) {
        if (!wanted.runs) {
            note_name(wanted.id);
        }
        if (run_line()) {
            wanted.id = 0;
        }
    }
    if (wanted.id != 0 && (wanted.runs || may_begin()) && wanted.left-- == 0) {     /* with the weapon up, or down on the ground, it waits */
        wanted.id = 0;
    }
    if (shown.left > 0) {
        shown.left--;
        show_name();
    }
}

/* Play was left, or something else has begun. */
void port_no_quick_items(void) {
    wanted.id = 0;
    shown.left = 0;
}
