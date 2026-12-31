// The C library's text work: what the original has in PS2 instructions, and printf. The rest is the original's own C.
#include "english.h"
#include "port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t GAME_CALL g_memset(uint32_t to, int32_t value, uint32_t size) {
    memset(game_pointer(to), value, size);
    return to;
}

uint32_t GAME_CALL g_strlen(uint32_t text) { return (uint32_t)strlen(game_text(text)); }

uint32_t GAME_CALL g_strcpy(uint32_t to, uint32_t from) {
    memmove(game_pointer(to), game_text(from), strlen(game_text(from)) + 1);
    return to;
}

// The original copies upwards in large pieces. Only a block copied onto its own later part would show the difference.
uint32_t GAME_CALL g_memcpy(uint32_t to, uint32_t from, uint32_t size) {
    if (to > from && to - from < size)
        stop_program("memcpy copies %08X onto its own later part at %08X (%u bytes)", from, to, size);
    memmove(game_pointer(to), game_pointer(from), size);
    return to;
}

uint32_t GAME_CALL g_memmove(uint32_t to, uint32_t from, uint32_t size) {
    memmove(game_pointer(to), game_pointer(from), size);
    return to;
}

uint32_t GAME_CALL g_strcat(uint32_t to, uint32_t from) {
    g_strcpy(to + (uint32_t)strlen(game_text(to)), from);
    return to;
}

uint32_t GAME_CALL g_strncpy(uint32_t to, uint32_t from, uint32_t size) {
    size_t length = strnlen(game_text(from), size);
    memmove(game_pointer(to), game_text(from), length);
    memset((char *)game_pointer(to) + length, 0, size - length);
    return to;
}

uint32_t GAME_CALL g_strchr(uint32_t text, int32_t wanted) {
    const char *found = strchr(game_text(text), wanted);
    return found ? game_address(found) : 0;
}

// Answers the difference of the first bytes that differ, as the original does; a PC's strcmp may answer any number.
int32_t GAME_CALL g_strcmp(uint32_t a, uint32_t b) {
    const uint8_t *x = game_pointer(a), *y = game_pointer(b);
    while (*x && *x == *y)
        x++, y++;
    return *x - *y;
}

int32_t GAME_CALL g_strncmp(uint32_t a, uint32_t b, uint32_t size) { return strncmp(game_text(a), game_text(b), size); }

// The C library's strtol. A whole number has 4 bytes on the PS2: what is larger becomes the largest there is. `library` is its own notes.
int32_t GAME_CALL g__strtol_r(uint32_t library, uint32_t text, uint32_t end, int32_t base);
int32_t GAME_CALL g__strtol_r(uint32_t library, uint32_t text, uint32_t end, int32_t base) {
    (void)library;
    char *after;
    long long value = strtoll(game_text(text), &after, base);
    if (end)
        *(uint32_t *)game_pointer(end) = game_address(after);
    return value > INT32_MAX ? INT32_MAX : value < INT32_MIN ? INT32_MIN : (int32_t)value;
}

// The extra arguments of a printf-like call: 8 bytes each, wherever `next` points.
static uint64_t next_value(uint32_t *next) {
    uint64_t value;
    memcpy(&value, game_pointer(*next), sizeof value);
    *next += 8;
    return value;
}

// Which text a %s shows for an address: the text there, or its English.
typedef uint32_t (*LineOf)(uint32_t text);
static uint32_t as_it_is(uint32_t text) { return text; }

// One gap in the pattern, from after its % on. Answers the length written, or would have.
static int one_value(char *to, size_t room, const char **pattern, uint32_t *next, LineOf line_of) {
    char gap[32] = "%";
    size_t n = 1;
    bool wide = false;
    const char *p = *pattern;
    for (; *p && strchr("-+ #0123456789.*hl", *p); p++) {
        if (*p == '*')
            n += (size_t)snprintf(gap + n, sizeof gap - n, "%d", (int)next_value(next));
        else if (*p == 'l')
            wide = true;                       // the PS2's long has 8 bytes
        else if (*p != 'h')
            gap[n++] = *p;
        if (n > sizeof gap - 5)
            stop_program("a printf pattern the port does not read: %s", *pattern);
    }
    char kind = *p;
    *pattern = p + (kind != 0);
    if (kind == '%')
        return snprintf(to, room, "%%");
    if (kind && strchr("dixXuo", kind)) {
        uint64_t value = next_value(next);
        if (wide) {
            memcpy(gap + n, (char[]){'l', 'l', kind, 0}, 4);
            return snprintf(to, room, gap, (unsigned long long)value);
        }
        memcpy(gap + n, (char[]){kind, 0}, 2);
        return snprintf(to, room, gap, (unsigned)value);
    }
    memcpy(gap + n, (char[]){kind, 0}, 2);
    if (kind == 'c')
        return snprintf(to, room, gap, (int)next_value(next));
    if (kind == 's') {
        uint32_t text = (uint32_t)next_value(next);
        return snprintf(to, room, gap, text ? game_text(line_of(text)) : "(null)");
    }
    if (kind && strchr("fegEG", kind)) {
        double value;
        uint64_t bits = next_value(next);
        memcpy(&value, &bits, sizeof value);
        return snprintf(to, room, gap, value);
    }
    stop_program("a printf pattern the port does not read: %s", gap);
}

static int32_t write_text(char *to, size_t room, const char *pattern, uint32_t next, LineOf line_of) {
    size_t at = 0;
    while (*pattern) {
        const char *p = pattern + 1;
        if (*pattern == '%') {
            at += (size_t)one_value(to + at, room - at, &p, &next, line_of);
        } else {
            to[at++] = *pattern;
        }
        pattern = p;
        if (at + 1 >= room)
            stop_program("a printf result of over %zu bytes", room);
    }
    to[at] = 0;
    return (int32_t)at;
}

int32_t GAME_CALL g_vsprintf(uint32_t to, uint32_t pattern, uint32_t values) {
    return write_text(game_pointer(to), 0x10000, game_text(pattern), values, as_it_is);
}

int32_t GAME_CALL g_sprintf(uint32_t to, uint32_t pattern, uint32_t values) { return g_vsprintf(to, pattern, values); }

int32_t GAME_CALL g_printf(uint32_t pattern, uint32_t values) {
    char line[4096];
    int32_t length = write_text(line, sizeof line, game_text(pattern), values, as_it_is);
    line[strcspn(line, "\r\n")] = 0;
    if (line[0])
        log_line("the game prints: %s", line);
    return length;
}

// ---- The same for the files of port/text_files.tsv, which build lines for the screen: English parts in, English lines out --------------

uint32_t GAME_CALL g_line_strlen(uint32_t text) { return g_strlen(english_line(text)); }
uint32_t GAME_CALL g_line_strcpy(uint32_t to, uint32_t from) { return g_strcpy(to, english_line(from)); }
uint32_t GAME_CALL g_line_strcat(uint32_t to, uint32_t from) { return g_strcat(to, english_line(from)); }

int32_t GAME_CALL g_line_sprintf(uint32_t to, uint32_t pattern, uint32_t values) {
    return write_text(game_pointer(to), 0x10000, game_text(english_line(pattern)), values, english_line);
}

// A line of an item or a file, which the disc has with every bit turned round.
void GAME_CALL g_line_String_CopyInverted(uint32_t from, uint32_t to) {
    const uint8_t *source = game_pointer(from);
    uint8_t *turned = game_pointer(to);
    while (*source && *source != 0xFF)
        *turned++ = *source++ ^ 0xFF;
    *turned = 0;
    g_line_strcpy(to, to);
}

// File 2's name for the same.
void GAME_CALL g_line_decode_ff_xor_message_string(uint32_t from, uint32_t to) { g_line_String_CopyInverted(from, to); }
