/* What the characters say, letter by letter. The game shows a longer part of the line each frame, and how long that takes, and which letters
   are lost in noise, goes by the Japanese line. So the game keeps working with that, and here the same share of the English line is drawn. */
#include "object.h"
#include "enums/actor_type.h"
#include "port/text/lines.h"
#include "port/text/lingering.h"
#include "speech_update_f1_decls.h"

enum { CODES = 8, NAME = 4, LETTER_WIDTH = 10, SCREEN_MIDDLE = 320, LONGEST = 128, LEAVING = 4 };   /* "<p1><c0>" stands before a line, "<c9>" before what is drawn */
#define NOISE '.'

s32 is_overlay_loaded(s32 number, s32 part);
char *strcpy(char *to, const char *from);
s32 strcmp(const char *a, const char *b);
s32 strlen(const char *text);

static const char *whole_line;

const char *whole_speech(void) { return whole_line; }

static Speech *speech_of(const u8 *drawn) {
    s32 i;

    if (!is_overlay_loaded(2, 0)) {     /* the program that has the speeches */
        return NULL;
    }
    for (i = 0; i < 2; i++) {
        Speech *s = D_00718AC0[i][0];
        if (s != NULL && s->active != 0 && strcmp((char *)drawn, (char *)s->buf) == 0) {
            return s;
        }
    }
    return NULL;
}

/* A name that is called out, as File 2 has it, stands by itself. What lies before it in memory is another name. */
static s32 has_codes(const char *line) {
    return line[0] == '<' && line[3] == '>' && line[4] == '<' && line[7] == '>';
}

/* When `drawn` is a part of a speech, answers that part of the English line, and changes x to where it begins and alpha to how bright it is.
   Else null. */
char *english_speech(const u8 *drawn, s32 *x, s32 y, s32 size, u8 *alpha) {
    static char part[NAME + LONGEST];
    static char all[NAME + LONGEST];
    Speech *s = english_shows() ? speech_of(drawn) : NULL;
    char *line;
    s32 codes;
    s32 length;
    s32 shown;
    s32 i;

    if (s == NULL || s->len <= 0) {
        return NULL;
    }
    codes = has_codes((char *)s->text - CODES) ? CODES : 0;
    line = (char *)s->text - codes;
    if (english_line(line) == line) {
        return NULL;
    }
    line = english_spoken(line, s->who != NULL && s->who->type == ACTOR_TYPE_PLAYER ? s->who->kind : -1, s->unk58) + codes;
    length = strlen(line);
    if (length >= LONGEST) {
        length = LONGEST - 1;
    }
    shown = s->shown >= s->len ? length : length * s->shown / s->len;
    for (i = 0; i < NAME; i++) {
        all[i] = part[i] = drawn[i];
    }
    for (i = 0; i < length; i++) {
        all[NAME + i] = line[i];
    }
    all[NAME + length] = 0;
    whole_line = all;
    for (i = 0; i < shown; i++) {
        s32 letter = i * s->chars / length;
        s32 lost = s->unk67 == 0 && letter < (s32)sizeof s->garbled && s->garbled[letter] != 0 && line[i] != ' ';
        part[NAME + i] = lost ? NOISE : line[i];
    }
    part[NAME + shown] = 0;
    *x = SCREEN_MIDDLE - length * LETTER_WIDTH / 2;
    *alpha = lingering_speech(*x, y, size, part, s->text, length, s->who, s->unk2 == LEAVING, s->unk58, *alpha);
    return part;
}
