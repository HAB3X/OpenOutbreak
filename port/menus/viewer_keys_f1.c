/* The keys at a picture of the collection at full size, in one row as the other menus have it. The disc shows none here. */
#include "common.h"
#include "menus_collection_types.h"
#include "port/menus/menus.h"

extern MenuFont gCollectionFonts[];
void draw_collection_layout_sprites(MenuText *t, MenuFont *font, s32 n, u32 color);
void game_draw_record_page_fraction(void *m);
s32 shows_as_on_disc(void);             /* platform/player.c */

/* The signs are made in place of the disc's L1 R1 and cross (english/file1/pictures.toml); where they are asked for tells the two rows apart. */
enum { CROSS = 71, SHOULDER_BUTTONS = 73, PAGE_X = 100, BACK_X = 500, TOP_ROW = 4, BOTTOM_Y = 426, TOP_Y = 66, AROUND = 2, KEYS_WIDTH = 32, KEYS_HEIGHT = 17, KEY = 16 };
enum { FIRST_SCENARIO_PAGE = 42 };      /* the photographs with text begin at this picture */

typedef struct CollectionPicture { u8 unk0[0x24]; s16 picture; } CollectionPicture;

static s32 is_scenario_page(void *m) { return ((CollectionPicture *)m)->picture >= FIRST_SCENARIO_PAGE; }

static void draw_key(s32 picture, s32 x, s32 y, s32 width, s32 height) {
    MenuText sign;

    sign.id = picture;
    sign.kind = 0;
    sign.flip = 0;
    sign.x = x;
    sign.y = y;
    sign.w = width;
    sign.h = height;
    draw_collection_layout_sprites(&sign, gCollectionFonts, 1, -1);
}

/* The game draws the number of the page at every picture. The pages about the scenarios have their English at the bottom, so there the row stands at
   the top. */
void draw_record_page_fraction(void *m) {
    s32 row = is_scenario_page(m) ? TOP_ROW : 0;
    s32 y = is_scenario_page(m) ? TOP_Y : BOTTOM_Y;

    game_draw_record_page_fraction(m);
    if (!shows_as_on_disc()) {
        draw_key(SHOULDER_BUTTONS, PAGE_X + row, y, KEYS_WIDTH, KEYS_HEIGHT);
        draw_key(CROSS, BACK_X + row, y, KEY, KEY);
    }
}

/* The mouse on the two signs */
void find_viewer_keys(void *m) {
    s32 row = is_scenario_page(m) ? TOP_ROW : 0;
    s32 y = (is_scenario_page(m) ? TOP_Y : BOTTOM_Y) - AROUND;

    point_words(PAGE_X + row - AROUND, y, KEYS_WIDTH + 2 * AROUND, KEYS_HEIGHT + 2 * AROUND, POINT_BUTTON, PAD_RIGHT);
    point_words(BACK_X + row - AROUND, y, KEY + 2 * AROUND, KEY + 2 * AROUND, POINT_BUTTON, PAD_CROSS);
}
