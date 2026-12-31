/* CUSTOM, one more choice under the difficulties, in the game's own box. It opens our page RULES (pages/rules.c). When the player starts from there, the
   game goes on as if the difficulty chosen on that page had been confirmed here. */
#include "title_decls.h"
#include "ctrl_bits.h"
#include "port/menus/menus.h"
#include "port/menus/select_work.h"

#define gTitleWork D_0023BE34
extern TitleWork *gTitleWork;
void request_bank_twelve_sound_by_event(s32 id);
void draw_text_at_cursor(u8 *text);
void set_active_font_draw_order(s32 order);
void set_active_font_palette_index(s32 index);
void draw_select_pictures(SelectWork *s, UiElem *e, s32 count);
s32 our_pages_open(void);                               /* platform/player.c */
s32 difficulties_opened(s32 marks);                     /* port/menus/unlock_everything.c */

enum { CHOOSING = 5, GONE = 10 };                       /* SelectWork.sel */
enum { FIRST_BOX = 275, NEXT_BOX = 2, FIRST_OPEN = 3 };         /* SelectWork.elems and .open: the boxes of the rows */
enum { FIRST_WORD_Y = 0xB6, BETWEEN = 0x30, LETTER = 0x18, MIDDLE_X = 0xB8, SOUND_OK = 4 };
enum { EASY, NORMAL, HARD, VERY_HARD, DIFFICULTIES };
#ifdef VERSION_F2
extern u8 D_00311D55[];
#define UNLOCKED difficulties_opened(D_00311D55[0])
#else
extern u8 D_00301D83[];
#define UNLOCKED difficulties_opened(D_00301D83[0])
#endif
enum { UNLOCKED_HARD = 4, UNLOCKED_VERY_HARD = 8 };

static s32 page_was_opened;

s32 has_custom_row(void) {
    return our_pages_open() && gTitleWork->rows >= 2;
}

/* Where its box is: below the last of the rows that are there. */
s32 custom_row_y(void) {
    return gSelectWork->elems[FIRST_BOX].by + gTitleWork->rows * BETWEEN;
}

static s32 there_is(s32 difficulty) {
    return difficulty <= NORMAL || (difficulty == HARD && (UNLOCKED & UNLOCKED_HARD)) || (difficulty == VERY_HARD && (UNLOCKED & UNLOCKED_VERY_HARD));
}

/* Without HARD, VERY HARD stands in the third row. */
static s32 row_of(s32 difficulty) {
    s32 row = 0;
    s32 i;

    for (i = 0; i < difficulty; i++) {
        row += there_is(i);
    }
    return row;
}

static void open_page(void) {
    s32 there = 0;
    s32 i;

    for (i = 0; i < DIFFICULTIES; i++) {
        there |= there_is(i) << i;
    }
    pages_end();
    page_was_opened = 1;
    pages_open_custom(gBootInfo.scenario, there, NORMAL);
}

/* Answers 1 when the game's own step is not to run now. */
static s32 custom_steps(TitleWork *w, SelectWork *s) {
    if (!has_custom_row()) {
        return 0;
    }
    if (pages_are_up()) {
        s->idle = 0;
        return 1;
    }
    if (s->sel != CHOOSING) {
        return 0;
    }
    if (page_was_opened) {
        page_was_opened = 0;
        w->rowSel = w->rows;
        if (pages_end() != PAGES_CUSTOM) {
            return 1;
        }
        w->rowSel = row_of(custom_difficulty());
        s->nav = 0;
        s->pressed = PAD_OK;
        return 0;
    }
    if (w->rowSel < w->rows) {
        if (w->rowSel == w->rows - 1 && (s->nav & CTRL_MENU_DOWN)) {
            w->rowSel++;
            request_bank_twelve_sound_by_event(SOUND_MOVE);
            return 1;
        }
        if (s->pressed & PAD_OK) {
            custom_not_chosen();
        }
        return 0;
    }
    if (s->nav & CTRL_MENU_UP) {
        w->rowSel--;
        request_bank_twelve_sound_by_event(SOUND_MOVE);
        return 1;
    }
    if (s->pressed & PAD_OK) {
        request_bank_twelve_sound_by_event(SOUND_OK);
        open_page();
        return 1;
    }
    s->nav = 0;                                         /* the game knows no row below its last */
    return 0;
}

static void draw_box(SelectWork *s, s32 rows) {
    UiElem box = s->elems[FIRST_BOX];

    box.visible = 1;
    box.by = custom_row_y();
    box.bw = (f32)box.bw * s->open[FIRST_OPEN + rows - 1];      /* it opens and closes with the row above it */
    draw_select_pictures(s, &box, 1);
}

static void draw_word(s32 rows) {
    static char word[] = "CUSTOM";

    set_active_font_draw_order(-2);
    set_active_font_palette_index(0);
    set_font_square_size(LETTER);
    set_active_font_packed_rgba(0x80808080);
    set_active_font_cursor_xy(MIDDLE_X - text_width(word, LETTER) / 2, FIRST_WORD_Y + rows * BETWEEN);
    draw_text_at_cursor((u8 *)word);
}

/* The game puts its light on the box of the row that is chosen; for this one the place of that box is lent to it. */
static void draw_with_custom(TitleWork *w, SelectWork *s, void (*draw)(TitleWork *w, SelectWork *s)) {
    UiElem *lit = &s->elems[FIRST_BOX + w->rows * NEXT_BOX];
    s16 place = lit->by;

    if (pages_are_up()) {
        pages_draw();
        return;
    }
    if (!has_custom_row() || s->sel >= GONE) {
        draw(w, s);
        return;
    }
    draw_box(s, w->rows);
    lit->by = custom_row_y();
    draw(w, s);
    lit->by = place;
    if (s->sel == CHOOSING) {
        draw_word(w->rows);
    }
}

#ifdef VERSION_F2
void game_SelectScreen_RunDifficultyStepF2(TitleWork *w, SelectWork *s);
void game_func_00557110(void);

static void draw_games(TitleWork *w, SelectWork *s) {
    game_func_00557110();
}

void SelectScreen_RunDifficultyStepF2(TitleWork *w, SelectWork *s) {
    if (!custom_steps(w, s)) {
        game_SelectScreen_RunDifficultyStepF2(w, s);
    }
}

void func_00557110(void) {
    draw_with_custom(gTitleWork, gSelectWork, draw_games);
}
#else
void game_run_difficulty_step(TitleWork *w, SelectWork *s);
void game_draw_difficulty_step(TitleWork *w, SelectWork *s);
void draw_difficulty_step(TitleWork *w, SelectWork *s);

void run_difficulty_step(TitleWork *w, SelectWork *s) {
    if (custom_steps(w, s)) {
        draw_difficulty_step(w, s);
    } else {
        game_run_difficulty_step(w, s);
    }
}

void draw_difficulty_step(TitleWork *w, SelectWork *s) {
    draw_with_custom(w, s, game_draw_difficulty_step);
}
#endif
