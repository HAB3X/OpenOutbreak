/* The item page with more than three others in the room: everybody at once. The player's own box stays as it is; the others stand in two rows, each
   with the name and state, all places in one size, and the own thing beside them, made of the page's own pieces drawn smaller. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "item.h"
#include "enums/character.h"
#include "item_screen_control.h"
#include "inventory_ui_screen.h"
#include "menu_draw_player_items_f1_decls.h"
#include "port/play/carry.h"
#include "port/play/crowd_page.h"
#include "port/play/play.h"

enum { PANELS = 8, OF_THE_DISC = 4, NOBODY = 0xFF, LARGE = 0x80, IN_A_ROW = 4 };
/* A box is as wide and high as its part of the page. Sizes are parts of a hundred of the disc's. */
enum { LEFT = 20, TOP = 53, ACROSS = 120, DOWN = 118, BOX_WIDTH = 116, BOX_HEIGHT = 113, NAME_SIZE = 70, NAME_HEIGHT = 28 };
enum { PANEL_SIZE = 76, SQUEEZED_SIZE = 38, OWN_SIZE = 46, OWN_Y = BOX_HEIGHT - 30 };       /* OWN_Y: level with the lower edge of the pockets */
enum { CELL = 52, FRAME = 112, EDGE = 4, ICON_EDGE = 2, SLOT_FRAME = 3, SLOT_SIZE = 64, BOX = 1 };
#define BLUE 0x38000048
#define BEHIND 0x30000010        /* what belongs to one person stands on one plate */

extern UiScreen *gUiScreen;
extern DrawObjFull gPlayers[];
extern u32 gCharacterCount;
extern u8 gItemPopupOpen[], gItemPopupKind[];
extern u8 *gItemActionLists[];
extern u8 gItemPagePart[], gBoxPickEnded[], gItemRequestRow[], gItemMessageShown[], gBoxTargetRow[], gPlayerItemsHidden[];
void game_rebuild_menu_player_list(void);
void game_move_item_cursor(Menu *menu, s32 count, u8 *cursor);
void refresh_player_ui_status_bytes(s32 player);
void fill_item_cell_text(ItemSlot *slot, InvCell *out);
void request_bank_zero_sound_event_two(void);
void draw_item_icon_entry(s32 unused, s32 x, s32 y, u8 *cell, s32 unused2, s32 mode);
void group_begins(s32 from_x, s32 from_y, s32 to_x, s32 to_y, s32 percent);     /* drawing/renderer.c */
void group_ends(void);
void icons_are_smaller(s32 from_x, s32 from_y, s32 to_x, s32 to_y, s32 percent); /* port/drawing/menu_pictures.c; 100: as they are */

static s32 crowded;

s32 page_is_crowded(void) { return crowded; }

/* Who is in the room, the player first. More than the disc's four places: the page changes. */
void rebuild_menu_player_list(void) {
    s32 i, count = 1;

    for (i = 0; i < (s32)gCharacterCount; i++) {
        count += i != gGame.playerNo && gPlayers[i].room == gOptions.room;
    }
    crowded = count > OF_THE_DISC && get_session_mode_byte() == 0;
    for (i = OF_THE_DISC; i < PANELS; i++) {
        gUiScreen->players[i] = NOBODY;
    }
    if (!crowded) {
        game_rebuild_menu_player_list();
        return;
    }
    count = 0;
    gUiScreen->players[count++] = gGame.playerNo;
    for (i = 0; i < (s32)gCharacterCount; i++) {
        if (i != gGame.playerNo && gPlayers[i].room == gOptions.room) {
            gUiScreen->players[count++] = i;
        }
    }
    for (i = 0; i < count; i++) {
        refresh_player_ui_status_bytes(gUiScreen->players[i]);
    }
    for (; i < OF_THE_DISC; i++) {
        gUiScreen->players[i] = NOBODY;
    }
}

/* Eight places, for a knapsack, or for what somebody left who is out of the game and had more than four things */
static s32 has_two_blocks(s32 panel) {
    s32 player = gUiScreen->players[panel], i, more = gPlayers[player].character == CHARACTER_YOKO;

    for (i = POCKETS; i < 2 * POCKETS; i++) {
        more |= gUiScreen->items[player][i].present;
    }
    return gUiScreen->itemCount[player] > POCKETS && more;
}

s32 crowd_places(s32 panel) { return has_two_blocks(panel) ? 2 * POCKETS : POCKETS; }

/* Two blocks take the room of two people, so they come last, side by side in one row. `wide`: there was room for that */
static s32 slot_of(s32 panel, s32 *wide) {
    enum { SLOTS = 2 * IN_A_ROW };
    s32 i, slot = 0;

    *wide = has_two_blocks(panel);
    for (i = 1; i < (*wide ? PANELS : panel); i++) {
        slot += gUiScreen->players[i] != NOBODY && !has_two_blocks(i);
    }
    for (i = 1; *wide && i <= panel; i++) {
        if (!has_two_blocks(i)) {
            continue;
        }
        slot += slot % IN_A_ROW == IN_A_ROW - 1 && slot + 2 < SLOTS;
        if (i == panel) {
            *wide = slot + 2 <= SLOTS;
        } else {
            slot += slot + 2 <= SLOTS ? 2 : 1;
        }
    }
    return slot;
}

void crowd_box(s32 panel, s16 *x, s16 *y, s16 *width, s16 *height) {
    s32 wide, slot = slot_of(panel, &wide);

    *x = LEFT + slot % IN_A_ROW * ACROSS;
    *y = TOP + slot / IN_A_ROW * DOWN;
    *width = BOX_WIDTH + (wide ? ACROSS : 0);
    *height = BOX_HEIGHT;
}

static s32 size_of(s32 panel) {
    s32 wide;

    slot_of(panel, &wide);
    return has_two_blocks(panel) && !wide ? SQUEEZED_SIZE : PANEL_SIZE;
}

/* The second four places stand beside the first four, not below them. */
static void block_place(s32 panel, s32 block, s16 *x, s16 *y) {
    s16 width, height;

    crowd_box(panel, x, y, &width, &height);
    *x += block * FRAME * size_of(panel) / 100;
    *y += NAME_HEIGHT;
}

void crowd_pocket(s32 panel, s32 pocket, PocketPlace *place) {
    const InvCell *thing = gUiScreen->items[gUiScreen->players[panel]];
    s32 cell = 0, i, size = size_of(panel);

    for (i = 0; i < pocket; i++) {
        cell += thing[i].present & LARGE ? 2 : 1;
    }
    block_place(panel, cell / POCKETS, &place->x, &place->y);
    place->x += (cell % 2) * FRAME / 2 * size / 100;
    place->y += cell % POCKETS / 2 * FRAME / 2 * size / 100;
    place->width = (thing[pocket].present & LARGE ? FRAME : FRAME / 2) * size / 100;
    place->height = FRAME / 2 * size / 100;
}

static void piece(const UiSprite *from, u32 colour) {
    UiSprite s = *from;

    draw_ui_sprites(&s, 1, colour);
}

static void plate(s32 x, s32 y, s32 width, s32 height, u32 colour) {
    UiSprite s = {0};

    s.kind = BOX;
    s.x = x;
    s.y = y;
    s.w = width;
    s.h = height;
    draw_ui_sprites(&s, 1, colour);
}

/* The frame round one pocket, as the page lights it: from the frame of the four pockets the corner that is this one's */
void light_crowd_pocket(s32 panel, s32 pocket, u32 colour) {
    s16 x, y;

    block_place(panel, pocket / POCKETS, &x, &y);
    group_begins(0, 0, x, y, size_of(panel));
    piece(&D_006FECA0[pocket % POCKETS], colour);
    group_ends();
}

/* An icon goes one of two ways to the screen, by where its picture comes from: at once, or with the page's list of icons. `x`, `y`: the pocket's corner */
static void draw_icon(InvCell *cell, s32 x, s32 y, s32 size, s32 edge) {
    group_begins(0, 0, x, y, size);
    icons_are_smaller(0, 0, x, y, size);
    draw_item_icon_entry(0, edge, edge, (u8 *)cell, 0, 1);
    icons_are_smaller(0, 0, 0, 0, 100);
    group_ends();
}

/* The list of what can be done lies over the last boxes of the upper row. The icons would come out on top of it. */
static s32 is_under_list(const PocketPlace *place) {
    enum { LEFT_EDGE = 392, UPPER = 92, LINE = 24 };
    const u8 *line = gItemPopupOpen[0] != 0 ? gItemActionLists[gItemPopupKind[0]] : NULL;
    s32 lines = 0;

    while (line != NULL && line[lines] != 0xFF) {
        lines++;
    }
    return lines > 0 && place->x + place->width > LEFT_EDGE && place->y + place->height > UPPER && place->y < UPPER + LINE * lines + EDGE;
}

static void draw_own_thing(s32 player, s32 x, s32 y) {
    u8 id = gPlayers[player].extraItems[0];
    UiSprite frame = {0};
    PocketPlace at;
    InvCell cell;

    frame.id = SLOT_FRAME;
    frame.w = frame.h = SLOT_SIZE;
    group_begins(0, 0, x, y, OWN_SIZE);
    plate(EDGE, EDGE, SLOT_SIZE - 2 * EDGE, SLOT_SIZE - 2 * EDGE, BLUE);
    draw_ui_sprites(&frame, 1, -1);
    group_ends();
    if (id == 0) {
        return;
    }
    memset(&cell, 0, sizeof cell);
    fill_item_cell_text(&gRoomItems[id], &cell);
    cell.present = 1;
    at.x = x;
    at.y = y;
    at.width = at.height = SLOT_SIZE * OWN_SIZE / 100;
    if (!is_under_list(&at)) {
        draw_icon(&cell, x, y, OWN_SIZE, 2 * EDGE);
    }
}

void draw_crowd_box(s32 panel) {
    s32 player = gUiScreen->players[panel], size = size_of(panel), blocks = crowd_places(panel) / POCKETS, count = pockets_shown(panel);
    s16 x, y, width, height;
    s32 i, k;

    crowd_box(panel, &x, &y, &width, &height);
    plate(x, y, width, height, BEHIND);
    group_begins(0, 0, x, y, NAME_SIZE);
    draw_card(player, 0, 0, CARD_SOLID);
    group_ends();
    for (i = 0; i < blocks; i++) {
        s16 left, top;

        block_place(panel, i, &left, &top);
        group_begins(0, 0, left, top, size);
        plate(EDGE, EDGE, FRAME - 2 * EDGE, FRAME - 2 * EDGE, BLUE);
        for (k = 0; k < POCKETS; k++) {
            piece(&D_006FEBC0[k], -1);
        }
        group_ends();
    }
    for (i = 0; i < count; i++) {
        InvCell *thing = &gUiScreen->items[player][i];
        PocketPlace place;

        if (!thing->present) {
            continue;
        }
        crowd_pocket(panel, i, &place);
        if (!is_under_list(&place)) {
            draw_icon(thing, place.x, place.y, size, ICON_EDGE + EDGE);
        }
    }
    if (!gPlayerItemsHidden[player]) {
        draw_own_thing(player, x + (size == PANEL_SIZE ? blocks : 1) * FRAME * PANEL_SIZE / 100, y + OWN_Y);
    }
    if (player != gUiScreen->sel) {
        return;
    }
    if (gItemPagePart[0] != 1 && gBoxPickEnded[0] != 0 && gItemRequestRow[0] < count) {
        light_crowd_pocket(panel, gItemRequestRow[0], -1);
    }
}

/* The lit square of the page's background, which the disc puts on the pocket that is chosen */
void place_chosen_cell(s16 *x, s16 *y, s16 *width, s16 *height) {
    PocketPlace place;
    s32 panel;

    if (!crowded || gUiScreen->sel == gGame.playerNo) {
        return;
    }
    for (panel = 1; panel < PANELS && gUiScreen->players[panel] != gUiScreen->sel; panel++) {
    }
    if (panel == PANELS) {
        return;
    }
    crowd_pocket(panel, gItemRequestRow[0], &place);
    *x = place.x + 2;
    *y = place.y + 2;
    *width = place.width - 4;
    *height = place.height - 4;
}

/* ---- The keys: to the nearest place that way, whosever it is ---- */

static s32 distance(const PocketPlace *from, const PocketPlace *to, s32 way) {
    enum { UP = 1, DOWN_KEY = 2, LEFT_KEY = 4, ASIDE = 3, FAR = 100000 };
    s32 across = (to->x + to->width / 2) - (from->x + from->width / 2), down = (to->y + to->height / 2) - (from->y + from->height / 2);
    s32 along = way == UP ? -down : way == DOWN_KEY ? down : way == LEFT_KEY ? -across : across;
    s32 aside = way == UP || way == DOWN_KEY ? across : down;

    aside = aside < 0 ? -aside : aside;
    return along <= EDGE || aside > 2 * along + CELL ? FAR : along + ASIDE * aside;
}

void move_item_cursor(Menu *menu, s32 count, u8 *cursor) {
    enum { WAYS = 0xF, DOWN_KEY = 2, FAR = 100000 };
    s32 way = menu->repeat & WAYS, me = 0, panel, pocket, best = FAR, best_panel = 0, best_pocket = 0;
    PocketPlace from, to;

    if (!crowded || cursor != &gItemCursor.item || menu->part != PART_ITEMS || menu->partStep != AT_CURSOR || way == 0 || (way & (way - 1)) != 0) {
        game_move_item_cursor(menu, count, cursor);
        return;
    }
    while (me < PANELS - 1 && gUiScreen->players[me] != gUiScreen->sel) {
        me++;
    }
    pocket_place(me, *cursor, &from);
    for (panel = 0; panel < PANELS; panel++) {
        s32 shown = gUiScreen->players[panel] != NOBODY ? pockets_shown(panel) : 0;

        for (pocket = 0; pocket < shown; pocket++) {
            s32 far;

            if (panel == me && pocket == *cursor) {
                continue;
            }
            pocket_place(panel, pocket, &to);
            far = distance(&from, &to, way);
            if (far < best) {
                best = far;
                best_panel = panel;
                best_pocket = pocket;
            }
        }
    }
    if (way == DOWN_KEY && me == 0 && best_panel != 0) {
        best = FAR;                              /* below the player's own pockets is the own thing */
    }
    if (best == FAR) {
        if (way != DOWN_KEY || me != 0) {
            menu->pressed &= ~WAYS;              /* the edge of the page: the disc would go on to the next person */
        }
        return;
    }
    gUiScreen->sel = gUiScreen->players[best_panel];
    *cursor = best_pocket;
    menu->pressed &= ~WAYS;
    request_bank_zero_sound_event_two();
}
