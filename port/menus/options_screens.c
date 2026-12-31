/* OPTIONS of the disc (step_options_menu and the functions it calls). Outside original mode our own page stands in for its list and four of its
   pages (pages/options.c), and only SAVE/LOAD takes the mouse. In original mode there is no mouse; the names tell which page is up. */
#include "menus_title_screen_types.h"
#include "menus_collection_f1_decls.h"
#include "port/menus/menus.h"

#define gTitleWork D_0023BE34
extern TitleWork *gTitleWork;
extern DemoScreenWork *gDemoWork;
void request_bank_twelve_sound_by_event(s32 id);

#ifdef VERSION_F2
#define LIST (&gDemoWork->optionMenu)
#define PAGE (&gDemoWork->data)
#else
#define LIST (&gDemoWork->option)
#define PAGE (&gDemoWork->settings)
#endif

enum { LIST_CHOOSING = 3, PAGE_UP = 5 };                                    /* OptionWork.step */
enum { PAGE_CONTROLLER, PAGE_SOUND, PAGE_BRIGHTNESS, PAGE_SCREEN, PAGE_SAVE_LOAD };
enum { LINE_AUTO_SAVE = 2 };

#ifdef VERSION_F2
/* The page measures its boxes as it draws them (draw_data_screen), and its cursor never comes to a third line. */
char **get_save_load_settings_text(void);
extern s16 gSaveLoadBoxes[][6];

static void find_save_load_page(void) {
    enum { BOX_Y = 3, BOX_HEIGHT = 5, LETTER = 20, BESIDE_WORDS = 40, AROUND = 4 };
    char **words = get_save_load_settings_text() + 1;           /* after the heading */
    s32 i;

    for (i = 0; i < LINE_AUTO_SAVE; i++) {
        s32 width = text_width(words[i], LETTER) + BESIDE_WORDS;

        point_place(i, (640 - width) / 2 - AROUND, gSaveLoadBoxes[i][BOX_Y] - AROUND, width + 2 * AROUND, gSaveLoadBoxes[i][BOX_HEIGHT] + 2 * AROUND, POINT_ROW, PAD_CIRCLE, 1);
    }
    point_words(268, 410, 104, 26, POINT_BUTTON, PAD_CROSS);
}
#else
extern MenuText gSaveLoadLineBoxes[];

static void give_box(s32 item, MenuText *box, s32 around, s32 kind, s32 click) {
    point_place(item, box->x - around, box->y - around, box->w + 2 * around, box->h + 2 * around, kind, click, 1);
}

static void find_save_load_page(void) {
    s32 i;

    for (i = 0; i < LINE_AUTO_SAVE; i++) {
        give_box(i, &gSaveLoadLineBoxes[i], 4, POINT_ROW, PAD_CIRCLE);
    }
    give_box(LINE_AUTO_SAVE, &gSaveLoadLineBoxes[LINE_AUTO_SAVE], 4, POINT_ROW, gAutosaveOn[0] ? PAD_LEFT : PAD_RIGHT);
    point_words(268, 410, 104, 26, POINT_BUTTON, PAD_CROSS);
}
#endif

s32 find_options(void) {
    static const u8 names[] = {CONTROLLER_SETTINGS, SOUND_SETTINGS, BRIGHTNESS, SCREEN_PLACE, SAVE_AND_LOAD};
    s32 ready_step;

    if (gTitleWork->state != 2 || gTitleWork->chosenEntry != 4 || gTitleWork->sub != 1) {
        return 0;
    }
    ready_step = LIST->cursor == PAGE_SOUND || LIST->cursor == PAGE_BRIGHTNESS ? 3 : 2;
    if (LIST->step < PAGE_UP) {
        if (LIST->step <= LIST_CHOOSING) {
            point_menu(OPTIONS_LIST, LIST->step == LIST_CHOOSING ? MENU_READY : MENU_BUSY, 0, 0, 0);
        }
        return LIST->step <= LIST_CHOOSING;
    }
    if (PAGE->step > ready_step || LIST->cursor > PAGE_SAVE_LOAD) {
        return 0;
    }
    point_menu(names[LIST->cursor], PAGE->step == ready_step ? MENU_READY : MENU_BUSY, 0, 0, 0);
    if (LIST->cursor == PAGE_SAVE_LOAD) {
        find_save_load_page();
    }
    return 1;
}

/* A line of SAVE/LOAD: no other page gives the mouse a place. */
void mark_option(s32 item) {
    if (PAGE->line != item) {
        PAGE->line = item;
        request_bank_twelve_sound_by_event(SOUND_MOVE);
    }
}
