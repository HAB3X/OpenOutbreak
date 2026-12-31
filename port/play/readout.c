/* What the player wants to see all the time in play, each by its own switch: the health card, the weapon in hand and the virus gauge, which are one block, and how
   the allies are, which is another. They are the pieces the inventory is made of. platform/blocks.c says where a block stands; here each begins at 0, 0. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "item.h"
#include "inventory_ui_screen.h"
#include "fade_decls.h"
#include "menu_draw_player_items_f1_decls.h"
#include "port/drawing/renderer.h"
#include "port/play/comfort.h"
#include "port/play/crowd_page.h"
#include "port/play/play.h"
#include "input/mode.h"

extern Menu gMenu;
extern DrawObjFull gPlayers[];
extern ItemSlot gRoomItems[];
extern u8 gMenuPlayerHealth[], gMenuPlayerIcon[];
s32 rescache_lookup_current(s32 id);
void refresh_player_ui_status_bytes(s32 player);
void Inventory_DrawVirusPercent(void);
void update_files_background_tint(void);
void load_item_message_files(s32 which);
s32 find_npc_model_name_index(s32 id);
char *get_alternate_character_name(s32 n);
void set_active_font_draw_order(s32 order);
void set_active_font_palette_index(s32 index);
extern u32 gVirusMax[];
void fill_item_cell_text(ItemSlot *slot, InvCell *out);
s32 item_shows_count(u32 flags, u16 content);
void draw_item_picture(s32 row, s32 palette, s32 x, s32 y, s32 size, s32 side);        /* port/drawing/menu_pictures.c */

#define PLAIN 0xFFFFFFFF
#define CARD_COLOURS D_006FEB40

/* Numbers of the menu's pictures */
enum { FIRST_COUNT_DIGIT = 0x65, SLOT_FRAME = 3, CARD_FRAME = 8, NAMES = 0x19, HEARTS = 0x75, LAST_HEART = 0x78,
       CONDITIONS = 0x46 };
enum { BETWEEN = 4, CARD_WIDTH = 112, CARD_HEIGHT = 40, SLOT = 56, GAUGE_WIDTH = 104, GAUGE_HEIGHT = 96 };

static void picture(s32 id, s32 x, s32 y, s32 width, s32 height, u32 colour) {
    UiSprite s = {0};

    s.id = id;
    s.x = x;
    s.y = y;
    s.w = width;
    s.h = height;
    draw_ui_sprites(&s, 1, colour);
}

/* A picture in its own size */
static void picture_as_it_is(s32 id, s32 x, s32 y, u32 colour) { picture(id, x, y, gMenuIcons[id].w, gMenuIcons[id].h, colour); }

static void draw_count(s32 count, s32 right, s32 bottom) {
    enum { WIDTH = 10, HEIGHT = 16 };
    char text[12];
    s32 length, i;

    sprintf(text, "%d", count);
    length = strlen(text);
    for (i = 0; i < length; i++) {
        picture(FIRST_COUNT_DIGIT + text[i] - '0', right - (length - i) * WIDTH, bottom - HEIGHT, WIDTH, HEIGHT, PLAIN);
    }
}

/* A long weapon is drawn half as large, so that it fits the one pocket. Empty hands leave the pocket empty. */
static void draw_weapon(s32 x, s32 y) {
    enum { FRAME = 64, FRAME_EDGE = 4, EDGE = 4, ICON = 48, NO_PICTURE = 0xFF };
    u8 id = gPlayers[gGame.playerNo].handItem;
    const ItemPictureRef *icon;
    InvCell cell;
    s32 i;

    picture(SLOT_FRAME, x - FRAME_EDGE, y - FRAME_EDGE, FRAME, FRAME, PLAIN);
    if (id == 0) {
        return;
    }
    memset(&cell, 0, sizeof cell);
    fill_item_cell_text(&gRoomItems[id], &cell);
    icon = (const ItemPictureRef *)cell.icon;
    if (icon != NULL && icon->picture != NO_PICTURE && cell.fromScene == 0) {
        s32 cells = icon->extraCells + 1, size = ICON / cells;

        for (i = 0; i < cells; i++) {
            draw_item_picture(icon->picture + i, icon->palette, x + EDGE + i * size, y + EDGE + (ICON - size) / 2, size, IN_THE_MIDDLE);
        }
    }
    if (item_shows_count(cell.flags, cell.content)) {
        draw_count(cell.count, x + SLOT - EDGE - 2, y + SLOT - EDGE);
    }
}

/* The card over the pockets: the name, how the character is in a word and a colour, and the dot */
static u32 faded(u32 colour, s32 solid);
enum { FADES_FOR = CARD_SOLID };         /* the steps of a card or line that goes away: `solid` counts them */
void draw_card(s32 who, s32 x, s32 y, s32 solid) {
    u32 plain = faded(PLAIN, solid);
    enum { BOX = 1 };
    UiSprite back = {0};
    s32 heart;

    refresh_player_ui_status_bytes(who);
    back.kind = BOX;
    back.x = x + 6;
    back.y = y + 4;
    back.w = 98;
    back.h = 24;
    draw_ui_sprites(&back, 1, faded(CARD_COLOURS[gMenuPlayerIcon[who]], solid));
    picture_as_it_is(CARD_FRAME, x, y, plain);
    if (gPlayers[who].npcModel == 0) {
        picture_as_it_is(NAMES + gPlayers[who].character, x + 8, y + 4, plain);
    }
    heart = HEARTS + gMenuPlayerHealth[who];
    picture(heart > LAST_HEART ? LAST_HEART : heart, x + 85, y + 16, 16, 16, plain);
    picture_as_it_is(CONDITIONS + gMenuPlayerIcon[who], x + 8, y + 19, plain);
}

/* How far the virus is, in the gauge's small numbers: "12.3%" */
enum { DIGIT = 10, PERCENT_WIDTH = 5 * DIGIT };
static void draw_percent(s32 who, s32 right, s32 y, u32 colour) {
    enum { HEIGHT = 16, FIRST_DIGIT = 0x26, POINT = 0x30, PERCENT = 0x31, ALL = 1000 };
    char text[12];
    s32 tenths = (s32)(1000.0f * (f32)(u32)gPlayers[who].virus / (f32)gVirusMax[gPlayers[who].character]);
    s32 i, x;

    if (tenths >= ALL) {
        sprintf(text, "100");
    } else {
        sprintf(text, "%d.%d", tenths / 10, tenths % 10);
    }
    x = right - (strlen(text) + 1) * DIGIT;
    for (i = 0; text[i] != 0; i++) {
        picture(text[i] == '.' ? POINT : FIRST_DIGIT + text[i] - '0', x + i * DIGIT, y, DIGIT, HEIGHT, colour);
    }
    picture(PERCENT, x + i * DIGIT, y, DIGIT, HEIGHT, colour);
}

/* ---- The allies --------------------------------------------------------------------------------------------------------------------- */

enum { PEOPLE = 8, CARDS = 3, LINE_HEIGHT = 18, LINE_WIDTH = 142, SHOWS_FOR = 120 };   /* up to CARDS allies have the item page's cards */

/* What was last seen of each, and for how many steps more the list shows them */
static struct { u8 character, state; u16 hp; s32 tenth; s32 left; } seen_of[PEOPLE];

static s32 is_ally(s32 who) { return who != gGame.playerNo && gPlayers[who].active; }

/* Something is wrong for as long as it lasts, or has just become worse. */
static void look_at_ally(s32 who) {
    enum { IS_HELD = 5, DYING = 8, VIRUS_STEPS = 10, UNHURT = 0 };
    static const u8 GRAVE[] = {0, 1, 2, 3, 4, 4, 5};             /* how bad each state's picture is; 4 and 5 are poison and bleeding, 6 is out */
    const DrawObjFull *ally = &gPlayers[who];
    s32 tenth = (s32)((f32)VIRUS_STEPS * (f32)(u32)ally->virus / (f32)gVirusMax[ally->character]);
    s32 state, worse;

    refresh_player_ui_status_bytes(who);
    state = gMenuPlayerIcon[who] < sizeof GRAVE ? GRAVE[gMenuPlayerIcon[who]] : UNHURT;
    worse = seen_of[who].character == ally->character + 1 && (ally->hp < seen_of[who].hp || state > seen_of[who].state || tenth > seen_of[who].tenth);
    if (worse || ally->act[0] == IS_HELD || (ally->status & DYING)) {
        seen_of[who].left = SHOWS_FOR;
    } else if (seen_of[who].left > 0) {
        seen_of[who].left--;
    }
    seen_of[who].character = ally->character + 1;
    seen_of[who].state = state;
    seen_of[who].hp = ally->hp;
    seen_of[who].tenth = tenth;
}

/* The same colour, so many FADES_FORths as solid */
static u32 faded(u32 colour, s32 solid) { return (colour & 0xFFFFFF) | ((colour >> 24) * solid / FADES_FOR) << 24; }

/* A special character has no picture of the name. */
static void write_name(s32 who, s32 x, s32 y, s32 solid) {
    enum { LETTER = 12, WHITE = 0x80 };
    s32 name = find_npc_model_name_index(gPlayers[who].npcModel - 1);

    if (name < 0) {
        return;
    }
    set_active_font_draw_order(-2);
    set_font_square_size(LETTER);
    set_active_font_palette_index(0);
    set_active_font_packed_rgba(0x808080 | WHITE * solid / FADES_FOR << 24);
    set_active_font_cursor_xy(x, y + 2);
    draw_text_at_cursor(get_alternate_character_name(name));
}

/* One thin line: the name on a plate in the colour of the state, the light, and the virus */
static void draw_line(s32 who, s32 y, s32 solid) {
    enum { BOX = 1, LIGHT = 14, LIGHT_X = 66, EDGE = 2 };
    u32 plain = faded(PLAIN, solid);
    UiSprite back = {0};
    s32 heart = HEARTS + gMenuPlayerHealth[who];

    back.kind = BOX;
    back.y = y;
    back.w = LINE_WIDTH;
    back.h = LINE_HEIGHT - EDGE;
    draw_ui_sprites(&back, 1, faded(CARD_COLOURS[gMenuPlayerIcon[who]], solid));
    if (gPlayers[who].npcModel == 0) {
        s32 name = NAMES + gPlayers[who].character;
        picture(name, 4, y, gMenuIcons[name].w, gMenuIcons[name].h, plain);
    } else {
        write_name(who, 4, y, solid);
    }
    picture(heart > LAST_HEART ? LAST_HEART : heart, LIGHT_X, y + 1, LIGHT, LIGHT, plain);
    draw_percent(who, LINE_WIDTH - EDGE, y, plain);
}

/* The others, one below the other, wherever they are. `everybody`: not only those for whom something changes. */
static void show_allies(s32 everybody) {
    s32 solid[PEOPLE], i, y, count = 0, shown = 0, apart, width;

    for (i = 0; i < PEOPLE; i++) {
        solid[i] = 0;
        if (is_ally(i)) {
            look_at_ally(i);
            solid[i] = everybody || seen_of[i].left > FADES_FOR ? FADES_FOR : seen_of[i].left;
            count++;
            shown += solid[i] > 0;
        }
    }
    if (count == 0) {
        return;
    }
    apart = count > CARDS ? LINE_HEIGHT : CARD_HEIGHT + BETWEEN;
    width = count > CARDS ? LINE_WIDTH : CARD_WIDTH + BETWEEN + PERCENT_WIDTH;
    block_begins(BLOCK_ALLIES, width, count * apart - (count > CARDS ? 0 : BETWEEN), 0, 0);         /* room for all, so that it keeps its place */
    if (block_shows(BLOCK_ALLIES)) {
        y = block_is_low(BLOCK_ALLIES) ? (count - shown) * apart : 0;
        for (i = 0; i < PEOPLE; i++) {
            if (solid[i] == 0) {
                continue;
            }
            if (count > CARDS) {
                draw_line(i, y, solid[i]);
            } else {
                draw_card(i, 0, y, solid[i]);
                draw_percent(i, width, y + 14, faded(PLAIN, solid[i]));
            }
            y += apart;
        }
    }
    block_ends();
}

/* Our own character's block: the card, the weapon and the gauge below each other, all at the edge that the block is near. */
static struct { s32 width, height, weapon_y, gauge_y; } you;

static void lay_out(void) {
    s32 y = comfort_now(COMFORT_HEALTH) ? CARD_HEIGHT + BETWEEN : 0;

    you.weapon_y = y;
    y += comfort_now(COMFORT_WEAPON) ? SLOT + BETWEEN : 0;
    you.gauge_y = y;
    y += comfort_now(COMFORT_VIRUS) ? GAUGE_HEIGHT + BETWEEN : 0;
    you.height = y - BETWEEN;
    you.width = comfort_now(COMFORT_HEALTH) ? CARD_WIDTH : comfort_now(COMFORT_VIRUS) ? GAUGE_WIDTH : SLOT;
}

static s32 at_the_edge(s32 width) { return (you.width - width) * (1 + block_side(BLOCK_YOU)) / 2; }

/* The game's own gauge: the glass with the virus in it, and the number. The game draws it at a fixed place, so it is that place which is moved. */
void game_Inventory_DrawVirusPercent(void);
static void draw_gauge(void) {
    enum { LEFT = 512, TOP = 328 };

    lay_out();
    block_begins(BLOCK_YOU, you.width, you.height, LEFT - at_the_edge(GAUGE_WIDTH), TOP - you.gauge_y);
    game_Inventory_DrawVirusPercent();
    block_ends();
}

/* The game shows its gauge for ten seconds when something has happened, and in the inventory. When the player has it always in view there is only the one: in play
   show_you draws it, and in a scene or behind our pause menu it comes up in the same place. */
void Inventory_DrawVirusPercent(void) {
    enum { PAGE_ITEMS = 1 };

    if (!comfort_now(COMFORT_VIRUS) || gMenu.open == PAGE_ITEMS || !play_runs()) {
        game_Inventory_DrawVirusPercent();
    } else if (!plays_now() && !blocks_are_arranged() && block_shows(BLOCK_YOU)) {
        draw_gauge();
    }
}

static void show_you(void) {
    lay_out();
    if (!block_shows(BLOCK_YOU)) {
        return;
    }
    block_begins(BLOCK_YOU, you.width, you.height, 0, 0);
    if (comfort_now(COMFORT_HEALTH)) {
        draw_card(gGame.playerNo, at_the_edge(CARD_WIDTH), 0, FADES_FOR);
    }
    if (comfort_now(COMFORT_WEAPON)) {
        draw_weapon(at_the_edge(SLOT), you.weapon_y);
    }
    block_ends();
    if (comfort_now(COMFORT_VIRUS)) {
        u8 waits = gGame.mapOpen;

        if (gGame.unkB0 == 0) {                 /* else the game does it just now */
            update_files_background_tint();     /* the more virus, the more of it floats in the glass */
        }
        gGame.mapOpen = 0;                      /* the page ARRANGE lies over a menu, and there the game would not draw it */
        draw_gauge();
        gGame.mapOpen = waits;
    }
}

/* The menu's pictures are there but while the map has their place. */
static s32 pictures_are_there(void) {
    s32 there = gOptions.unk45 == 1 && gGame.itemMessagesLoaded == 1;
    s32 i;

    for (i = 0; i < 4; i++) {
        gMenu.tex[i] = rescache_lookup_current(0x2600 + i);
        there = there && gMenu.tex[i] != 0;
    }
    return there;
}

/* In play alone: not in a scene, a menu or a question, nor while the picture is dark. File 1 has the menu's pictures there only after the first look
   at a menu; then they are asked for, as the game does for its gauge. */
static s32 is_wanted(void) {
    enum { WAIT = 30 };
    static s32 asked;

    if (!(comfort_now(COMFORT_VIRUS) || comfort_now(COMFORT_HEALTH) || comfort_now(COMFORT_WEAPON) || allies_shown() != ALLIES_OFF || allies_key_is_held()) || !(plays_now() || blocks_are_arranged())) {
        asked = 0;
        return 0;
    }
    if (pictures_are_there()) {
        return 1;
    }
    if (asked++ % WAIT == 0) {
        load_item_message_files(0);
    }
    return 0;
}

void show_readout(void) {
    if (!is_wanted()) {
        return;
    }
    if (comfort_now(COMFORT_VIRUS) || comfort_now(COMFORT_WEAPON) || comfort_now(COMFORT_HEALTH)) {
        show_you();
    }
    if (allies_shown() != ALLIES_OFF || allies_key_is_held()) {
        show_allies(allies_shown() == ALLIES_ALWAYS || allies_key_is_held() || blocks_are_arranged());
    }
}
