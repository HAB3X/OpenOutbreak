/* The key for the pause menu opens our own page PAUSE (pages/pause.c) where the disc has its OPTIONS page. The game's menu is open underneath, at
   its last row, and stands still; so play waits as it does on the disc. In original mode, and for a script, the disc's page comes. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "inventory_ui_screen.h"
#include "port/menus/pointer.h"
#include "port/play/photo.h"
#include "port/play/play.h"

void game_update_options_screen(void);
void game_draw_options_screen(void);
void close_status_menu(void);
void load_item_message_files(s32 mode);
void request_bank_zero_sound_event_zero(void);
void request_bank_zero_sound_event_one(void);
void request_bank_zero_sound_event_two(void);
void request_bank_twelve_sound_by_event(s32 id);

enum { ROW_QUITTING = 11, QUIT_WAITS = 10 };        /* Menu.row: the game leaves the scenario when Menu.phase has counted down */

static s32 is_ours;                                 /* the page that is open; settled when it opens */

/* The disc takes the virus meter away while its menu is open. Online the game goes on behind the page, so ours keeps it: when it was up, and from 95% on. */
#define METER_SHOWS_FROM 95.0f
static s32 meter_was_up;
f32 Player_GetVirusPercent(void);
void Inventory_DrawVirusPercent(void);

void update_options_screen(void) {
    if (gMenu.step == 0) {
        is_ours = our_pages_open();
        meter_was_up = gGame.unkB0;
        if (is_ours) {
            pages_open_pause();
        }
    }
    if (!is_ours || gMenu.step == 0 || gMenu.row == ROW_QUITTING) {
        game_update_options_screen();
        return;
    }
    switch (pages_end()) {
    case PAGES_DONE:
        close_status_menu();
        gGame.mapOpen = 0;
        load_item_message_files(0);
        break;
    case PAGES_QUIT_PLAY:
        gMenu.row = ROW_QUITTING;
        gMenu.phase = QUIT_WAITS;
        break;
    }
}

/* The game draws it only while nothing makes it wait, and offline an open menu does. So that note is off for the time of the drawing. */
static void draw_meter(void) {
    u8 waits = gGame.mapOpen;

    if (meter_was_up || Player_GetVirusPercent() >= METER_SHOWS_FROM) {
        gGame.mapOpen = 0;
        Inventory_DrawVirusPercent();
        gGame.mapOpen = waits;
    }
}

/* The moving haze under the menu would lie over the picture that the player takes. */
void game_draw_menu_backdrop(void);
void draw_menu_backdrop(void) {
    if (!photo_is_on()) {
        game_draw_menu_backdrop();
    }
}

void draw_options_screen(void) {
    if (is_ours) {
        pages_draw();
        if (!photo_is_on()) {
            draw_meter();
        }
    } else {
        game_draw_options_screen();
    }
}

/* The game's own sounds for its menus: PageSound of pages/pages.h. The title's menus have theirs in another bank. */
void our_page_sound(s32 sound) {
    static const u8 at_the_title[] = {2, 4, 1};

    if (!play_runs()) {
        request_bank_twelve_sound_by_event(at_the_title[sound]);
    } else if (sound == 0) {
        request_bank_zero_sound_event_two();
    } else if (sound == 1) {
        request_bank_zero_sound_event_zero();
    } else {
        request_bank_zero_sound_event_one();
    }
}
