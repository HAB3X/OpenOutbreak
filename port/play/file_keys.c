/* The keys under an open file, in a row as the map has it. The disc shows none here. */
#include "object.h"
#include "inventory_ui_screen.h"
#include "menus_inventory_map_and_files_types.h"
#include "port/menus/menus.h"
#include "port/play/play.h"

extern UiScreen *gUiScreen;
void game_draw_file_text_page(void);
void draw_ui_sprites(UiSprite *list, s32 count, s32 colour);
s32 shows_as_on_disc(void);                     /* platform/player.c */
void file_row_has(s32 pages);                   /* platform/english.c */

/* The signs are made in place of two of the disc's words for the map (english/file1/pictures.toml); where they are asked for tells them apart. */
enum { WORD_BACK = 0x82, WORD_CHOOSE = 0x84, PAGE_X = 200, BACK_X = 500, WIDTH = 76, HEIGHT = 16, AROUND = 2 };

static void draw_key(s32 picture, s32 x) {
    UiSprite sign;

    sign.id = picture;
    sign.kind = 0;
    sign.flip = 0;
    sign.x = x;
    sign.y = MAP_SIGNS_Y;
    sign.w = WIDTH;
    sign.h = HEIGHT;
    draw_ui_sprites(&sign, 1, -1);
}

void draw_file_text_page(void) {
    game_draw_file_text_page();
    if (shows_as_on_disc()) {
        return;
    }
    file_row_has(gUiScreen->pageCount > 1);
    if (gUiScreen->pageCount > 1) {
        draw_key(WORD_CHOOSE, PAGE_X);
    }
    draw_key(WORD_BACK, BACK_X);
}

/* The mouse on the two signs */
void find_file_keys(void) {
    if (gUiScreen->pageCount > 1) {
        point_words(PAGE_X - AROUND, MAP_SIGNS_Y - AROUND, WIDTH + 2 * AROUND, HEIGHT + 2 * AROUND, POINT_BUTTON, PAD_RIGHT);
    }
    point_words(BACK_X - AROUND, MAP_SIGNS_Y - AROUND, WIDTH + 2 * AROUND, HEIGHT + 2 * AROUND, POINT_BUTTON, PAD_CROSS);
}
