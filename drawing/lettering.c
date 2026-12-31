#include "lettering.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/port.h"
#include "../platform/settings.h"
#include "prompt_signs.h"

enum { LETTER = 20, LETTER_BYTES = LETTER * LETTER / 4, SPACE = 6, BETWEEN = 2, SMALL = 8, SMALL_SPACE = 3, SMALL_BETWEEN = 1, FULL_ALPHA = 0x80 };
typedef struct { uint8_t cover[LETTER * LETTER]; int32_t left, width, height; } LetterShape;

void dot_lay(uint8_t *dot, const uint8_t colour[4], int32_t cover) {
    int32_t alpha = cover * colour[3] / 255, below = dot[3] * (FULL_ALPHA - alpha) / FULL_ALPHA, whole = alpha + below;
    if (whole <= 0)
        return;
    for (int i = 0; i < 3; i++)
        dot[i] = (uint8_t)((colour[i] * alpha + dot[i] * below + whole / 2) / whole);
    dot[3] = (uint8_t)whole;
}

void picture_lay(Picture *to, int32_t x, int32_t y, const Picture *from, int32_t left, int32_t top, int32_t width, int32_t height) {
    for (int32_t v = 0; v < height; v++)
        for (int32_t u = 0; u < width; u++)
            if (x + u >= 0 && x + u < to->width && y + v >= 0 && y + v < to->height && left + u < from->width && top + v < from->height) {
                const uint8_t *dot = picture_dot(from, left + u, top + v);
                dot_lay(picture_dot(to, x + u, y + v), dot, 255);
            }
}

// ---- The letters of the disc ---------------------------------------------------------------------------------------------------------------

// The font has 94 letters to a row, as the Japanese standard has them: the wide ones in its first rows, the narrow ones in row 9.
static int32_t letter_place(char letter, bool wide) {
    enum { ROW = 94, WIDE_LETTERS = 2 * ROW, NARROW_LETTERS = 8 * ROW };
    bool plain = (letter >= '0' && letter <= '9') || (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z');
    return (wide && plain ? WIDE_LETTERS : NARROW_LETTERS) + letter - '!';
}

// The same for a Japanese letter, whose two bytes are Shift-JIS: 188 letters to a first byte, two of the standard's rows.
static bool is_japanese(const char *text) { return (uint8_t)text[0] >= 0x81 && text[1]; }

static int32_t japanese_place(const char *text) {
    int32_t first = (uint8_t)text[0], second = (uint8_t)text[1];
    return (first - (first < 0xE0 ? 0x81 : 0xC1)) * 188 + second - 0x40 - (second > 0x7F);
}

static void find_width(LetterShape *shape, int32_t across) {
    int32_t first = across, last = -1;
    for (int32_t i = 0; i < across * shape->height; i++)
        if (shape->cover[i] > 60) {
            int32_t x = i % across;
            first = x < first ? x : first;
            last = x > last ? x : last;
        }
    shape->left = last < 0 ? 0 : first;
    shape->width = last < 0 ? across / 2 : last - first + 1;
}

static LetterShape text_letter(int32_t place) {
    LetterShape shape = {.height = LETTER};
    const uint8_t *dots = disc_letters() + place * LETTER_BYTES;
    for (int32_t i = 0; i < LETTER * LETTER; i++)
        shape.cover[i] = (uint8_t)((dots[i / 4] >> (6 - i % 4 * 2) & 3) * 85);
    find_width(&shape, LETTER);
    return shape;
}

static LetterShape small_letter(char letter) {
    enum { ACROSS = 16, ROWS_BEFORE = 2 };
    const Picture *sheet = disc_picture("FONT8_8.TM2", 0);
    LetterShape shape = {.height = SMALL};
    int32_t place = letter - ' ' + ROWS_BEFORE * ACROSS;
    for (int32_t y = 0; y < SMALL; y++)
        for (int32_t x = 0; x < SMALL; x++) {
            const uint8_t *dot = picture_dot(sheet, place % ACROSS * SMALL + x, place / ACROSS * SMALL + y);
            int32_t alpha = dot[3] > FULL_ALPHA ? FULL_ALPHA : dot[3];
            shape.cover[y * SMALL + x] = (uint8_t)(dot[1] * alpha / FULL_ALPHA);
        }
    find_width(&shape, SMALL);
    return shape;
}

// Draws a run of plain letters into `cover`, a sheet of `across` dots, or only measures it when that is null.
static int32_t run_of_letters(uint8_t *cover, int32_t across, int32_t x, const char *text, size_t length, Letters letters) {
    bool small = letters == LETTERS_SMALL;
    int32_t start = x, size = small ? SMALL : LETTER;
    for (size_t i = 0; i < length; i++) {
        if (text[i] == ' ') {
            x += small ? SMALL_SPACE : SPACE;
            continue;
        }
        bool japanese = !small && is_japanese(text + i);
        LetterShape shape = small ? small_letter(text[i]) : text_letter(japanese ? japanese_place(text + i) : letter_place(text[i], letters == LETTERS_WIDE));
        i += japanese;
        for (int32_t v = 0; cover && v < size; v++)
            for (int32_t u = 0; u < shape.width; u++)
                cover[(v + EDGE) * across + x + u] = shape.cover[v * size + shape.left + u];
        x += shape.width + (small ? SMALL_BETWEEN : BETWEEN);
    }
    return x - start;
}

// ---- A line --------------------------------------------------------------------------------------------------------------------------------------

// The edge of the menus' letters: full beside a letter, then fading. A little stronger than on the disc, whose letters are thicker.
static int32_t edge_at(const uint8_t *cover, int32_t across, int32_t height, int32_t x, int32_t y) {
    static const uint8_t strength[2 * EDGE * EDGE + 1] = {[0] = 255, [1] = 255, [2] = 245, [4] = 215, [5] = 180, [8] = 110, [9] = 70, [10] = 40};
    int32_t most = 0;
    for (int32_t v = -EDGE; v <= EDGE; v++)
        for (int32_t u = -EDGE; u <= EDGE; u++) {
            if (x + u < 0 || x + u >= across || y + v < 0 || y + v >= height)
                continue;
            int32_t here = cover[(y + v) * across + x + u] * strength[u * u + v * v] / 255;
            most = here > most ? here : most;
        }
    return most;
}

static void draw_run(Picture *to, int32_t x, int32_t y, const char *text, size_t length, const WordStyle *style) {
    int32_t height = (style->letters == LETTERS_SMALL ? SMALL : LETTER) + 2 * EDGE;
    int32_t across = run_of_letters(NULL, 0, 0, text, length, style->letters) + 2 * EDGE;
    uint8_t *cover = calloc((size_t)(across * height), 1);
    if (!cover)
        stop_program("no memory for English words");
    run_of_letters(cover, across, EDGE, text, length, style->letters);
    for (int pass = style->edge[3] ? 0 : 1; pass < 2; pass++)
        for (int32_t v = 0; v < height; v++)
            for (int32_t u = 0; u < across; u++) {
                int32_t px = x - EDGE + u, py = y - height / 2 + v;
                if (px < 0 || px >= to->width || py < 0 || py >= to->height)
                    continue;
                int32_t share = pass ? cover[v * across + u] : edge_at(cover, across, height, u, v);
                dot_lay(picture_dot(to, px, py), pass ? style->colour : style->edge, share);
            }
    free(cover);
}

static Prompt read_prompt(const char *from, const char *end, bool short_names) {
    char name[24];
    Prompt prompt;
    snprintf(name, sizeof name, "%.*s", (int)(end - from - 1), from + 1);
    if (!prompt_find(name, short_names, &prompt))
        stop_program("the English pictures name a button that is not known: %s", name);
    return prompt;
}

static bool is_arrow_pair(const Prompt *a, Prompt b) {
    return !a->words[0] && !b.words[0] && a->sign >= SIGN_UP && a->sign <= SIGN_DOWN && b.sign >= SIGN_UP && b.sign <= SIGN_DOWN;
}

// How long the text is up to the next prompt. The second byte of a Japanese letter can be the same as "{".
static size_t plain_length(const char *text) {
    size_t length = 0;
    while (text[length] && text[length] != '{')
        length += is_japanese(text + length) ? 2 : 1;
    return length;
}

int32_t words_line(Picture *to, int32_t x, int32_t y, const char *text, const WordStyle *style) {
    int32_t start = x;
    while (*text) {
        const char *end = *text == '{' ? strchr(text, '}') : NULL;
        if (end) {
            WordStyle own = *style;
            own.letters = style->small_prompts ? LETTERS_SMALL : style->letters;
            Prompt prompt = read_prompt(text, end, style->short_names), second;
            text = end + 1;
            end = *text == '{' ? strchr(text, '}') : NULL;
            if (end && is_arrow_pair(&prompt, second = read_prompt(text, end, style->short_names))) {
                x += prompt_arrow_pair(to, x, y, &prompt, &second, settings.prompts, &own);
                text = end + 1;
            } else {
                x += prompt_sign(to, x, y, &prompt, settings.prompts, &own);
            }
            if (*text == ' ') {                  // the space after a prompt is always the same
                x += AFTER_PROMPT;
                text++;
            }
            continue;
        }
        size_t length = plain_length(text);
        if (to)
            draw_run(to, x, y, text, length, style);
        x += run_of_letters(NULL, 0, 0, text, length, style->letters);
        text += length;
    }
    return x - start;
}
