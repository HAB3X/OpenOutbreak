#include "prompt_signs.h"

#include <string.h>

enum { FULL = 0x80, ICON = 16, ARROW = 8, PLATE_SIDES = 5, ROUND_SIDES = 5 };
static const char SIGNS_FILE[] = "demo_com.tex";
enum { BUTTONS_PICTURE = 5, ARROWS_PICTURE = 6 };
static const int16_t button_places[][2] = {[SIGN_SQUARE] = {298, 449}, [SIGN_CIRCLE] = {314, 449}, [SIGN_CROSS] = {298, 465}, [SIGN_TRIANGLE] = {314, 465}};
static const int16_t arrow_places[][2] = {[SIGN_UP] = {0, 496}, [SIGN_LEFT] = {16, 496}, [SIGN_RIGHT] = {32, 496}, [SIGN_DOWN] = {48, 496}};
static const WordStyle small_white = {.letters = LETTERS_SMALL, .colour = {0xE8, 0xE8, 0xE8, FULL}};

static const Picture *signs_picture(int32_t number) { return disc_picture(SIGNS_FILE, number_on_disc(SIGNS_FILE, number)); }

static void set_dot(Picture *to, int32_t x, int32_t y, const uint8_t colour[4]) {
    if (x >= 0 && x < to->width && y >= 0 && y < to->height)
        dot_lay(picture_dot(to, x, y), colour, 255);
}

// ---- What stands on a plate ----------------------------------------------------------------------------------------------------------------------------

static bool is_arrow(const Prompt *prompt) { return prompt->sign >= SIGN_UP && prompt->sign <= SIGN_DOWN; }

// The white middle of one of the menus' small arrows, without its blue edge.
static void draw_arrow(Picture *to, int32_t x, int32_t y, PromptSign sign) {
    const Picture *from = signs_picture(ARROWS_PICTURE);
    static const uint8_t white[4] = {0xE8, 0xE8, 0xE8, FULL};
    for (int32_t v = 0; v < ICON; v++)
        for (int32_t u = 0; u < ICON; u++) {
            const uint8_t *dot = picture_dot(from, arrow_places[sign][0] + u, arrow_places[sign][1] + v);
            int32_t cover = (dot[1] - 96) * 255 / 159;           // the edge is blue: it has little green
            int32_t px = x + u - (ICON - ARROW) / 2, py = y - ICON / 2 + v;
            if (cover > 0 && px >= 0 && px < to->width && py >= 0 && py < to->height)
                dot_lay(picture_dot(to, px, py), white, cover);
        }
}

enum { GAP = 2 };                               // between a word and its arrow

static int32_t face_width(const Prompt *prompt) {
    int32_t words = prompt->words[0] ? words_line(NULL, 0, 0, prompt->words, &small_white) - 1 : 0;
    return words + (words && is_arrow(prompt) ? GAP : 0) + (is_arrow(prompt) ? ARROW : 0);
}

static void draw_face(Picture *to, int32_t x, int32_t y, const Prompt *prompt) {
    if (prompt->words[0])
        words_line(to, x, y, prompt->words, &small_white);
    if (is_arrow(prompt))
        draw_arrow(to, x + face_width(prompt) - ARROW, y, prompt->sign);
}

// ---- The grey plate ------------------------------------------------------------------------------------------------------------------------------------------

// The plate of SELECT with other words on it: its light upper edge, its face and its dark lower edge, and its cut corners.
static int32_t draw_key(Picture *to, int32_t x, int32_t y, const Prompt *prompt) {
    enum { PLATE_X = 172, PLATE_Y = 472, LOWER = 14 };
    static const int8_t cut[PLATE_HEIGHT] = {[0] = 3, [1] = 2, [2] = 1, [14] = 1, [15] = 2};
    int32_t inside = face_width(prompt), width = inside + 2 * PLATE_SIDES;
    if (width < PLATE_HEIGHT)
        width = PLATE_HEIGHT;
    if (!to)
        return width;
    const Picture *from = signs_picture(ARROWS_PICTURE);
    const uint8_t *light = picture_dot(from, PLATE_X, PLATE_Y), *face = picture_dot(from, PLATE_X, PLATE_Y + 1),
                  *dark = picture_dot(from, PLATE_X, PLATE_Y + PLATE_HEIGHT - 1);
    for (int32_t v = 0; v < PLATE_HEIGHT; v++)
        for (int32_t u = cut[v]; u < width - cut[v]; u++)
            set_dot(to, x + u, y - PLATE_HEIGHT / 2 + v, v == 0 || (u == cut[v] && v < LOWER) ? light : v >= LOWER ? dark : face);
    draw_face(to, x + (width - inside) / 2, y, prompt);
    return width;
}

// ---- The round button ----------------------------------------------------------------------------------------------------------------------------------------

// The disc has the button only with a sign on it. The four signs cover different dots, so the middle one of the four values is the button.
static const uint8_t *bare_button(int32_t x, int32_t y) {
    static uint8_t button[ICON * ICON][4];
    static bool made;
    for (int32_t i = 0; !made && i < ICON * ICON * 4; i++) {
        uint8_t values[4];
        for (int k = 0; k < 4; k++)
            values[k] = picture_dot(signs_picture(BUTTONS_PICTURE), button_places[SIGN_SQUARE + k][0] + i / 4 % ICON,
                                    button_places[SIGN_SQUARE + k][1] + i / 4 / ICON)[i % 4];
        for (int a = 0; a < 3; a++)
            for (int b = 0; b < 3 - a; b++)
                if (values[b] > values[b + 1]) {
                    uint8_t swapped = values[b];
                    values[b] = values[b + 1];
                    values[b + 1] = swapped;
                }
        button[i / 4][i % 4] = (uint8_t)((values[1] + values[2]) / 2);
    }
    made = true;
    return button[y * ICON + x];
}

static int32_t draw_round(Picture *to, int32_t x, int32_t y, const Prompt *prompt) {
    int32_t inside = face_width(prompt), width = inside + 2 * ROUND_SIDES;
    if (width < ICON)
        width = ICON;
    if (!to)
        return width;
    for (int32_t v = 0; v < ICON; v++)
        for (int32_t u = 0; u < width; u++) {
            int32_t column = u < ICON / 2 ? u : u >= width - ICON / 2 ? u - width + ICON : ICON / 2;      // the middle is drawn out
            set_dot(to, x + u, y - ICON / 2 + v, bare_button(column, v));
        }
    draw_face(to, x + (width - inside) / 2, y, prompt);
    return width;
}

// ---- Brackets --------------------------------------------------------------------------------------------------------------------------------------------------

static int32_t draw_large_arrow(Picture *to, int32_t x, int32_t y, PromptSign sign, bool small) {
    if (to && small)
        draw_arrow(to, x, y, sign);
    else if (to)
        picture_lay(to, x - 3, y - ICON / 2, signs_picture(ARROWS_PICTURE), arrow_places[sign][0], arrow_places[sign][1], ICON, ICON);
    return small ? ARROW + 1 : ICON - 4;
}

static int32_t draw_brackets(Picture *to, int32_t x, int32_t y, const Prompt *prompt, const Prompt *second, const WordStyle *style) {
    int32_t start = x;
    x += words_line(to, x, y, "[", style);
    if (prompt->words[0])
        x += words_line(to, x, y, prompt->words, style);
    if (is_arrow(prompt))
        x += draw_large_arrow(to, x, y, prompt->sign, style->letters == LETTERS_SMALL);
    if (second)
        x += draw_large_arrow(to, x, y, second->sign, style->letters == LETTERS_SMALL);
    x += words_line(to, x, y, "]", style);
    return x - start;
}

int32_t prompt_arrow_pair(Picture *to, int32_t x, int32_t y, const Prompt *first, const Prompt *second, PromptLook look, const WordStyle *style) {
    if (look == PROMPTS_BRACKETS)
        return draw_brackets(to, x, y, first, second, style);
    int32_t width = prompt_sign(to, x, y, first, look, style) + 1;
    return width + prompt_sign(to, x + width, y, second, look, style);
}

int32_t prompt_sign(Picture *to, int32_t x, int32_t y, const Prompt *prompt, PromptLook look, const WordStyle *style) {
    if (prompt->sign >= SIGN_SQUARE) {
        if (to)
            picture_lay(to, x, y - ICON / 2, signs_picture(BUTTONS_PICTURE), button_places[prompt->sign][0], button_places[prompt->sign][1],
                        ICON, ICON);
        return ICON;
    }
    return look == PROMPTS_KEYS ? draw_key(to, x, y, prompt) : look == PROMPTS_ROUND ? draw_round(to, x, y, prompt) :
                                                                                      draw_brackets(to, x, y, prompt, NULL, style);
}
