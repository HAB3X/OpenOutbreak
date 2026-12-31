/* "[Esc] Back" along the bottom of the three screens that have no words to click for going back. It looks like the words that SCENARIO SELECT
   and CHARACTER SELECT have there. Those are pictures of Japanese words, so this is written with the game's letters in their colours. It stands
   at the left, under the boxes of PARTNER MODE and DIFFICULTY, where no character's clothes reach, and above the title's line of rights. All of it is in this file; show_back_label is called in one place.
   SCENARIO SELECT gets "Daily Challenge" in the same way, between its window and its row of keys. */
#include "common.h"
#include "title_decls.h"
#include "drawlist.h"
#include "port/menus/menus.h"
#include "port/text/lines.h"

extern TitleWork *D_0023BE34;    /* gTitleWork */
void draw_text_at_cursor(u8 *text);
void set_active_font_draw_order(s32 order);
void set_active_font_palette_index(s32 index);

enum { LETTER = 20, LEFT = 60, LABEL_Y = 376, BELOW_FIVE_Y = 406, DAILY_Y = 384, IN_THE_MIDDLE = -1, WIDE = 640, ALL_DIFFICULTIES = 4, AROUND = 4, LONGEST = 32 };
#define BACK_IN_JAPANESE "\x96\xDF\x82\xE9"
#define PALE 0x80787264         /* the words' own colours: see-through, blue, green, red */
#define EDGE 0x80302110

static void write_words(const char *words, s32 x, s32 y, u32 colour) {
    set_active_font_packed_rgba(colour);
    set_active_font_cursor_xy(x, y);
    draw_text_at_cursor((u8 *)words);
}

/* Blue around the letters in place of the font's black shadow. */
static void draw_words(const char *words, s32 x, s32 y) {
    s32 shadow = gDrawList.noShadow;

    set_active_font_draw_order(-2);
    set_font_square_size(LETTER);
    set_active_font_palette_index(0);
    gDrawList.noShadow = 1;
    write_words(words, x - 1, y - 1, EDGE);
    write_words(words, x + 1, y - 1, EDGE);
    write_words(words, x - 1, y + 1, EDGE);
    write_words(words, x + 1, y + 1, EDGE);
    write_words(words, x, y, PALE);
    gDrawList.noShadow = shadow;
}

/* With CUSTOM below all four difficulties there is no room for it higher up. */
static s32 below_rows(s32 menu) {
    return menu == DIFFICULTY && has_custom_row() && D_0023BE34->rows == ALL_DIFFICULTIES ? BELOW_FIVE_Y : LABEL_Y;
}

#ifdef VERSION_F2
/* Its partners are chosen on a wheel that has the words. Behind SINGLE PLAY a window stands under the rows, so there the label goes below the line of rights. */
enum { BELOW_RIGHTS_Y = 422 };

static s32 has_no_word(s32 menu) {
    return menu == SINGLE_PLAY || menu == COLLECTION_CHOICE || menu == DIFFICULTY || menu == INFINITY_MODE || menu == NIGHTMARE_MODE || menu == DATA_CONVERT;
}

static s32 label_height(s32 menu) {
    return menu == SINGLE_PLAY || menu == COLLECTION_CHOICE || menu == DATA_CONVERT ? BELOW_RIGHTS_Y : below_rows(menu);
}
#else
static s32 has_no_word(s32 menu) {
    return menu == SINGLE_PLAY || menu == PARTNERS || menu == DIFFICULTY;
}

static s32 label_height(s32 menu) {
    return below_rows(menu);
}
#endif

static void show_label(const char *button, const char *word, s32 x, s32 y, s32 click) {
    char sign[LONGEST];
    s32 word_x;

    if (!key_sign(button, sign, LONGEST)) {
        return;
    }
    if (x == IN_THE_MIDDLE) {
        x = (WIDE - text_width(sign, LETTER) - LETTER / 2 - text_width(word, LETTER)) / 2;
    }
    word_x = x + text_width(sign, LETTER) + LETTER / 2;
    draw_words(sign, x, y);
    draw_words(word, word_x, y);
    point_place(0, x - AROUND, y - AROUND, word_x + text_width(word, LETTER) - x + 2 * AROUND, LETTER + 2 * AROUND, POINT_BUTTON, click, 1);
}

/* In English the rows of keys on these screens are ours, so the hint is written as they are. The screen's background is drawn after the menu is
   looked for, so the hint waits until all of the picture is there. */
static struct { s32 is_wanted, which, x, y, click; } hint;
static s32 hint_place;                      /* where the last one was written: its left end, and in the lower half its width */

static void show_hint(s32 which, s32 x, s32 y, s32 click) {
    hint.is_wanted = 1;
    hint.which = which;
    hint.x = x;
    hint.y = y;
    hint.click = click;
    if (hint_place != 0) {
        point_place(0, (hint_place >> 16) - AROUND, y - AROUND, (hint_place & 0xFFFF) + 2 * AROUND, LETTER + 2 * AROUND, POINT_BUTTON, click, 1);
    }
}

void draw_waiting_hint(void) {
    s32 middle = hint.x == IN_THE_MIDDLE;

    hint_place = 0;
    if (hint.is_wanted && !pages_are_up()) {
        hint_place = pages_draw_hint(hint.which, middle ? WIDE / 2 : hint.x, hint.y + LETTER / 2, middle);
    }
    hint.is_wanted = 0;
}

/* `menu` is the menu that is up. The label belongs to what is drawn in this step, so it has to be asked for in every one. */
void show_back_label(s32 menu) {
    if (has_no_word(menu)) {
        if (english_shows()) {
            show_hint(HINT_BACK, LEFT, label_height(menu), POINT_GOES_BACK);
        } else {
            show_label("cross", BACK_IN_JAPANESE, LEFT, label_height(menu), POINT_GOES_BACK);
        }
    } else if (menu == SCENARIOS && daily_is_offered()) {
        show_hint(HINT_DAILY, IN_THE_MIDDLE, DAILY_Y, PAD_SQUARE);
    }
}
