#include "text_file.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/replace_file.h"

enum { LONGEST_LINE = 4096, LONGEST_FILE = 1 << 18 };        // the longest is the list of servers
static const char OUR_REMARK[] = "#! ";

// ---- What is wrong with a line ----------------------------------------------------------------------------------------------------------

static char remarks[2 * LONGEST_LINE];             // about the line being read, each ended by a line end
static unsigned line_number;
static void (*tell)(const char *line);
static const char *file_name;

void text_file_wrong(const char *format, ...) {
    char text[LONGEST_LINE], line[LONGEST_LINE + 32];
    va_list values;
    va_start(values, format);
    vsnprintf(text, sizeof text, format, values);
    va_end(values);
    for (char *c = text; *c; c++)
        if (!isprint((unsigned char)*c))
            *c = '?';
    snprintf(line, sizeof line, "%s, line %u: %s", file_name, line_number, text);
    tell(line);
    size_t used = strlen(remarks);
    snprintf(remarks + used, sizeof remarks - used, "%s%s\n", OUR_REMARK, text);
}

char *text_file_trimmed(char *text) {
    while (isspace((unsigned char)*text))
        text++;
    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return text;
}

// ---- The file -------------------------------------------------------------------------------------------------------------------------------

// Windows' Notepad can save a file with 2 bytes a letter. The names here need only the plain letters; any other becomes a question mark.
static size_t to_single_bytes(char *text, size_t size) {
    unsigned char *bytes = (unsigned char *)text;
    bool marked_low = size >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE, marked_high = size >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF;
    bool low = marked_low || (size >= 4 && bytes[0] && !bytes[1] && bytes[2] && !bytes[3]);
    bool high = marked_high || (size >= 4 && !bytes[0] && bytes[1] && !bytes[2] && bytes[3]);
    if (!low && !high)
        return size;
    size_t out = 0;
    for (size_t i = marked_low || marked_high ? 2 : 0; i + 1 < size; i += 2) {
        unsigned letter = low ? bytes[i] | (unsigned)bytes[i + 1] << 8 : bytes[i + 1] | (unsigned)bytes[i] << 8;
        text[out++] = letter < 0x80 ? (char)letter : '?';
    }
    return out;
}

static char *read_whole(const char *path, size_t *size) {
    FILE *file = fopen(path, "rb");
    char *text = file ? malloc(LONGEST_FILE + 1) : NULL;
    *size = text ? fread(text, 1, LONGEST_FILE, file) : 0;
    bool bad = file && ferror(file);
    if (file)
        fclose(file);
    if (bad) {
        free(text);
        return NULL;
    }
    if (text) {
        *size = to_single_bytes(text, *size);
        text[*size] = '\0';
    }
    return text;
}

bool text_file_replace(const char *path, const char *text, size_t size, bool keep_old) {
    char beside[1024], old[1024];
    if (snprintf(beside, sizeof beside, "%s.new", path) >= (int)sizeof beside || snprintf(old, sizeof old, "%s.old", path) >= (int)sizeof old)
        return false;
    FILE *file = fopen(beside, "wb");
    if (!file)
        return false;
    bool good = fwrite(text, 1, size, file) == size;
    good = fclose(file) == 0 && good;
    if (good && keep_old) {
        remove(old);
        good = rename(path, old) == 0;
    }
    if (!good || !replace_file(beside, path)) {
        remove(beside);
        return false;
    }
    return true;
}

// Reads one line of the text and copies it to `out`, with what is wrong with it above. Answers where the next line begins.
static char *take_line(char *at, FILE *out, void (*take)(char *text, const char *rest), bool *damaged) {
    char line[LONGEST_LINE];
    size_t length = strcspn(at, "\n");
    char *next = at[length] ? at + length + 1 : at + length;
    if (strncmp(at, OUR_REMARK, sizeof OUR_REMARK - 1) == 0)
        return next;                                 // from last time; what is still wrong is said anew
    remarks[0] = '\0';
    size_t before_remark = strcspn(at, "#\n");
    if (before_remark >= sizeof line) {
        text_file_wrong("this line is too long to be one of these");
    } else {
        memcpy(line, at, before_remark);
        line[before_remark] = '\0';
        char *text = text_file_trimmed(line);
        if (*text)
            take(text, next);
    }
    *damaged |= remarks[0] != '\0';
    fputs(remarks, out);
    fwrite(at, 1, (size_t)(next - at), out);
    return next;
}

bool text_file_read(const char *path, const char *name, void (*take)(char *text, const char *rest), void (*say)(const char *line), bool *damaged) {
    static const char MARK[] = "\xEF\xBB\xBF";                 // some editors begin a file with these three bytes
    size_t size = 0, new_size = 0;
    *damaged = false;
    tell = say;
    file_name = name;
    line_number = 0;
    char *text = read_whole(path, &size), *new_text = NULL;
    FILE *out = text ? tmpfile() : NULL;
    if (!text || !out) {
        free(text);
        return false;
    }
    for (size_t i = 0; i < size; i++)
        if (!text[i])
            text[i] = '?';                                       // nothing may end the text early
    char *at = strncmp(text, MARK, sizeof MARK - 1) == 0 ? text + sizeof MARK - 1 : text;
    while (*at) {
        line_number += strncmp(at, OUR_REMARK, sizeof OUR_REMARK - 1) != 0;
        at = take_line(at, out, take, damaged);
    }
    long written = ftell(out);
    new_text = written > 0 ? malloc((size_t)written) : NULL;
    rewind(out);
    new_size = new_text ? fread(new_text, 1, (size_t)written, out) : 0;
    fclose(out);
    bool changed = new_text && (new_size != size || memcmp(new_text, text, size) != 0);
    if (changed && (*damaged || strstr(text, OUR_REMARK)) && !text_file_replace(path, new_text, new_size, false)) {
        char line[LONGEST_LINE];
        snprintf(line, sizeof line, "%s: the file cannot be changed, so these remarks are not in it", name);
        say(line);
    }
    free(new_text);
    free(text);
    return true;
}
