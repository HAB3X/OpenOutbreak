#include "prompt_letters.h"

#include <string.h>

#include "../platform/port.h"
#include "prompt_signs.h"
#include "textures.h"

// Rows 10 to 12 of the Japanese letters' table are empty in every font of the game.
enum { ROW = 94, FIRST = 9 * ROW, PIECES = 3 * ROW, PIECE = 20, ACROSS = 64, MOST_KEPT = 96 };

static struct { Prompt prompt; PromptLook look; uint16_t first, count; } kept[MOST_KEPT];
static int kept_count;
static uint32_t used;
static Picture sheet;
static GraphicsTexture *texture;
static bool changed;

static const WordStyle style = {.letters = LETTERS_TEXT, .colour = {0xFF, 0xFF, 0xFF, 0x80}};      // the line's own colour is laid over it

// Shift-JIS writes two rows of the table with one first byte.
static void write_letter(uint32_t number, char to[2]) {
    uint32_t row = number / ROW, place = number % ROW;
    to[0] = (char)(0x81 + row / 2);
    to[1] = (char)(row % 2 ? 0x9F + place : 0x40 + place + (place >= 0x3F));
}

int prompt_letters(const Prompt *prompt, PromptLook look, char *to, size_t room) {
    int i = 0;
    while (i < kept_count && (kept[i].look != look || kept[i].prompt.sign != prompt->sign || strcmp(kept[i].prompt.words, prompt->words) != 0))
        i++;
    if (i == kept_count) {
        uint32_t width = (uint32_t)prompt_sign(NULL, 0, 0, prompt, look, &style), count = (width + PIECE) / PIECE;
        if (kept_count == MOST_KEPT || used + count > PIECES) {        // a player who tries every look and key: start again
            i = kept_count = 0;
            used = 0;
        }
        if (!sheet.dots)
            sheet = picture_new(ACROSS * PIECE, (PIECES + ACROSS - 1) / ACROSS * PIECE);
        Picture whole = picture_new((int32_t)count * PIECE, PIECE);
        // It ends where its letters end: the space before the next word is then always the same.
        prompt_sign(&whole, whole.width - (int32_t)width, PIECE / 2, prompt, look, &style);
        for (uint32_t k = 0; k < count; k++)
            for (int32_t y = 0; y < PIECE; y++)
                memcpy(picture_dot(&sheet, (int32_t)((used + k) % ACROSS) * PIECE, (int32_t)((used + k) / ACROSS) * PIECE + y),
                       picture_dot(&whole, (int32_t)k * PIECE, y), PIECE * 4);
        picture_free(&whole);
        kept[i].prompt = *prompt;
        kept[i].look = look;
        kept[i].first = (uint16_t)used;
        kept[i].count = (uint16_t)count;
        kept_count++;
        used += count;
        changed = true;
    }
    int at = 0;
    for (uint32_t k = 0; k < kept[i].count && (size_t)at + 2 < room; k++, at += 2)
        write_letter(FIRST + kept[i].first + k, to + at);
    to[at] = '\0';
    return at;
}

bool is_prompt_letter(uint32_t number) { return number >= FIRST && number < FIRST + PIECES; }

GraphicsTexture *prompt_letter_texture(const Graphics *graphics, uint32_t number, float *s, float *t) {
    if (!sheet.dots)
        sheet = picture_new(ACROSS * PIECE, (PIECES + ACROSS - 1) / ACROSS * PIECE);
    if (!texture || changed) {
        if (texture)
            texture_free_later(texture);
        texture = graphics->make_texture(sheet.width, sheet.height, 1, sheet.dots);
        changed = false;
    }
    *s = (float)((number - FIRST) % ACROSS * PIECE);
    *t = (float)((number - FIRST) / ACROSS * PIECE);
    return texture;
}
