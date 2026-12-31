#include "english_pictures.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/english.h"
#include "../input/input.h"
#include "../platform/port.h"

const EnglishPicture *english_picture_find(const uint8_t *dots, uint32_t size, int32_t width, int32_t height) {
    if (!prompts_are_ours)
        return NULL;
    uint64_t key = 0;
    for (int32_t i = 0; i < english_picture_count; i++) {
        const EnglishPicture *picture = &english_picture_list[i];
        if (picture->width != width || picture->height != height)
            continue;
        if (!key)
            key = line_key((const char *)dots, size);
        if (picture->key == key)
            return picture;
    }
    return NULL;
}

enum { LONGEST_LINE = 160 };

// ---- Words and pieces ---------------------------------------------------------------------------------------------------------------------------------

static int32_t count_lines(const PictureWords *words) {
    int32_t lines = 1;
    for (const char *c = words->text; c && *c; c++)
        lines += *c == '\n';
    return lines;
}

// Lines one under the other, all from the same left end. Answers how wide the longest is.
static int32_t put_lines(Picture *to, int32_t x, int32_t y, const char *text, const WordStyle *style) {
    int32_t widest = 0;
    for (;; y += LINE_HEIGHT) {
        char line[LONGEST_LINE];
        size_t length = strcspn(text, "\n");
        if (length >= sizeof line)
            stop_program("a line in a picture is too long: %.40s", text);
        memcpy(line, text, length);
        line[length] = '\0';
        int32_t width = words_line(to, x, y, line, style);
        widest = width > widest ? width : widest;
        if (!text[length])
            return widest;
        text += length + 1;
    }
}

static int32_t put_words(Picture *to, int32_t x, int32_t y, const PictureWords *words, const WordStyle *style) {
    int32_t start = x;
    if (words->text)
        return put_lines(to, x, y, words->text, style);
    for (int32_t i = 0; i < words->piece_count; i++) {
        const PicturePiece *piece = &words->pieces[i];
        int32_t width = piece->box.right - piece->box.left, height = piece->box.bottom - piece->box.top;
        if (to)
            picture_lay(to, x, y - height / 2, disc_picture(piece->file, piece->number), piece->box.left, piece->box.top, width, height);
        x += width;
    }
    return x - start;
}

// In Japanese a sign is its keys and then the disc's own words, cut from the part.
static int32_t put_sign(Picture *to, int32_t x, int32_t y, const EnglishPicture *picture, const PictureSign *sign, const WordStyle *style) {
    if (english_is_on || (sign->disc_words[1] == 0 && !sign->own_japanese) || !strchr(sign->words.text, '}'))
        return put_words(to, x, y, &sign->words, style);
    if (sign->own_japanese)
        return words_line(to, x, y, sign->own_japanese, style);
    char keys[LONGEST_LINE];
    snprintf(keys, sizeof keys, "%s", sign->words.text);
    char *end = strrchr(keys, '}') + 1;
    snprintf(end, sizeof keys - (size_t)(end - keys), "%s", sign->also && input_last_device() < FIRST_CONTROLLER ? sign->also : "");
    int32_t width = words_line(to, x, y, keys, style);
    if (sign->disc_words[1] > 0) {
        int32_t left = sign->box.left + sign->disc_words[0], across = sign->disc_words[1] - sign->disc_words[0], down = sign->box.bottom - sign->box.top;
        width += AFTER_PROMPT / 2;                       // the Japanese words are longer
        if (to)
            picture_lay(to, x + width, y - down / 2, disc_picture(picture->file, picture->number), left, sign->box.top, across, down);
        width += across;
    }
    return width;
}

bool english_sign_can_show(const PictureSign *sign) {
    const char *text = sign->words.text;
    bool only_keys = text && strchr(text, '}') && !strrchr(text, '}')[1];
    if (sign->english_only && !english_is_on)
        return false;
    return english_is_on || (text && !*text) || (sign->line < 0 && text && strchr(text, '{') && (sign->disc_words[0] >= 0 || sign->own_japanese || only_keys));
}

static int32_t side_place(int32_t left, int32_t right, int32_t width, WordSide side) {
    return side == WORDS_LEFT ? left : side == WORDS_RIGHT ? right - width : (left + right - width) / 2;
}

// ---- Edits -------------------------------------------------------------------------------------------------------------------------------------------------

// Only grounds that are known for certain: clear, one plain colour, or the same ground elsewhere in the picture. Nothing is made up.
static void restore_ground(Picture *picture, const PictureEdit *edit) {
    static const uint8_t clear[4];
    for (int32_t y = edit->box.top; y < edit->box.bottom && edit->ground != GROUND_KEPT; y++)
        for (int32_t x = edit->box.left; x < edit->box.right; x++)
            memcpy(picture_dot(picture, x, y), edit->ground == GROUND_PLAIN ? edit->plain : edit->ground == GROUND_CLEAR ? clear :
                   picture_dot(picture, edit->same_left + x - edit->box.left, edit->same_top + y - edit->box.top), 4);
}

void english_picture_edit(const EnglishPicture *picture, Picture *colours) {
    if (!english_is_on)
        return;
    for (int32_t i = 0; i < picture->edit_count; i++)
        restore_ground(colours, &picture->edits[i]);
    for (int32_t i = 0; i < picture->edit_count; i++) {
        const PictureEdit *edit = &picture->edits[i];
        int32_t width = put_words(NULL, 0, 0, &edit->words, &edit->words.style);
        if (width)
            put_words(colours, side_place(edit->box.left, edit->box.right, width, edit->words.side), (edit->box.top + edit->box.bottom) / 2,
                      &edit->words, &edit->words.style);
    }
}

uint32_t row_has;

// ---- Signs -------------------------------------------------------------------------------------------------------------------------------------------------------

static bool is_near(float a, float b) { return fabsf(a - b) < 1.6f; }          // some of the game's lists end a dot early

// A part that has a sign at other places only: a screen that the list does not know yet.
static void report_unknown_place(const EnglishPicture *picture, const PictureSign *sign, float x) {
    static const PictureSign *told[64];
    for (unsigned i = 0; i < COUNT(told); i++) {
        if (told[i] == sign)
            return;
        if (!told[i]) {
            told[i] = sign;
            log_line("no English for the part %d, %d of picture %010llx, drawn at %.0f", sign->box.left, sign->box.top, (unsigned long long)picture->key,
                     (double)x);
            return;
        }
    }
}

const PictureSign *english_sign_find(const EnglishPicture *picture, const float from[2], const float to[2], float x) {
    const PictureSign *elsewhere = NULL;
    for (int32_t i = 0; i < picture->sign_count; i++) {
        const PictureSign *sign = &picture->signs[i];
        bool same_part = is_near(from[0], sign->box.left) && is_near(from[1], sign->box.top) && is_near(to[0], sign->box.right) &&
                         is_near(to[1], sign->box.bottom);
        if (sign->keys_only && input_last_device() >= FIRST_CONTROLLER)
            continue;
        if (!english_sign_can_show(sign))
            continue;
        if (same_part && (sign->at < 0 || is_near(x, sign->at)))
            return sign;
        elsewhere = same_part && !sign->keys_only ? sign : elsewhere;
    }
    if (elsewhere)
        report_unknown_place(picture, elsewhere, x);
    return NULL;
}

static int32_t room_of(const PictureSign *sign) { return !english_is_on && sign->japanese[0] >= 0 ? sign->japanese[1] : sign->room; }

static bool is_in_row(const PictureSign *sign, int16_t row) {
    return sign->row == row && (!sign->when || (row_has & sign->when)) && english_sign_can_show(sign);
}

static WordStyle style_at(const PictureSign *sign, int step) {
    WordStyle style = sign->words.style;
    style.short_names = step > 0;
    style.small_prompts = step > 1;
    return style;
}

static int32_t width_at(const EnglishPicture *picture, const PictureSign *sign, int step) {
    WordStyle style = style_at(sign, step);
    return put_sign(NULL, 0, 0, picture, sign, &style);
}

// Whether all signs of a row fit with names this short and small. The space between them comes in `between`. The Japanese words are longer: names
// get smaller for them before the space is less than half, and at the last it may be a ninth.
static bool row_fits(const EnglishPicture *picture, int16_t row, int step, bool last, int32_t *between) {
    enum { MOST_BETWEEN = 34 };
    int32_t count = 0, width = 0;
    bool fits = true, shared = picture->rows[row].left >= 0;
    for (int32_t i = 0; i < picture->sign_count; i++)
        if (is_in_row(&picture->signs[i], row)) {
            int32_t own = width_at(picture, &picture->signs[i], step);
            fits &= shared || own <= room_of(&picture->signs[i]);
            width += own;
            count++;
        }
    if (shared) {
        *between = (picture->rows[row].right - picture->rows[row].left - width) / (count > 1 ? count - 1 : 1);
        fits = *between >= picture->rows[row].least / (english_is_on ? 1 : last ? 9 : 2);
        *between = *between > MOST_BETWEEN ? MOST_BETWEEN : *between;
    }
    return fits;
}

// Where a sign begins in a row that is in the middle of its room.
static float place_in_row(const EnglishPicture *picture, const PictureSign *sign, int step, int32_t between) {
    int32_t before = 0, whole = -between;
    for (int32_t i = 0; i < picture->sign_count; i++)
        if (is_in_row(&picture->signs[i], sign->row)) {
            before = &picture->signs[i] == sign ? whole + between : before;
            whole += width_at(picture, &picture->signs[i], step) + between;
        }
    const PictureRow *row = &picture->rows[sign->row];
    return (float)(row->left + row->right - whole) / 2 + (float)before;
}

// The names of keys get shorter, and then smaller, until there is room: for the whole row, so that it keeps one size.
SignLayout english_sign_layout(const EnglishPicture *picture, const PictureSign *sign) {
    enum { STEPS = 3 };
    int step = 0;
    int32_t between = 0;
    bool fits = false;
    for (;; step++) {
        fits = sign->row >= 0 ? row_fits(picture, sign->row, step, step == STEPS - 1, &between) : width_at(picture, sign, step) <= room_of(sign);
        if (fits || step == STEPS - 1)
            break;
    }
    SignLayout layout = {.style = style_at(sign, step), .x = -1, .width = width_at(picture, sign, step), .fits = fits};
    if (sign->row >= 0 && picture->rows[sign->row].left >= 0)
        layout.x = place_in_row(picture, sign, step, between);
    else if (!english_is_on && sign->japanese[0] >= 0)
        layout.x = (float)side_place(sign->japanese[0], sign->japanese[0], layout.width, sign->words.side);
    else if (sign->place >= 0 && (english_is_on || sign->words.side == WORDS_LEFT))        // elsewhere the place goes with the English words beside it
        layout.x = (float)side_place(sign->place, sign->place, layout.width, sign->words.side);
    return layout;
}

Picture english_sign_draw(const EnglishPicture *picture, const PictureSign *sign, const SignLayout *layout, int32_t *first) {
    enum { ONE_LINE = LINE_HEIGHT + 2 * SIGN_EDGE };
    Picture drawn = picture_new(layout->width + 2 * SIGN_EDGE, ONE_LINE + (count_lines(&sign->words) - 1) * LINE_HEIGHT);
    *first = ONE_LINE / 2;
    put_sign(&drawn, SIGN_EDGE, *first, picture, sign, &layout->style);
    return drawn;
}
