/* Our own pages over the title's menus (pages/). While one is up the menu stands still underneath, as it does under the disc's own screens. */
#include "menus_title_screen_types.h"
#ifdef VERSION_F2
#include "menus_collection_types.h"
#else
#include "menus_collection_f1_decls.h"
#endif
#include "menu_ver.h"
#include "port/menus/menus.h"

extern DemoScreenWork *gDemoWork;
extern u8 gHardDiskState[];
void game_run_main_menu(TitleWork *w);
void game_draw_main_menu_entries(TitleWork *w);
void game_step_options_menu(TitleWork *w, u16 pressed, u16 held);
void game_step_disc_source_screen(void *work, u16 pressed);
s32 our_pages_open(void);                       /* platform/player.c, as the next two */
s32 original_by_setting(void);
void leave_original_mode(void);
void AreaFade_Start(s32 kind);
void Fade_ResetAll(void);
void Movie_StopAndDestroy(void);
void Frame_RunSystemFrames(s32 count);

/* The main menu has a sixth row for a hard disk, which no PC has as the PS2 did. EXIT stands there: it ends the program. */
enum { ROW_NETWORK = 1, ROWS_OF_THE_DISC = 5, ROW_EXIT = 5, MENU_LEAVES_STEP = 6, FRAMES_TO_LEAVE = 0x14, FADE_OUT = 7, MENU_READY_STEP = 5, FIRST_WORD = 4 };

static s32 has_exit(TitleWork *w) {
    return our_pages_open() && gHardDiskState[0] == 0 && w->entryCount == ROWS_OF_THE_DISC + 1;
}

void draw_main_menu_entries(TitleWork *w) {
    Sprite2D *word = &w->items[FIRST_WORD + ROW_EXIT];

    if (!has_exit(w)) {
        game_draw_main_menu_entries(w);
        return;
    }
    w->entryCount = ROWS_OF_THE_DISC;           /* the game draws its own rows */
    game_draw_main_menu_entries(w);
    w->entryCount = ROWS_OF_THE_DISC + 1;
    word->w = EXIT_WIDTH;
    word->x = (640 - EXIT_WIDTH) / 2;
    if (w->step > 0) {
        pages_draw_exit(word->x, word->y, word->color & 0xFFFFFF);
    }
}

/* NETWORK PLAY opens our own pages. When a match begins there, the menu leaves as the disc's does for its network screens, and those are ours too
   (port/online/network_screens.c). After the match the room is still there. */
static void go_to_the_match(TitleWork *w) {
    w->cursor = w->chosenEntry = ROW_NETWORK;
    w->timer = FRAMES_TO_LEAVE;
    w->sub = MENU_LEAVES_STEP;
    AreaFade_Start(FADE_OUT);
}

/* Besides these and EXIT's question only a list of events opens a page here. */
void run_main_menu(TitleWork *w) {
    if (our_pages_open() && gHardDiskState[0] == 0) {
        w->entryCount = ROWS_OF_THE_DISC + 1;
    }
    if (!pages_are_up() && our_pages_open() && w->sub == MENU_READY_STEP) {
        if (pages_end() == PAGES_MATCH) {
            go_to_the_match(w);
        } else if (pages_open_room_again()) {
            w->timer = 0;
        } else if (w->cursor == ROW_NETWORK && (w->pressed & PAD_OK)) {
            w->timer = 0;
            pages_open_network();
        }
    }
    if (!pages_are_up() && has_exit(w) && w->sub == MENU_READY_STEP && w->cursor == ROW_EXIT && (w->pressed & PAD_OK)) {
        w->timer = 0;
        pages_open_exit();
    }
    if (pages_are_up()) {
        pages_draw();
        return;
    }
    pages_end();
    game_run_main_menu(w);
}

/* OPTIONS from the main menu. The game starts its film and fades in (steps 0 and 1). Where its list would come our page does, over the same film. The game
   takes over again to leave, or to run its own page SAVE/LOAD (steps 4 and 5). */
enum { STEP_START, STEP_WAIT = 2, STEP_CHOOSE, STEP_FADE_OUT, STEP_SUB_PAGE };      /* OptionWork.step */
enum { FADE_AWAY = 7, FADE_SHORT = 9, LONG_FADE = 20, SHORT_FADE = 10, PAGE_SAVE_LOAD = 4, FRAMES_AFTER = 3 };

/* The disc's list: how many lines it has with the one for a hard disk, and where that one's words stand, after the heading. File 2 has a line more,
   and draws its list by itself after the step. */
#ifdef VERSION_F2
typedef OptionMenu OptionList;
#define OPTION_LIST (&gDemoWork->optionMenu)
enum { WORDS_HARD_DISK = 7, LINES_WITH_DISK };
s32 get_options_menu_text(void);
#define LIST_WORDS ((char **)get_options_menu_text())
void game_draw_options_menu(void);
#else
typedef OptionWork OptionList;
#define OPTION_LIST (&gDemoWork->option)
enum { WORDS_HARD_DISK = 6, LINES_WITH_DISK };
extern char *gOptionsLinesHdd[];
extern s16 gOptionsTextPlacesHdd[][2];
#define LIST_WORDS gOptionsLinesHdd
#endif

static void leave_for(OptionList *option, s32 line, s32 fade, s32 frames) {
    option->cursor = line;
    option->timer = frames;
    option->step = STEP_FADE_OUT;
    AreaFade_Start(fade);
}

/* Original mode that a setting has chosen is left where it was entered: the disc's list has a row for a hard disk's settings, and that is the way back. */
static void offer_way_back(OptionList *option) {
    static char way_back[] = "ORIGINAL MODE";

    if (!original_by_setting() || option->step != STEP_START) {
        return;
    }
#ifndef VERSION_F2
    if (LIST_WORDS[WORDS_HARD_DISK] != way_back) {
        enum { HALF_A_LETTER = 6 };

        gOptionsTextPlacesHdd[WORDS_HARD_DISK][0] -= HALF_A_LETTER;             /* one letter longer than the disc's words */
    }
#endif
    LIST_WORDS[WORDS_HARD_DISK] = way_back;
    option->extended = 1;
    option->itemCount = LINES_WITH_DISK;
}

void step_disc_source_screen(void *work, u16 pressed) {
    if (original_by_setting()) {
        leave_original_mode();
    } else {
        game_step_disc_source_screen(work, pressed);
    }
}

/* What our page has answered: the game leaves, or runs its page SAVE/LOAD. */
static void take_answer(OptionList *option) {
    switch (pages_end()) {
    case PAGES_DONE:
        leave_for(option, option->itemCount - 1, FADE_AWAY, LONG_FADE);
        break;
    case PAGES_SAVE_DATA:
        leave_for(option, PAGE_SAVE_LOAD, FADE_SHORT, SHORT_FADE);
        break;
    }
}

#ifdef VERSION_F2
void draw_options_menu(void) {
    if (our_pages_open()) {
        pages_draw();
    } else {
        game_draw_options_menu();
    }
}

void step_options_menu(TitleWork *w, u16 pressed, u16 held) {
    OptionList *option = OPTION_LIST;

    offer_way_back(option);
    if (our_pages_open() && option->step == STEP_WAIT && !pages_are_up()) {
        pages_open_options();
    }
    if (our_pages_open() && option->step == STEP_CHOOSE) {
        take_answer(option);
    } else {
        game_step_options_menu(w, pressed, held);
    }
}
#else
void step_options_menu(TitleWork *w, u16 pressed, u16 held) {
    OptionList *option = OPTION_LIST;

    offer_way_back(option);
    if (!our_pages_open() || option->step < STEP_WAIT || option->step >= STEP_SUB_PAGE) {
        game_step_options_menu(w, pressed, held);
        return;
    }
    if (option->step == STEP_WAIT) {
        if (!pages_are_up()) {
            pages_open_options();
        }
        if (--option->timer <= 0) {
            option->step = STEP_CHOOSE;
        }
    } else if (option->step == STEP_CHOOSE) {
        take_answer(option);
    } else if (--option->timer <= 0) {
        if (option->cursor == PAGE_SAVE_LOAD) {
            option->step = STEP_SUB_PAGE;
            return;
        }
        Movie_StopAndDestroy();
        option->unk15C = 0;
        Frame_RunSystemFrames(FRAMES_AFTER);
        Fade_ResetAll();
        w->sub++;
        return;
    }
    pages_draw();
}
#endif
