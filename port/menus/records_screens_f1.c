/* CHARACTER LOG: its two kinds and their pages (collection_f1.c, Records_RunScreen). */
#include "menus_title_screen_types.h"
#include "menus_collection_f1_decls.h"
#include "port/menus/menus.h"

#define gTitleWork D_0023BE34
extern TitleWork *gTitleWork;
extern DemoScreenWork *gDemoWork;
extern MenuText gRecordsMenuBoxes[9];
void request_bank_twelve_sound_by_event(s32 id);

enum { STEP_KINDS = 1, STEP_PAGES = 2, TABS = 5, LINES_SHOWN = 13 };
/* Places in the lists of pictures that the game draws these screens from */
enum { KIND_BOXES = 7, TAB_BOXES = 20, SHOULDER_BUTTONS = 30, CROSS_BUTTON = 31, ARROW_UP = 32, SCROLL_TRACK = 33, ARROW_DOWN = 34, GRIP = 35 };
enum { GRIP_WAY = 200 };             /* how far the bar's grip and what is beside it reach */

static void give_box(s32 item, MenuText *box, s32 kind, s32 click) {
    point_place(item, box->x - 4, box->y - 4, box->w + 8, box->h + 8, kind, click, 1);
}

s32 find_records(void) {
    RecordsScreenWork *records = &gDemoWork->records;
    s32 i;

    if (gTitleWork->state != 2 || gTitleWork->chosenEntry != 3 || gTitleWork->sub != 1) {
        return 0;
    }
    if (records->step <= STEP_KINDS) {
        point_menu(RECORD_KINDS, MENU_READY, 0, 0, 0);
        for (i = 0; i < 2; i++) {
            give_box(i, &gRecordsMenuBoxes[KIND_BOXES + i], POINT_ROW, PAD_CIRCLE);
        }
        point_words(268, 412, 104, 24, POINT_BUTTON, PAD_CROSS);
        return 1;
    }
    point_menu(RECORD_PAGES + records->step, MENU_READY, 0, 0, 0);
    point_scrolls();
    for (i = 0; i < TABS; i++) {
        s32 ahead = (i - records->page + TABS) % TABS;      /* the pages go round; take the shorter way */
        MenuText *tab = &gRecordsPageBoxes[TAB_BOXES + i];

        if (ahead != 0) {
            point_place(0, tab->x, tab->y, tab->w, tab->h, POINT_BUTTON, ahead <= TABS / 2 ? PAD_R1 : PAD_L1,
                        ahead <= TABS / 2 ? ahead : TABS - ahead);
        }
    }
    give_box(0, &gRecordsPageBoxes[ARROW_UP], POINT_HELD, PAD_UP);
    give_box(0, &gRecordsPageBoxes[ARROW_DOWN], POINT_HELD, PAD_DOWN);
    point_place(0, gRecordsPageBoxes[SCROLL_TRACK].x - 4, gRecordsPageBoxes[GRIP].y, gRecordsPageBoxes[SCROLL_TRACK].w + 8, GRIP_WAY, POINT_SCROLL, 0, 1);
    point_grip(gRecordsPageBoxes[GRIP].y + records->scroll * gDemoWork->list.step, gDemoWork->list.bar);
    /* The help line: L1 and R1, the next page; cross, back */
    point_words(gRecordsPageBoxes[SHOULDER_BUTTONS].x - 4, 410, gRecordsPageBoxes[CROSS_BUTTON].x - 12 - gRecordsPageBoxes[SHOULDER_BUTTONS].x, 24,
                POINT_BUTTON, PAD_R1);
    point_words(gRecordsPageBoxes[CROSS_BUTTON].x - 4, 410, 96, 24, POINT_BUTTON, PAD_CROSS);
    return 1;
}

void mark_record_kind(s32 item) {
    if (gDemoWork->records.step <= STEP_KINDS && gDemoWork->records.kind != item) {
        gDemoWork->records.kind = item;
        request_bank_twelve_sound_by_event(SOUND_MOVE);
    }
}

void drag_records(s32 part) {
    gDemoWork->records.scroll = dragged(part, gDemoWork->records.lines - LINES_SHOWN);
}

void scroll_records(s32 lines) {
    gDemoWork->records.scroll = scrolled(gDemoWork->records.scroll, lines, gDemoWork->records.lines - LINES_SHOWN);
}
