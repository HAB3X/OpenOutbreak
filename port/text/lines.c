/* Where the game takes one of its lines to draw it, or hands one out, it gets the English one. Each function here stands in front of the
   game's own of that name (port/wrapped.tsv). */
#include "system.h"
#include "options.h"
#include "drawlist.h"
#include "port/text/drawn_text.h"
#include "port/text/lines.h"
#include "port/text/lingering.h"
#include "port/text/subtitles.h"
#include "font_decls.h"

extern DrawList gDrawList;

typedef struct SpriteBox {
    s16 x0, y0, x1, y1;
    u32 color;
} SpriteBox;
void Sprite2D_DrawRectScreen(SpriteBox *box);
void game_Prompt_DrawBox(s16 x, s16 y, s16 w, s16 h, u32 color);

void game_draw_text_at_cursor(char *s);
void game_draw_text_no_shadow(char *s);
void game_draw_tagged_text_runs(s32 x, s32 y, s32 size, u8 *text, u8 alpha);
s32 game_draw_color_tagged_text(s32 x, s32 y, char *s, s32 max);
s32 game_draw_tagged_text_front(s32 x, s32 y, char *s, s32 max);
char **game_get_card_message_group(s32 id);
u32 *game_get_hdd_status_msg_group(s32 id);
u32 *game_get_hdd_install_msg_group(s32 id);
#ifdef VERSION_F2
char **game_func_001C1A40(s32 scenario);
#else
char **game_get_scenario_description_lines(s32 file);
#endif
char *game_get_interaction_prompt_string(s32 id);
char *game_get_plain_yes_no_label_unchecked(s32 n);
char *game_get_inventory_action_help_text_unchecked(s32 n);
char *game_get_inventory_menu_label(s32 n);
char *game_get_results_note_text(s32 n);

/* The engine stops after so many letters a step, as the PS2's memory for them ends there. Ours does not, and English has more letters. */
static void allow_more_letters(void) {
    enum { ENOUGH = 8192 };

    if (english_shows()) {
        gDrawList.maxGlyphs = ENOUGH;
    }
}

static void draw_line(char *s, void (*draw)(char *)) {
    char *shown = english_line(s);
    DrawnText drawn;

    allow_more_letters();
    begin_drawn_text(&drawn, gDrawList.x, gDrawList.y, gDrawList.size);
    draw(shown);
    end_drawn_line(&drawn, s, shown);
}

void draw_text_at_cursor(char *s) {
    draw_line(s, game_draw_text_at_cursor);
}

void draw_text_no_shadow(char *s) {
    draw_line(s, game_draw_text_no_shadow);
}

/* A yes/no question: its second line and the two words stand side by side, the words always at the same places. */
enum { QUESTION_X = 0x50, YES_X = 0x188, NO_X = 0x1D0, ANSWERS_Y = 0x198, QUESTION_SIZE = 24, QUESTION_GAP = 24, LEAST_X = 8, SCREEN_WIDTH = 640 };

static s32 answers_are_shown(void) {
    enum { LINES = 32 };
    TextLine *line = gTextLines.line;
    s32 i;

    for (i = 0; i < LINES; i++, line++) {
        if (line->used != 0 && line->x == YES_X && line->y == ANSWERS_Y) {
            return 1;
        }
    }
    return 0;
}

/* The disc's Japanese question ends well before the words. The English one is set in the middle of the screen and may run into them, so it moves left. */
static char *beside_the_answers(s32 *x, s32 y, s32 size, char *shown) {
    static const char in_the_middle[] = "<p1>";
    enum { MARK = sizeof in_the_middle - 1 };
    s32 width = count_letters(shown) * (size / 2);
    s32 latest = YES_X - QUESTION_GAP - width;

    if (*x != QUESTION_X || y != ANSWERS_Y || size != QUESTION_SIZE || strncmp(shown, in_the_middle, MARK) != 0 || (SCREEN_WIDTH - width) / 2 <= latest ||
        !answers_are_shown()) {
        return shown;
    }
    *x = latest > LEAST_X ? latest : LEAST_X;
    return shown + MARK;
}

/* The red box behind the chosen word is made for the Japanese words. */
void Prompt_DrawBox(s16 x, s16 y, s16 w, s16 h, u32 color) {
    enum { EDGE = 8, YES_WIDTH = 36, NO_WIDTH = 24 };
    SpriteBox box;

    if (!english_shows() || y != ANSWERS_Y || (x != YES_X && x != NO_X)) {
        game_Prompt_DrawBox(x, y, w, h, color);
        return;
    }
    box.x0 = x - EDGE;
    box.y0 = y - 1;
    box.x1 = x + (x == YES_X ? YES_WIDTH : NO_WIDTH) + EDGE;
    box.y1 = y + h * QUESTION_SIZE + 3;
    box.color = color;
    Sprite2D_DrawRectScreen(&box);
}

/* The game's list of waiting lines keeps the disc's own text, because the game compares it. Only what is drawn is English. */
void draw_tagged_text_runs(s32 x, s32 y, s32 size, u8 *text, u8 alpha) {
    char *shown = (char *)text;
    const char *whole = NULL;                       /* of a subtitle */
    DrawnText drawn;

    begin_drawn_text(&drawn, x, y, size);
    if (text != NULL && english_shows()) {
        shown = english_speech(text, &x, y, size, &alpha);
        if (shown == NULL) {
            shown = beside_the_answers(&x, y, size, english_line((char *)text));
            alpha = lingering_caption(x, y, size, shown, text, alpha);
        } else {
            whole = whole_speech();
        }
    }
    if (whole == NULL && text != NULL && is_caption(text)) {
        whole = shown;
    }
    if (whole == NULL || !keep_subtitle(y, size, shown, whole, alpha)) {
        game_draw_tagged_text_runs(x, y, size, (u8 *)shown, alpha);
    }
    if (text != NULL) {
        end_drawn_parts(&drawn, (char *)text);
    }
}

s32 draw_color_tagged_text(s32 x, s32 y, char *s, s32 max) {
    DrawnText drawn;
    s32 letters;

    begin_drawn_text(&drawn, x, y, gDrawList.size);
    letters = game_draw_color_tagged_text(x, y, english_line(s), max);
    end_drawn_parts(&drawn, s);
    return letters;
}

s32 draw_tagged_text_front(s32 x, s32 y, char *s, s32 max) {
    DrawnText drawn;
    s32 letters;

    begin_drawn_text(&drawn, x, y, gDrawList.size);
    letters = game_draw_tagged_text_front(x, y, english_line(s), max);
    end_drawn_parts(&drawn, s);
    return letters;
}

char **get_card_message_group(s32 id) {
    return english_list(game_get_card_message_group(id));
}

u32 *get_hdd_status_msg_group(s32 id) {
    return (u32 *)english_list((char **)game_get_hdd_status_msg_group(id));
}

u32 *get_hdd_install_msg_group(s32 id) {
    return (u32 *)english_list((char **)game_get_hdd_install_msg_group(id));
}

#ifdef VERSION_F2
char **func_001C1A40(s32 scenario) {
    return english_list(game_func_001C1A40(scenario));
}
#else
char **get_scenario_description_lines(s32 file) {
    return english_list(game_get_scenario_description_lines(file));
}
#endif

char *get_interaction_prompt_string(s32 id) {
    return english_line(game_get_interaction_prompt_string(id));
}

char *get_plain_yes_no_label_unchecked(s32 n) {
    return english_line(game_get_plain_yes_no_label_unchecked(n));
}

char *get_inventory_action_help_text_unchecked(s32 n) {
    return english_line(game_get_inventory_action_help_text_unchecked(n));
}

char *get_inventory_menu_label(s32 n) {
    return english_line(game_get_inventory_menu_label(n));
}

/* ---- Numbers: Japanese text has them in letters twice as wide ------------------------------------------------------------------------------ */

void game_copy_three_digit_glyphs(char *buf, s32 n);
void game_Text_WidenToDoubleByte(u8 *src, u8 *dst);
s32 sprintf(char *to, const char *pattern, ...);
char *strcpy(char *to, const char *from);

void copy_three_digit_glyphs(char *buf, s32 n) {
    if (english_shows()) {
        sprintf(buf, "%d", n);
    } else {
        game_copy_three_digit_glyphs(buf, n);
    }
}

void Text_WidenToDoubleByte(u8 *src, u8 *dst) {
    if (english_shows()) {
        strcpy((char *)dst, (char *)src);
    } else {
        game_Text_WidenToDoubleByte(src, dst);
    }
}

/* Of the numbers on the collection's screens, whose letters are 20 dots high. */
s32 english_digit_width(void) {
    return english_shows() ? 10 : 20;
}

char *get_results_note_text(s32 n) {
    return english_line(game_get_results_note_text(n));
}

/* ---- The pause menu's list of controls ----------------------------------------------------------------------------------------------------- */

s32 keyboard_is_used(void);             /* platform/player.c */

/* The TYPE turns what the controller's buttons do. Keys stay as they are, so their list does. */
s32 listed_layout(s32 type) {
    return prompts_are_ours() && keyboard_is_used() ? 0 : type;
}

/* "You asked {who} for an item": in Japanese the name comes first and the words follow. */
void write_asked_line(char *to, char *pattern, char *name, char *words) {
    static const char WHO[] = "{who}";
    char *place = strstr(words, WHO);

    if (place) {
        sprintf(to, "\n%.*s%s%s", (int)(place - words), words, name, place + sizeof WHO - 1);
    } else {
        sprintf(to, pattern, name, words);
    }
}
