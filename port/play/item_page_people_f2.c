/* The item page with more than three others in the room. It has three places beside the player's own. They then show a part of the row of people, and
   choosing the next one at its end moves the row on. An arrow at a side says that there are more. */
#include "game.h"
#include "object.h"
#include "options.h"
#include "inventory_ui_screen.h"
#include "menu_draw_player_items_f1_decls.h"
#include "port/play/item_page_people.h"

enum { OTHERS_SHOWN = 3, NOBODY = 0xFF, PLACES = 8, RIGHT = 8 };
enum { ARROW = 0x36, MIRRORED = 1, ARROW_SIZE = 16, LEFT_X = 12, RIGHT_X = 384, ARROW_Y = 136 };   /* the arrow of the file reader's pages */

extern u32 gCharacterCount;
void game_rebuild_menu_player_list(void);
s32 game_find_next_listed_player(u16 buttons);
void refresh_player_ui_status_bytes(s32 player);

static u8 people[PLACES];                    /* the player, then everybody else in the room */
static s32 people_here, first_shown;         /* first_shown: of the others, the one in the first place. `count` is a name of the game's own, and would lie there */

static s32 has_more(void) { return gCharacterCount > OTHERS_SHOWN + 1; }

static void list_people(void) {
    s32 i;

    people_here = 0;
    people[people_here++] = gGame.playerNo;
    for (i = 0; i < (s32)gCharacterCount; i++) {
        if (i != gGame.playerNo && gPlayers[i].active != 0 && gPlayers[i].room == gOptions.room) {
            people[people_here++] = i;
        }
    }
}

static s32 place_of(s32 player) {
    s32 i;

    for (i = 0; i < people_here; i++) {
        if (people[i] == player) {
            return i;
        }
    }
    return 0;
}

void rebuild_menu_player_list(void) {
    s32 chosen, i;

    if (!has_more()) {
        game_rebuild_menu_player_list();
        return;
    }
    list_people();
    chosen = place_of(gUiScreen->sel) - 1;
    if (chosen >= 0) {                       /* the row follows the one chosen */
        first_shown = chosen < first_shown ? chosen : chosen >= first_shown + OTHERS_SHOWN ? chosen - OTHERS_SHOWN + 1 : first_shown;
    }
    if (first_shown > people_here - 1 - OTHERS_SHOWN) {
        first_shown = people_here - 1 > OTHERS_SHOWN ? people_here - 1 - OTHERS_SHOWN : 0;
    }
    gUiScreen->players[0] = gGame.playerNo;
    for (i = 0; i < OTHERS_SHOWN; i++) {
        gUiScreen->players[1 + i] = 1 + first_shown + i < people_here ? people[1 + first_shown + i] : NOBODY;
    }
    for (i = 0; i <= OTHERS_SHOWN; i++) {
        if (gUiScreen->players[i] != NOBODY) {
            refresh_player_ui_status_bytes(gUiScreen->players[i]);
        }
    }
}

s32 find_next_listed_player(u16 buttons) {
    if (!has_more()) {
        return game_find_next_listed_player(buttons);
    }
    if (people_here < 2) {
        return -1;
    }
    return people[(place_of(gUiScreen->sel) + (buttons & RIGHT ? 1 : people_here - 1)) % people_here];
}

static void draw_arrow(s32 mirrored, s32 x) {
    UiSprite s = {0};

    s.id = ARROW;
    s.flip = mirrored;
    s.x = x;
    s.y = ARROW_Y;
    s.w = s.h = ARROW_SIZE;
    draw_ui_sprites(&s, 1, -1);
}

void draw_people_arrows(void) {
    if (!has_more()) {
        return;
    }
    if (first_shown > 0) {
        draw_arrow(0, LEFT_X);
    }
    if (1 + first_shown + OTHERS_SHOWN < people_here) {
        draw_arrow(MIRRORED, RIGHT_X);
    }
}
