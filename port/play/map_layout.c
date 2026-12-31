/* The map's boxes and signs outside original mode. The disc has signs in the corners and in between, made for a controller's pictures. Here the
   floor and the room stand at the top, the box with the kinds of items near the bottom, and under it one row of keys, as the other menus have it.
   The row's signs are made in place of four of the disc's words (english/file1/pictures.toml), wherever these stand; here they get the row's height. */
#include "object.h"
#include "menus_inventory_map_and_files_types.h"
#include "map_view.h"
#include "port/play/play.h"

extern MapView *gMapDefinition;
void draw_ui_sprites(UiSprite *list, s32 count, s32 colour);
s32 shows_as_on_disc(void);                     /* platform/player.c */
void map_row_has(s32 floors, s32 levels);       /* platform/english.c */

/* The disc's pictures, by their numbers in its list (gMapSprites, gMapFloorSprites) */
enum {
    ARROW_UP = 0x34, ARROW_DOWN, ARROW_ACROSS, KEY_FRAME = 0x4D, STICK_R = 0x55, STICK_L, STICK_FRAME = 0x5E, NAME_R1 = 0x8B, NAME_L1,
    BUTTON_CLOSE = 0x18, BUTTON_LEVEL = 0x17, SIDE_LINE = 0x5B,
    WORD_SIZE = 0x32, WORD_MOVE = 0x33, WORD_CLOSE = 0x82, WORD_LEVEL = 0x84,
    ITEMS_END = 0x59, ITEMS_MIDDLE = 0x5A, FIRST_MARK = 0x5F, LAST_MARK = 0x63, FIRST_ITEM = 0x21, LAST_ITEM = 0x25,
    FIRST_FLOOR_BOX = 0x85, LAST_FLOOR_BOX = 0x8A
};
enum { RISE = 26, WIDER = 36, ROW_Y = MAP_SIGNS_Y, MIDDLE = 320, UNDER_ROOM = 88, ITEMS_TOP = 392, FLOOR_NAME_TOP = 368, NAME_LEFT = 44 };

s32 map_boxes_rise(void) { return shows_as_on_disc() ? 0 : RISE; }

/* The disc has a button left of the area's name; without it the name stands in the middle. */
s32 map_floor_name_left(void) { return shows_as_on_disc() ? 0 : NAME_LEFT; }

/* The cross's upright line runs over the map only: from under the room's box to above the items, or above the floor's name where there is one. */
s32 map_cross_top(void) { return shows_as_on_disc() ? 0 : UNDER_ROOM; }

s32 map_cross_bottom(void) {
    return shows_as_on_disc() ? 448 : gMapDefinition->nused > 1 ? FLOOR_NAME_TOP - RISE : ITEMS_TOP - RISE;
}

/* Puts one picture in its place; 0 when it is not drawn. */
s32 place_map_sprite(UiSprite *ui) {
    s32 id = ui->id;

    if (shows_as_on_disc()) {
        return 1;
    }
    switch (id) {
    case ARROW_UP: case ARROW_DOWN: case ARROW_ACROSS: case KEY_FRAME: case STICK_R: case STICK_L: case STICK_FRAME: case NAME_R1: case NAME_L1:
    case BUTTON_CLOSE: case BUTTON_LEVEL:
        return 0;
    case WORD_MOVE:
        ui->x = MAP_MOVE_X;
        ui->y = ROW_Y;
        map_row_has(has_other_floor(), gMapDefinition->nused > 1);
        return 1;
    case WORD_SIZE:
        ui->x = MAP_SIZE_X;
        ui->y = ROW_Y;
        return 1;
    case WORD_LEVEL:
        ui->x = MAP_LEVEL_X;
        ui->y = ROW_Y;
        return 1;
    case WORD_CLOSE:
        ui->x = MAP_BACK_X;
        ui->y = ROW_Y;
        if (has_other_floor()) {                /* the disc has only L1 and R1 for this, and no words */
            UiSprite floor = *ui;

            floor.id = WORD_LEVEL;
            floor.x = MAP_FLOOR_X;
            floor.w = MAP_SIGN_WIDTH;
            draw_ui_sprites(&floor, 1, -1);
        }
        return 1;
    case ITEMS_END:
        ui->x += ui->x < MIDDLE ? -WIDER : WIDER;
        break;
    case ITEMS_MIDDLE:
        ui->x -= WIDER;
        ui->w += 2 * WIDER;
        break;
    }
    if (id >= FIRST_FLOOR_BOX && id <= LAST_FLOOR_BOX) {
        ui->x -= NAME_LEFT;
    }
    if (id == ITEMS_END || id == ITEMS_MIDDLE || (id >= FIRST_MARK && id <= LAST_MARK) || (id >= FIRST_ITEM && id <= LAST_ITEM) ||
        (id >= FIRST_FLOOR_BOX && id <= LAST_FLOOR_BOX)) {
        ui->y -= RISE;
    }
    return 1;
}
