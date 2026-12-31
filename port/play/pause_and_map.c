/* The disc's pause menu (files_and_map_3.c, update_options_screen), and the mouse on the map (map_screen_control.c). */
#include "options.h"
#include "object.h"
#include "game.h"
#include "inventory_ui_screen.h"
#include "port/menus/menus.h"
#include "port/play/play.h"
#include "port/text/lines.h"
#include "input/stick_ways.h"

extern MapView *gMapDefinition;
s32 Map_IsLevelShown(s32 group);

enum { ROW_QUIT = 9, ROW_CLOSING = 11 };                                        /* Menu.row */

/* Our own page PAUSE has its places itself (pages/). The disc's page comes only in original mode, where there is no mouse; so it only says its name. */
static s32 asks_to_quit(void) {
    return gMenu.row == ROW_QUIT && gMenu.phase == 1;
}

s32 find_pause(void) {
    if (gMenu.open != 4 || gMenu.step != 1 || gMenu.row == ROW_CLOSING) {
        return 0;
    }
    point_menu(asks_to_quit() ? PAUSE_QUESTION : PAUSE_MENU, MENU_READY, 0, 0, 0);
    return 1;
}

/* From the quit question back to the menu, and from the menu back to play. */
s32 back_from_pause(void) {
    return asks_to_quit() ? PAD_CROSS : PAD_SELECT;
}

/* Whether the keys for another floor have one to show, by the game's own rule: of this part of the map, and seen or on a plan that was found. */
s32 has_other_floor(void) {
    s32 i;

    for (i = 0; i < gMapDefinition->floorCount; i++) {
        if (i != gMapDefinition->floor && gMapDefinition->group[i] == gMapDefinition->shownGroup && Map_IsLevelShown(gMapDefinition->group[i])) {
            return 1;
        }
    }
    return 0;
}

/* The row of keys under the map (map_layout.c). The map itself is moved by dragging it, and its size changed by the wheel (input/input.c). */
s32 find_map(void) {
    enum { AROUND_SIGN = 2, HEIGHT = 20 };

    if (gMenu.open != 2 || gMapDefinition->quick) {
        return 0;
    }
    point_menu(PLAY_MAP, MENU_READY, 0, 0, 0);
    point_words(MAP_BACK_X - AROUND_SIGN, MAP_SIGNS_Y - AROUND_SIGN, 90, HEIGHT, POINT_BUTTON, PAD_CROSS);
    if (gMapDefinition->nused > 1) {
        point_words(MAP_LEVEL_X - AROUND_SIGN, MAP_SIGNS_Y - AROUND_SIGN, 90, HEIGHT, POINT_BUTTON, PAD_CIRCLE);
    }
    if (has_other_floor()) {
        point_words(MAP_FLOOR_X - AROUND_SIGN, MAP_SIGNS_Y - AROUND_SIGN, 90, HEIGHT, POINT_BUTTON, PAD_R1);
    }
    return 1;
}
