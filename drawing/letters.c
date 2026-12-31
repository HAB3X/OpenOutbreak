#include "letters.h"

#include <stdlib.h>
#include <string.h>

#include "../platform/english.h"
#include "../platform/port.h"
#include "prompt_letters.h"

// Smoothing at a letter's right and lower edge looks one dot further. The PS2 repeats the last dot there, so each letter keeps a copy of
// its last column and row beside it.
enum { EDGE = 1, SHEET_WIDTH = 2048, FONTS = 16, PALETTES = 16 };

static struct { GraphicsTexture *texture; int32_t columns, rows; } sheets[FONTS][PALETTES][2];       // upright, and turned
static Letter *waiting;
static uint32_t waiting_count, waiting_room;

static uint8_t dot_number(const LetterSheet *sheet, const uint8_t *letter, int32_t x, int32_t y) {
    if (sheet->turned) {
        int32_t from_top = sheet->size - 1 - x;
        x = y;
        y = from_top;
    }
    if (sheet->packed) {                              // four dots a byte, the left one highest; a line fills whole bytes
        int32_t at = y * ((sheet->size + 3) & ~3) + x;
        return letter[at / 4] >> (6 - at % 4 * 2) & 3;
    }
    int32_t at = y * sheet->size + x;
    return letter[at / 2] >> (at % 2 * 4) & 15;
}

static GraphicsTexture *make_sheet(const Graphics *graphics, const LetterSheet *sheet, int32_t columns, int32_t rows) {
    uint32_t size = (uint32_t)(sheet->count * sheet->bytes_a_letter), cell = (uint32_t)sheet->size + EDGE;
    if (!game_memory_has(sheet->letters, size) || !game_memory_has(sheet->palette, 16 * 4))
        stop_program("font %d is not in the game's memory", sheet->number);
    int32_t height = rows * (int32_t)cell;
    uint8_t (*dots)[4] = calloc((size_t)SHEET_WIDTH * (size_t)height, sizeof *dots);
    if (!dots)
        stop_program("no memory for font %d", sheet->number);
    const uint8_t *letters = game_pointer(sheet->letters), *palette = game_pointer(sheet->palette);
    int32_t last = sheet->size - 1;
    for (int32_t n = 0; n < sheet->count; n++) {
        const uint8_t *letter = letters + n * sheet->bytes_a_letter;
        for (int32_t y = 0; y <= sheet->size; y++)
            for (int32_t x = 0; x <= sheet->size; x++) {
                uint8_t number = dot_number(sheet, letter, x < last ? x : last, y < last ? y : last);
                memcpy(dots[(n / columns * (int32_t)cell + y) * SHEET_WIDTH + n % columns * (int32_t)cell + x], palette + number * 4, 4);
            }
    }
    GraphicsTexture *made = graphics->make_texture(SHEET_WIDTH, height, 1, dots);
    free(dots);
    return made;
}

void letters_add(const Graphics *graphics, const LetterSheet *sheet, uint32_t number, const ShapeCorner *corners) {
    if (sheet->number < 0 || sheet->number >= FONTS || sheet->palette_number < 0 || sheet->palette_number >= PALETTES ||
        number >= (uint32_t)sheet->count)
        stop_program("letter %u of font %d with palette %d", number, sheet->number, sheet->palette_number);
    bool prompt = prompts_are_ours && is_prompt_letter(number);
    __typeof__(&sheets[0][0][0]) kept = &sheets[sheet->number][sheet->palette_number][sheet->turned != 0];
    int32_t cell = sheet->size + EDGE;
    if (!kept->texture && !prompt) {
        kept->columns = SHEET_WIDTH / cell;
        kept->rows = (sheet->count + kept->columns - 1) / kept->columns;
        kept->texture = make_sheet(graphics, sheet, kept->columns, kept->rows);
    }
    if (waiting_count == waiting_room) {
        waiting_room = waiting_room ? waiting_room * 2 : 512;
        waiting = realloc(waiting, waiting_room * sizeof *waiting);
        if (!waiting)
            stop_program("no memory for the step's letters");
    }
    Letter *letter = &waiting[waiting_count++];
    letter->sheet = (uint32_t)(sheet->number * PALETTES + sheet->palette_number);
    float s, t;
    if (prompt) {
        letter->texture = prompt_letter_texture(graphics, number, &s, &t);
    } else {
        letter->texture = kept->texture;
        s = (float)((int32_t)number % kept->columns * cell);
        t = (float)((int32_t)number / kept->columns * cell);
    }
    for (int i = 0; i < 2; i++) {
        letter->corners[i] = corners[i];
        letter->corners[i].s += s;
        letter->corners[i].t += t;
    }
}

Letter *letters_waiting(uint32_t *count) {
    *count = waiting_count;
    return waiting;
}

void letters_forget(void) { waiting_count = 0; }
