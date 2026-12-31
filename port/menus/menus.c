/* Which menu the mouse points at, and what the game is doing. input/ asks once a step, just before the game reads its controller. */
#include "task.h"
#include "menus_title_screen_types.h"
#include "menus_collection_f1_decls.h"
#include "input/mode.h"
#include "port/menus/menus.h"
#include "port/text/lines.h"
#include "port/play/play.h"

#define gTitleWork D_0023BE34
extern TitleWork *gTitleWork;
extern DemoScreenWork *gDemoWork;
void Title_RunTaskStep(Task *t);

enum { SCREENS_NONE, SCREENS_SAVE, SCREENS_TITLE, SCREENS_SELECT, SCREENS_OPTIONS, SCREENS_RECORDS, SCREENS_COLLECTION, SCREENS_KEYBOARD, SCREENS_PLAY, SCREENS_INVENTORY, SCREENS_PAUSE,
       SCREENS_QUESTION, SCREENS_OURS, SCREENS_CONVERT };
static s32 found;

static s32 title_runs(void) {
    return tcb_w[4].state != TASK_FREE && tcb_w[4].fn == Title_RunTaskStep && tcb_w[4].step == 1;
}

static void find_menu(void) {
    found = SCREENS_NONE;
    if (pages_are_up()) {
        pages_find();
        found = SCREENS_OURS;
    } else if (find_soft_keyboard()) {
        found = SCREENS_KEYBOARD;
    } else if (find_save_question()) {
        found = SCREENS_SAVE;
    } else if (play_runs()) {
        found = find_inventory() ? SCREENS_INVENTORY : find_pause() ? SCREENS_PAUSE : play_mode() == MODE_QUESTION ? SCREENS_QUESTION : SCREENS_PLAY;
        if (found == SCREENS_QUESTION) {
            find_question();
        }
        if (found == SCREENS_PLAY && !find_map() && !find_results() && play_mode() == MODE_SCENE) {
            point_menu(SCENE, MENU_READY, 0, 0, PAD_START);
        }
    } else if (!title_runs()) {
        point_menu(INTRO, MENU_READY, 0, 0, PAD_START);
    } else if (find_intro() || find_title_rows()) {
        found = SCREENS_TITLE;
    } else if (find_select_screen()) {
        found = SCREENS_SELECT;
    } else if (find_options()) {
        found = SCREENS_OPTIONS;
    } else if (find_records()) {
        found = SCREENS_RECORDS;
    } else if (find_collection()) {
        found = SCREENS_COLLECTION;
#ifdef VERSION_F2
    } else if (find_convert()) {
        found = SCREENS_CONVERT;
#endif
    }
}

/* Gives the places of the menu that is up, if one is. */
void port_find_menu(void) {
    forget_carried();
    find_menu();
    show_back_label(found == SCREENS_TITLE || found == SCREENS_SELECT || found == SCREENS_CONVERT ? point_menu_up() : 0);
}

void port_mark_item(s32 item) {
    switch (found) {
    case SCREENS_SAVE:
        mark_save_question(item);
        break;
    case SCREENS_TITLE:
        mark_title_row(item);
        break;
    case SCREENS_SELECT:
        mark_select_row(item);
        break;
    case SCREENS_OPTIONS:
        mark_option(item);
        break;
    case SCREENS_RECORDS:
        mark_record_kind(item);
        break;
    case SCREENS_COLLECTION:
        mark_collection(item);
        break;
#ifdef VERSION_F2
    case SCREENS_CONVERT:
        mark_convert(item);
        break;
#endif
    case SCREENS_KEYBOARD:
        mark_soft_key(item);
        break;
    case SCREENS_INVENTORY:
        mark_inventory(item);
        break;
    case SCREENS_QUESTION:
        mark_question(item);
        break;
    }
}

void port_drag_item(s32 item, s32 part) {
    switch (found) {
    case SCREENS_SELECT:
        drag_select_list(part);
        break;
    case SCREENS_RECORDS:
        drag_records(part);
        break;
    case SCREENS_COLLECTION:
        drag_collection(item, part);
        break;
    }
}

void port_scroll_list(s32 lines) {
    switch (found) {
    case SCREENS_SELECT:
        scroll_select_list(lines);
        break;
    case SCREENS_RECORDS:
        scroll_records(lines);
        break;
    case SCREENS_COLLECTION:
        scroll_collection(lines);
        break;
    case SCREENS_INVENTORY:
        scroll_inventory(lines);
        break;
    }
}

s32 scrolled(s32 first, s32 lines, s32 last) {
    s32 to = first + lines;

    return to < 0 || last <= 0 ? 0 : to > last ? last : to;
}

s32 dragged(s32 part, s32 last) {
    return last <= 0 ? 0 : (part * last + DRAG_WHOLE / 2) / DRAG_WHOLE;
}

/* Readies the menu for going back a step, and answers the buttons that do it: on most screens cross, as in the game. */
s32 port_back_buttons(void) {
    switch (found) {
    case SCREENS_SAVE:
        return back_from_save_question();
    case SCREENS_SELECT:
        return back_from_select_screen();
    case SCREENS_PAUSE:
        return back_from_pause();
    case SCREENS_QUESTION:
        return back_from_question();
    }
    return PAD_CROSS;
}

static s32 has_pages(void) {
#ifdef VERSION_F2
    return found == SCREENS_COLLECTION || (found == SCREENS_RECORDS && gDemoWork->record.step > 1);
#else
    return found == SCREENS_RECORDS ? gDemoWork->records.step > 1 : found == SCREENS_COLLECTION && gCollectionMenuState[1] == 2;
#endif
}

/* What port_find_menu found decides; it comes first. */
s32 port_input_mode(void) {
    if (found == SCREENS_OURS) {
        return pages_mode();
    }
    if (found == SCREENS_KEYBOARD) {
        return MODE_TYPING;
    }
    if (save_screen_runs()) {
        return save_screen_asks() ? MODE_MENU : MODE_MESSAGE;
    }
    if (play_runs()) {
        return play_mode();
    }
    if (!title_runs() || gTitleWork->state == 0) {
        return title_runs() && shows_film() ? MODE_SCENE : MODE_TITLE;
    }
    return has_pages() ? MODE_PAGES : MODE_MENU;
}

/* For a place that has an outline: whether its picture fills this dot of the screen. */
s32 port_place_is_solid(s32 item, s32 x, s32 y) {
    return portrait_is_solid(x, y);
}
