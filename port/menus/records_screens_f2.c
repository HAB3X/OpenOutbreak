/* CHARACTER LOG in File 2: its two kinds, the pages of each, and behind a scenario its records (lists_f2.c, Records_RunScreenF2). */
#include "menus_title_screen_types.h"
#include "menus_collection_types.h"
#include "port/menus/menus.h"

#define gTitleWork D_0023BE34
extern TitleWork *gTitleWork;
extern DemoScreenWork *gDemoWork;
void request_bank_twelve_sound_by_event(s32 id);

#define LOG (&gDemoWork->record)

enum { STEP_KINDS = 1 };                                                            /* RecordWork.step */
enum { PAGE_SCENARIOS = 2, PAGE_DIFFICULTIES, PAGE_EVENTS, PAGE_ITEMS };            /* RecordWork.unk6 */
enum { PAGES = 3, DIFFICULTIES = 4, SCENARIOS_SHOWN = 5, ITEMS_SHOWN = 6, LINES_SHOWN = 13 };
/* Where the disc draws these: D_0056B1E0 and D_0056B440 have its boxes, D_0056B130 and D_002496C8 its words */
enum { KIND_X = 160, KIND_Y = 176, KIND_APART = 40, KIND_WIDTH = 320, KIND_HEIGHT = 32 };
enum { TAB_Y = 96, TAB_WIDTH = 104, TAB_HEIGHT = 24, TAB_APART = 114, PAGE_TABS_X = 150, DIFFICULTY_TABS_X = 97 };
enum { SCENARIO_X = 192, SCENARIO_Y = 152, SCENARIO_APART = 48, SCENARIO_WIDTH = 258, SCENARIO_HEIGHT = 32 };
enum { ITEM_X = 40, ITEM_Y = 174, ITEM_HEIGHT = 20, ITEM_WIDTH = 530 };
enum { BAR_X = 580, BAR_WIDTH = 24, BAR_Y = 153, ARROW = 24, ARROW_UP_Y = 132, ARROW_DOWN_Y = 364, ITEMS_ARROW_DOWN_Y = 284 };
enum { WORDS_Y = 408, WORDS_HEIGHT = 26 };

/* The tabs go round; the shorter way is taken. */
static void give_tabs(s32 x, s32 count, s32 now) {
    s32 i;

    for (i = 0; i < count; i++) {
        s32 ahead = (i - now + count) % count;

        if (ahead != 0) {
            point_place(0, x + i * TAB_APART, TAB_Y, TAB_WIDTH, TAB_HEIGHT, POINT_BUTTON, ahead <= count / 2 ? PAD_R1 : PAD_L1, ahead <= count / 2 ? ahead : count - ahead);
        }
    }
}

/* The list that moves on this page: its first line shown, and the last one that can be. */
static s32 first_shown(s32 *last) {
    switch (LOG->unk6) {
    case PAGE_SCENARIOS:
        *last = LOG->nList - SCENARIOS_SHOWN;
        return LOG->unk1E4;
    case PAGE_ITEMS:
        *last = LOG->nRows - ITEMS_SHOWN;
        return LOG->unk1F4;
    }
    *last = LOG->count - LINES_SHOWN;
    return LOG->unk8;
}

static void show_from(s32 first) {
    switch (LOG->unk6) {
    case PAGE_SCENARIOS:
        LOG->unk1E4 = first;
        break;
    case PAGE_ITEMS:
        LOG->unk1F4 = first;
        break;
    default:
        LOG->unk8 = first;
    }
}

static void give_bar(void) {
    s32 last;
    s32 first = first_shown(&last);

    point_place(0, BAR_X, ARROW_UP_Y, ARROW, ARROW, POINT_HELD, PAD_UP, 1);
    point_place(0, BAR_X, LOG->unk6 == PAGE_ITEMS ? ITEMS_ARROW_DOWN_Y : ARROW_DOWN_Y, ARROW, ARROW, POINT_HELD, PAD_DOWN, 1);
    if (last > 0) {
        point_place(-1, BAR_X, BAR_Y, BAR_WIDTH, (s32)(LOG->knob + last * LOG->per), POINT_SCROLL, 0, 1);
        point_grip(BAR_Y + (s32)(first * LOG->per), (s32)LOG->knob);
    }
}

static void give_rows(s32 count) {
    s32 i;

    if (LOG->unk6 == PAGE_SCENARIOS) {
        for (i = 0; i < SCENARIOS_SHOWN && LOG->unk1E4 + i < count; i++) {
            point_place(i, SCENARIO_X, SCENARIO_Y + i * SCENARIO_APART, SCENARIO_WIDTH, SCENARIO_HEIGHT, POINT_ROW, PAD_CIRCLE, 1);
        }
    } else {
        for (i = 0; i < ITEMS_SHOWN && LOG->unk1F4 + i < count; i++) {
            point_place(i, ITEM_X, ITEM_Y + i * ITEM_HEIGHT, ITEM_WIDTH, ITEM_HEIGHT, POINT_ROW, 0, 1);
        }
    }
}

s32 find_records(void) {
    s32 i;

    if (gTitleWork->state != 2 || gTitleWork->chosenEntry != 3 || gTitleWork->sub != 1) {
        return 0;
    }
    if (LOG->step <= STEP_KINDS) {
        point_menu(RECORD_KINDS, MENU_READY, 0, 0, 0);
        for (i = 0; i < 2; i++) {
            point_place(i, KIND_X, KIND_Y + i * KIND_APART, KIND_WIDTH, KIND_HEIGHT, POINT_ROW, PAD_CIRCLE, 1);
        }
        point_words(268, WORDS_Y, 104, WORDS_HEIGHT, POINT_BUTTON, PAD_CROSS);
        return 1;
    }
    point_menu(RECORD_PAGES + LOG->unk6, MENU_READY, 0, 0, 0);
    point_scrolls();
    give_bar();
    switch (LOG->unk6) {
    case PAGE_SCENARIOS:
        give_rows(LOG->nList);
        /* fallthrough */
    case 0:
    case 1:
        give_tabs(PAGE_TABS_X, PAGES, LOG->unk6);
        point_words(188, WORDS_Y, 150, WORDS_HEIGHT, POINT_BUTTON, PAD_R1);
        point_words(364, WORDS_Y, 120, WORDS_HEIGHT, POINT_BUTTON, PAD_CROSS);
        break;
    case PAGE_DIFFICULTIES:
        give_tabs(DIFFICULTY_TABS_X, DIFFICULTIES, LOG->unk1AC);
        point_words(56, WORDS_Y, 180, WORDS_HEIGHT, POINT_BUTTON, PAD_TRIANGLE);
        point_words(258, WORDS_Y, 160, WORDS_HEIGHT, POINT_BUTTON, PAD_R1);
        point_words(476, WORDS_Y, 120, WORDS_HEIGHT, POINT_BUTTON, PAD_CROSS);
        break;
    case PAGE_ITEMS:
        give_rows(LOG->nRows);
        /* fallthrough */
    case PAGE_EVENTS:
        point_words(106, WORDS_Y, 220, WORDS_HEIGHT, POINT_BUTTON, PAD_TRIANGLE);
        point_words(356, WORDS_Y, 120, WORDS_HEIGHT, POINT_BUTTON, PAD_CROSS);
        break;
    }
    return 1;
}

static void put(s32 *cursor, s32 item) {
    if (*cursor != item) {
        *cursor = item;
        request_bank_twelve_sound_by_event(SOUND_MOVE);
    }
}

void mark_record_kind(s32 item) {
    if (LOG->step <= STEP_KINDS) {
        if (LOG->pick != item) {
            LOG->pick = item;
            request_bank_twelve_sound_by_event(SOUND_MOVE);
        }
    } else if (item >= 0) {
        put(LOG->unk6 == PAGE_ITEMS ? &LOG->unk1F0 : &LOG->unk1E0, item);
    }
}

void drag_records(s32 part) {
    s32 last;

    first_shown(&last);
    show_from(dragged(part, last));
}

void scroll_records(s32 lines) {
    s32 last;
    s32 first = first_shown(&last);

    show_from(scrolled(first, lines, last));
}
