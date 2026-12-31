// With language = japanese the text is the disc's own. Outside original mode two things in it change: the names of buttons, and what speaks of a
// console.
#include "japanese.h"

#include <stdio.h>
#include <string.h>

#include "port.h"
#include "prompt.h"
#include "settings.h"

enum { LONGEST_PROMPT = 40 };

// ---- Buttons ------------------------------------------------------------------------------------------------

// The buttons as Japanese lines name them, in Shift-JIS.
static const struct { const char *sign, *name; } SIGNS[] = {
    {"\x81\x9B", "circle"}, {"\x81\x7E", "cross"}, {"\x82\x77", "cross"}, {"\x81\xA2", "triangle"}, {"\x81\xA0", "square"},
    {"\x82\x6B\x82\x50", "l1"}, {"\x82\x71\x82\x50", "r1"}, {"\x82\x6B\x82\x51", "l2"}, {"\x82\x71\x82\x51", "r2"},
    {"L1", "l1"}, {"R1", "r1"}, {"L2", "l2"}, {"R2", "r2"}, {"START", "start"},
};
static const char BUTTON[] = "\x83\x7B\x83\x5E\x83\x93";         // the word for "button", which stands behind a sign

// The mark of the English line that stands for this button: it says in which menu, or whether it attacks.
static bool mark_for(const char *english, const char *button, char *name, size_t room) {
    for (const char *at = strchr(english, '{'); at; at = strchr(at + 1, '{')) {
        snprintf(name, room, "%.*s", (int)strcspn(at + 1, "}"), at + 1);
        const char *plain = strchr(name, ':') ? strchr(name, ':') + 1 : name;
        if (strncmp(plain, button, strlen(button)) == 0 || (strcmp(button, "circle") == 0 && strncmp(plain, "attack", 6) == 0))
            return true;
    }
    return false;
}

// Skips the word "button", which may be broken over two lines; the line break stays.
static const char *after_word(const char *text, char *to, size_t *at) {
    const char *from = text;
    bool broken = false;
    for (const char *want = BUTTON; *want; want += 2) {
        if (*from == '\n') {
            broken = true;
            from++;
        }
        if (strncmp(from, want, 2) != 0)
            return text;
        from += 2;
    }
    if (broken)
        to[(*at)++] = '\n';
    return from;
}

size_t japanese_with_buttons(const char *text, const char *english, char *to, size_t room) {
    size_t at = 0;
    while (*text && at + LONGEST_PROMPT < room) {
        char name[24];
        unsigned i = 0;
        while (i < COUNT(SIGNS) && !(strncmp(text, SIGNS[i].sign, strlen(SIGNS[i].sign)) == 0 && mark_for(english, SIGNS[i].name, name, sizeof name)))
            i++;
        if (i < COUNT(SIGNS)) {
            at += (size_t)prompt_in_text(name, settings.prompts, to + at, LONGEST_PROMPT);
            text = after_word(text + strlen(SIGNS[i].sign), to, &at);
            continue;
        }
        bool two = (uint8_t)*text >= 0x80 && text[1];
        to[at++] = *text++;
        if (two)
            to[at++] = *text++;
    }
    to[at] = '\0';
    return at;
}

// ---- The console ----------------------------------------------------------------------------------------------------------------------------

size_t japanese_for_a_pc(const char *text, char *to, size_t room) {
    size_t at = 0;
    while (*text) {
        const JapaneseWords *words = japanese_words, *end = japanese_words + japanese_word_count;
        while (words < end && strncmp(text, words->disc, strlen(words->disc)) != 0)
            words++;
        bool two = (uint8_t)*text >= 0x80 && text[1] && !((uint8_t)*text >= 0xA1 && (uint8_t)*text <= 0xDF);        // letters of half width have one byte
        size_t from = words < end ? strlen(words->disc) : two ? 2 : 1, size = words < end ? strlen(words->ours) : from;
        if (at + size >= room)
            stop_program("a Japanese line is too long: %.40s", to);
        memcpy(to + at, words < end ? words->ours : text, size);
        at += size;
        text += from;
    }
    to[at] = '\0';
    return at;
}
