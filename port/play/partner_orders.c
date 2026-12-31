/* What the player tells smart partners, beside the game's own four appeals: a small choice at the left, up while its key is held. The wheel, or the keys
   for forward and back, move its light; the order is given as the key comes up. It is for all of them, or for the one who was called by name just before. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "inventory_ui_screen.h"
#include "menus_inventory_map_and_files_types.h"
#include "gamedecl.h"
#include "port/menus/menus.h"
#include "port/play/comfort.h"
#include "port/play/play.h"
#include "port/play/smart_partners.h"

extern DrawObjFull gPlayers[];
void draw_ui_sprites(UiSprite *list, s32 count, s32 colour);
void set_active_font_draw_order(s32 order);
void set_active_font_palette_index(s32 index);
void Sound_PlayCursor(void);

static const char *const NAMES[ORDERS_TO_CHOOSE] = {"Follow Me", "Wait Here", "Attack", "Hold Fire", "Give Me That", "Split Up"};
static s32 is_up, lit;

static void draw_box(s32 x, s32 y, s32 width, s32 height, u32 colour) {
    enum { BOX = 1 };
    UiSprite box = {0};

    box.kind = BOX;
    box.x = x;
    box.y = y;
    box.w = width;
    box.h = height;
    draw_ui_sprites(&box, 1, colour);
}

s32 partner_orders_are_up(void) { return is_up; }

void show_partner_orders(void) {
    enum { LEFT = 28, TOP = 236, WIDTH = 164, LINE = 24, EDGE = 6, LETTER = 18 };
    s32 i;

    if (!is_up) {
        return;
    }
    draw_box(LEFT, TOP, WIDTH, ORDERS_TO_CHOOSE * LINE + 2 * EDGE, 0x70081028);
    draw_box(LEFT + EDGE, TOP + EDGE + lit * LINE, WIDTH - 2 * EDGE, LINE, 0x702050A0);
    set_active_font_draw_order(-2);
    set_font_square_size(LETTER);
    set_active_font_palette_index(0);
    for (i = 0; i < ORDERS_TO_CHOOSE; i++) {
        set_active_font_packed_rgba(i == lit ? 0x80808080 : 0x80585858);
        set_active_font_cursor_xy(LEFT + 2 * EDGE, TOP + EDGE + i * LINE + (LINE - LETTER) / 2);
        draw_text_at_cursor((u8 *)NAMES[i]);
    }
}

static s32 has_partners(void) {
    s32 i;

    for (i = 1; i < PEOPLE; i++) {
        if (gPlayers[i].active && gPlayers[i].isNpc && gPlayers[i].hp > 0) {
            return 1;
        }
    }
    return 0;
}

/* Once a step in play. `held`: the key is down; `move`: lines down. Answers whether the choice is up, and takes the wheel and those keys. */
s32 port_partner_orders(s32 held, s32 move) {
    if (!partners_are_smart() || !has_partners()) {
        is_up = 0;
        return 0;
    }
    if (held) {
        if (!is_up) {
            is_up = 1;
            lit = 0;
        }
        if (move != 0) {
            lit = ((lit + move) % ORDERS_TO_CHOOSE + ORDERS_TO_CHOOSE) % ORDERS_TO_CHOOSE;
            Sound_PlayCursor();
        }
    } else if (is_up) {
        is_up = 0;
        smart_partners_are_told(lit);
    }
    return is_up;
}

/* Play was left while the key was down: no order. */
void port_no_partner_orders(void) { is_up = 0; }
