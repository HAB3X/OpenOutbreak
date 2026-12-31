/* COLLECTION: the grid, its questions and its windows (File 1's collection_f1.c, File 2's listscreen_f2.c and collection_f2.c). */
#include "menus_title_screen_types.h"
#ifdef VERSION_F2
#include "collection.h"
#else
#include "menus_collection_f1_decls.h"
#endif
#include "port/menus/menus.h"

#define gTitleWork D_0023BE34
extern TitleWork *gTitleWork;
void request_bank_twelve_sound_by_event(s32 id);

/* The part of the screen's notes that the mouse needs, under the same names for both games. */
#ifdef VERSION_F2
typedef s32 Cursor;
typedef struct CollectionScreen {
    u8 unk0[4];
    s32 screen, step, sub;
    s32 list;
    s32 answer;                 /* 0x14: 0 Yes, 1 No */
    s32 pick;                   /* 0x18: the cell */
    u8 unk1C[0x28 - 0x1C];
    s32 top;                    /* 0x28: the first cell shown */
    u8 unk2C[0x4C - 0x2C];
    s32 group, movie, first_group, first_movie, group_count;            /* 0x4C */
    s32 sound, first_sound, sound_count;                                /* 0x60 */
    u8 unk6C[0xA8 - 0x6C];
    s32 cells;                  /* 0xA8 */
    u8 unkAC[0x2C0 - 0xAC];
    ShopGroup groups[7];
} CollectionScreen;
OFFSET_CHECK(CollectionScreen, top, 0x28);
OFFSET_CHECK(CollectionScreen, group, 0x4C);
OFFSET_CHECK(CollectionScreen, sound_count, 0x68);
OFFSET_CHECK(CollectionScreen, cells, 0xA8);
OFFSET_CHECK(CollectionScreen, groups, 0x2C0);

extern ShopWork *gShopWork;
extern CollectionWork *gCollectionWork;
#define WORK ((CollectionScreen *)gShopWork)
#define CELLS_LISTED WORK->cells
#define MOVIES_OF(group) WORK->groups[group].n

enum { GRID = 2, BUYING, MOVIES, SOUNDS, LEAVING };                         /* CollectionScreen.screen */
enum { SHOWS_LISTS = 1, SHOWS_PICTURE, SHOWS_COSTUME, PICTURE_READY = 5, COSTUME_READY = 4 };        /* CollectionWork.mode, and the steps of the last two */

static s32 collection_is_open(void) {
    enum { SCREEN_RUNS = 5, OPEN = 2 };

    return gTitleWork->state == 2 && gTitleWork->chosenEntry == 2 && gTitleWork->sub == SCREEN_RUNS && gTitleWork->cursor == 0 && gTitleWork->step == OPEN;
}

static s32 grid_is_ready(void) { return 1; }

s32 collection_saves(void) {
    enum { LEAVES = 7, CARD_IS_ASKED = 2 };

    return collection_is_open() && gCollectionWork->mode == SHOWS_LISTS && WORK->screen == LEAVES && WORK->step == CARD_IS_ASKED;
}
#else
typedef s8 Cursor;
typedef struct CollectionScreen {
    u8 unk0;
    u8 screen, step, sub;
    s8 list;
    s8 answer;                  /* 0x05: 0 Yes, 1 No */
    s16 pick;                   /* 0x06: the cell */
    u8 unk8[0x10 - 8];
    s16 top;                    /* 0x10: the first cell shown */
    u8 unk12[0x28 - 0x12];
    s8 group, movie, first_group, first_movie, group_count;             /* 0x28 */
    s8 sound, first_sound, sound_count;                                 /* 0x2D */
} CollectionScreen;
OFFSET_CHECK(CollectionScreen, top, 0x10);
OFFSET_CHECK(CollectionScreen, group, 0x28);
OFFSET_CHECK(CollectionScreen, sound_count, 0x2F);

extern u16 gCollectionListSizes[];
extern RecordList gMovieGroupLists[];                                       /* the movies of each group */
#define WORK ((CollectionScreen *)gCollectionMenuState)
#define CELLS_LISTED gCollectionListSizes[WORK->list]
#define MOVIES_OF(group) gMovieGroupLists[group].n

enum { GRID = 2, BUYING, PICTURES, COSTUME, MOVIES, SOUNDS, LEAVING };      /* CollectionScreen.screen */

static s32 collection_is_open(void) { return gTitleWork->state == 2 && gTitleWork->chosenEntry == 2 && gTitleWork->sub == 2; }

static s32 grid_is_ready(void) {
    enum { GRID_CHOOSING = 2 };

    return WORK->step == GRID_CHOOSING;
}
#endif

enum { GROUPS_LISTED = 3, MOVIES_LISTED = 8, MOVIE_PLAYS = 9 };             /* its step on MOVIES */
enum { ASKED = 3, WINDOW_OPEN = 3, TABS = 5 };
enum { ACROSS = 8, CELLS = 16, CELL = 72, CELL_X = 16, CELL_Y = 113, ROWS_SHOWN = 4, ROW_Y = 166, ROW_HEIGHT = 24 };
#define BAR (-1)                 /* a scroll bar, among the cells and rows */
#define SOUND_CELL 0            /* the grid's own cursor sound */

/* A scroll bar as draw_collection_segmented_scrollbar draws it: the grip is made of pieces, fewer the more is hidden. */
static void give_bar(s32 x, s32 y, s32 width, s32 pieces, s32 hidden, s32 first, s32 height) {
    s32 length = (pieces > hidden ? pieces - hidden : 1) * 8;

    if (hidden > 0) {
        point_place(BAR, x, y, width, height, POINT_SCROLL, 0, 1);
        point_grip(y + first * (height - length) / hidden, length);
    }
}

static void give_grid(CollectionScreen *w) {
    s32 size = CELLS_LISTED;
    s32 i;

    for (i = 0; i < CELLS && w->top + i < size; i++) {
        point_place(w->top + i, CELL_X + i % ACROSS * CELL, CELL_Y + i / ACROSS * CELL, CELL, CELL, POINT_ROW, PAD_CIRCLE, 1);
    }
    for (i = 0; i < TABS; i++) {
        s32 ahead = (i - w->list + TABS) % TABS;            /* the lists go round; take the shorter way */

        if (ahead != 0) {
            point_place(0, 16 + i * 80, 95, 80, 18, POINT_BUTTON, ahead <= TABS / 2 ? PAD_R1 : PAD_L1,
                        ahead <= TABS / 2 ? ahead : TABS - ahead);
        }
    }
    point_place(0, 600, 116, 24, 24, POINT_HELD, PAD_UP, 1);
    point_place(0, 600, 240, 24, 24, POINT_HELD, PAD_DOWN, 1);
    give_bar(600, 142, 24, 12, (size + ACROSS - 1) / ACROSS - CELLS / ACROSS, w->top / ACROSS, 96);
    /* The help line: L1 and R1, circle, cross */
    point_words(156, 418, 170, 26, POINT_BUTTON, PAD_R1);
    point_words(332, 418, 76, 26, POINT_BUTTON, PAD_CIRCLE);
    point_words(412, 418, 100, 26, POINT_BUTTON, PAD_CROSS);
}

static void give_yes_no(s32 y) {
    point_question(1, WORK->answer);
    point_place(0, 214, y, 110, 24, POINT_ROW, PAD_CIRCLE, 1);
    point_place(1, 342, y, 110, 24, POINT_ROW, PAD_CIRCLE, 1);
}

/* The rows of a player's window, and its help line: circle plays or opens, cross goes back. */
static void give_rows(s32 first, s32 count) {
    s32 i;

    for (i = 0; i < ROWS_SHOWN && first + i < count; i++) {
        if (WORK->screen == SOUNDS) {
            /* Each sound has arrows for its tracks */
            point_place(first + i, 368, ROW_Y + i * ROW_HEIGHT, 24, ROW_HEIGHT, POINT_ROW, PAD_LEFT, 1);
            point_place(first + i, 416, ROW_Y + i * ROW_HEIGHT, 24, ROW_HEIGHT, POINT_ROW, PAD_RIGHT, 1);
        }
        point_place(first + i, 144, ROW_Y + i * ROW_HEIGHT, 352, ROW_HEIGHT, POINT_ROW, PAD_CIRCLE, 1);
    }
    if (count > ROWS_SHOWN) {
        point_place(0, 510, 164, 24, 20, POINT_HELD, PAD_UP, 1);
        point_place(0, 510, 240, 24, 20, POINT_HELD, PAD_DOWN, 1);
        give_bar(510, 184, 24, 7, count - ROWS_SHOWN, first, 56);
    }
    point_words(132, 262, 130, 20, POINT_BUTTON, PAD_CIRCLE);
    point_words(268, 262, 200, 20, POINT_BUTTON, PAD_CROSS);
}

#ifdef VERSION_F2
/* A picture or a character at full size. The two sides turn to the one before and the next, as the disc's two page buttons do; the wheel makes it
   larger and smaller, as the controller's right stick does. */
enum { STICK_NEARER = 1, STICK_AWAY = 2, STEPS_A_NOTCH = 8, MOST_STEPS = 40 };          /* CollectionWork.stick */
static s32 zoom_left;                           /* steps still to go: above 0 nearer, below away */

void game_Collection_ReadStick(void);

void Collection_ReadStick(void) {
    game_Collection_ReadStick();
    if (zoom_left > 0) {
        gCollectionWork->stick |= STICK_NEARER;
        zoom_left--;
    } else if (zoom_left < 0) {
        gCollectionWork->stick |= STICK_AWAY;
        zoom_left++;
    }
}

static void zoom(s32 lines) {
    s32 wanted = zoom_left - lines * STEPS_A_NOTCH;

    zoom_left = wanted > MOST_STEPS ? MOST_STEPS : wanted < -MOST_STEPS ? -MOST_STEPS : wanted;
}

static s32 find_viewer(void) {
    enum { SIDE = 64, TOP = 60, HEIGHT = 300, WIDTH = 640 };
    s32 ready = gCollectionWork->step == (gCollectionWork->mode == SHOWS_PICTURE ? PICTURE_READY : COSTUME_READY);

    if (gCollectionWork->mode != SHOWS_PICTURE && gCollectionWork->mode != SHOWS_COSTUME) {
        return 0;
    }
    point_menu(COLLECTION_VIEWER, ready ? MENU_READY : MENU_BUSY, 0, 0, 0);
    point_scrolls();
    point_place(0, 0, TOP, SIDE, HEIGHT, POINT_BUTTON, PAD_L1, 1);
    point_place(0, WIDTH - SIDE, TOP, SIDE, HEIGHT, POINT_BUTTON, PAD_R1, 1);
    if (gCollectionWork->mode == SHOWS_COSTUME) {
        enum { FRAME_X = 78, HALF = 141, FRAME_Y = 119, FRAME_HEIGHT = 260 };

        /* Held on the left or the right half of the character, the mouse button turns it. */
        point_place(0, FRAME_X, FRAME_Y, HALF, FRAME_HEIGHT, POINT_HELD, PAD_L2, 1);
        point_place(0, FRAME_X + HALF, FRAME_Y, HALF, FRAME_HEIGHT, POINT_HELD, PAD_R2, 1);
    }
    return 1;
}
#endif

s32 find_collection(void) {
    CollectionScreen *w = WORK;
    s32 name;

    if (!collection_is_open()) {
        return 0;
    }
#ifdef VERSION_F2
    if (gCollectionWork->mode != SHOWS_LISTS) {
        return find_viewer();
    }
#endif
    name = COLLECTION_WINDOWS + w->screen * 16 + w->step;
    switch (w->screen) {
    case GRID:
        point_menu(COLLECTION_GRID, grid_is_ready() ? MENU_READY : MENU_BUSY, 0, 0, 0);
        point_scrolls();
        give_grid(w);
        return 1;
    case BUYING:
        point_menu(name, w->step == ASKED ? MENU_READY : MENU_BUSY, 0, 0, 0);
        give_yes_no(250);
        return 1;
    case LEAVING:
        point_menu(name, w->step == ASKED ? MENU_READY : MENU_BUSY, 0, 0, 0);
        give_yes_no(218);
        return 1;
#ifndef VERSION_F2
    case PICTURES:
        /* A click on the picture itself closes it too. */
        point_menu(COLLECTION_VIEWER, w->step == 1 ? MENU_READY : MENU_BUSY, PAD_LEFT, PAD_RIGHT, PAD_CROSS);
        point_place(0, 16, 48, 56, 56, POINT_BUTTON, PAD_LEFT, 1);
        point_place(0, 568, 48, 56, 56, POINT_BUTTON, PAD_RIGHT, 1);
        find_viewer_keys(w);
        return 1;
    case COSTUME:
        point_menu(name, w->step == WINDOW_OPEN ? MENU_READY : MENU_BUSY, 0, 0, PAD_CROSS);
        return 1;
#endif
    case MOVIES:
        if (w->step == MOVIE_PLAYS) {
            point_menu(name, MENU_READY, 0, 0, PAD_CIRCLE);
            return 1;
        }
        point_menu(name, w->step == GROUPS_LISTED || w->step == MOVIES_LISTED ? MENU_READY : MENU_BUSY, 0, 0, 0);
        point_scrolls();
        if (w->step == GROUPS_LISTED) {
            give_rows(w->first_group, w->group_count);
        } else {
            give_rows(w->first_movie, MOVIES_OF(w->group));
        }
        return 1;
    case SOUNDS:
        if (w->step == WINDOW_OPEN && w->sub != 0) {
            point_menu(name + 8, MENU_READY, 0, 0, PAD_CIRCLE);          /* a click ends what is playing */
            return 1;
        }
        point_menu(name, w->step == WINDOW_OPEN ? MENU_READY : MENU_BUSY, 0, 0, 0);
        point_scrolls();
        give_rows(w->first_sound, w->sound_count);
        return 1;
    }
    return 0;
}

static void mark_cursor(Cursor *cursor, s32 item) {
    if (*cursor != item) {
        *cursor = item;
        request_bank_twelve_sound_by_event(SOUND_CELL);
    }
}

void mark_collection(s32 item) {
    CollectionScreen *w = WORK;

    switch (w->screen) {
    case GRID:
        if (item >= 0 && w->pick != item) {
            w->pick = item;
            request_bank_twelve_sound_by_event(SOUND_CELL);
        }
        break;
    case BUYING:
    case LEAVING:
        mark_cursor(&w->answer, item);
        break;
    case MOVIES:
        mark_cursor(w->step == GROUPS_LISTED ? &w->group : &w->movie, item);
        break;
    case SOUNDS:
        mark_cursor(&w->sound, item);
        break;
    }
}

/* A list in a window: the first row shown, the cursor, which has to stay among those shown, and how many rows there are. */
typedef struct List {
    Cursor *first, *cursor;
    s32 count;
} List;

static List list_shown(CollectionScreen *w) {
    List list;

    list.first = w->screen == SOUNDS ? &w->first_sound : w->step == GROUPS_LISTED ? &w->first_group : &w->first_movie;
    list.cursor = w->screen == SOUNDS ? &w->sound : w->step == GROUPS_LISTED ? &w->group : &w->movie;
    list.count = w->screen == SOUNDS ? w->sound_count : w->step == GROUPS_LISTED ? w->group_count : MOVIES_OF(w->group);
    return list;
}

static s32 kept_among(s32 cursor, s32 first, s32 end) { return cursor < first ? first : cursor >= end ? end - 1 : cursor; }

/* Shows the grid from another row on; the cursor stays in its column. */
static void show_grid_from(CollectionScreen *w, s32 row) {
    s32 size = CELLS_LISTED;
    s32 column = w->pick % ACROSS;
    s32 picked = kept_among(w->pick / ACROSS, row, row + CELLS / ACROSS) * ACROSS + column;

    w->top = row * ACROSS;
    w->pick = picked < size ? picked : size - 1;
}

static s32 last_grid_row(CollectionScreen *w) { return (CELLS_LISTED + ACROSS - 1) / ACROSS - CELLS / ACROSS; }

static void show_list_from(CollectionScreen *w, s32 first) {
    List list = list_shown(w);

    *list.first = first;
    *list.cursor = kept_among(*list.cursor, first, first + ROWS_SHOWN < list.count ? first + ROWS_SHOWN : list.count);
}

void drag_collection(s32 item, s32 part) {
    CollectionScreen *w = WORK;

    if (item != BAR) {
        return;
    }
    if (w->screen == GRID) {
        show_grid_from(w, dragged(part, last_grid_row(w)));
    } else {
        show_list_from(w, dragged(part, list_shown(w).count - ROWS_SHOWN));
    }
}

void scroll_collection(s32 lines) {
    CollectionScreen *w = WORK;

#ifdef VERSION_F2
    if (gCollectionWork->mode != SHOWS_LISTS) {
        zoom(lines);
        return;
    }
#endif
    if (w->screen == GRID) {
        show_grid_from(w, scrolled(w->top / ACROSS, lines, last_grid_row(w)));
    } else if (w->screen == SOUNDS || w->screen == MOVIES) {
        show_list_from(w, scrolled(*list_shown(w).first, lines, list_shown(w).count - ROWS_SHOWN));
    }
}
