// Gives the game the English for its own lines. The lines on the disc are never changed: whoever draws or measures one asks here first
// (port/text/), and gets the address of the English, which lies in memory that the PS2 did not have.
#include "english.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../input/input.h"
#include "../drawing/english_pictures.h"
#include "card_folder.h"
#include "disc_names.h"
#include "japanese.h"
#include "port.h"
#include "prompt.h"
#include "settings.h"

enum { LONGEST_PROMPT = 56, LONGEST_ENGLISH = 0x1000 };

bool english_is_on, prompts_are_ours;
static uint32_t *line_places, *list_places;      // where the English of each line lies; 0: not asked for yet
static uint32_t next_place = GAME_ENGLISH;

static bool is_ours(uint32_t address) { return address >= GAME_ENGLISH && address < GAME_ENGLISH_END; }

static uint32_t new_place(size_t size) {
    uint32_t place = next_place;
    if (size > GAME_ENGLISH_END - next_place)
        stop_program("the English text fills its %d KB", (GAME_ENGLISH_END - GAME_ENGLISH) >> 10);
    next_place += ((uint32_t)size + 3) & ~3u;
    return place;
}

static const EnglishLine *find(const EnglishLine *lines, uint32_t count, uint64_t key) {
    uint32_t low = 0, high = count;
    while (low < high) {
        uint32_t middle = (low + high) / 2;
        if (lines[middle].key < key)
            low = middle + 1;
        else
            high = middle;
    }
    return low < count && lines[low].key == key ? &lines[low] : NULL;
}

static const char FROM_DISC[] = "{disc}";         // in the tables: the disc has this name in English itself

static void take_disc_name(const char *japanese, size_t length, const char *english) {
    const EnglishLine *line = find(english_lines, english_line_count, line_key(japanese, length));
    if (!line || strcmp(line->english, FROM_DISC) != 0 || line_places[line - english_lines])
        return;
    uint32_t place = new_place(strlen(english) + 1);
    strcpy(game_pointer(place), english);
    line_places[line - english_lines] = place;
}

void english_start(bool english) {
    english_is_on = english;
    prompts_are_ours = true;
    line_places = calloc(english_line_count + 1, sizeof *line_places);
    list_places = calloc(english_list_count + 1, sizeof *list_places);
    if (!line_places || !list_places || !game_memory_open(GAME_ENGLISH, GAME_ENGLISH_END - GAME_ENGLISH))
        stop_program("no memory for the English text");
    disc_names_read(take_disc_name);
}

// What stands after {or} is for a controller.
static const char *part_for_device(const char *english, size_t *length) {
    const char *other = strstr(english, "{or}");
    *length = other ? (size_t)(other - english) : strlen(english);
    if (!other || input_last_device() < FIRST_CONTROLLER)
        return english;
    *length = strlen(other + 4);
    return other + 4;
}

size_t english_with_prompts(const char *english, char *to, size_t room) {
    size_t at = 0, length;
    english = part_for_device(english, &length);
    for (const char *stop = english + length; english < stop;) {
        const char *end = *english == '{' ? strchr(english, '}') : NULL;
        if (at + LONGEST_PROMPT >= room)
            stop_program("an English line is too long: %.40s", to);
        if (!end) {
            to[at++] = *english++;
            continue;
        }
        char name[24];
        snprintf(name, sizeof name, "%.*s", (int)(end - english - 1), english + 1);
        const char *words = strcmp(name, "who") == 0 ? "{who}"                       // write_asked_line in port/text/lines.c puts the name there
                          : strcmp(name, "save_problem") == 0 ? card_problem() : strcmp(name, "save_folder") == 0 ? card_place() : NULL;
        at += (size_t)(words ? snprintf(to + at, LONGEST_PROMPT, "%s", words) : prompt_in_text(name, settings.prompts, to + at, LONGEST_PROMPT));
        english = end + 1;
    }
    to[at] = '\0';
    return at;
}

static size_t count_prompts(const char *english) {
    size_t count = 0;
    for (; *english; english++)
        count += *english == '{';
    return count;
}

// Half as wide letters take one place on a line, Japanese ones two; colour marks none.
static size_t width(const char *text, size_t length) {
    size_t places = 0;
    for (size_t i = 0; i < length; i++) {
        if (text[i] == '<' && i + 3 < length && text[i + 3] == '>')
            i += 3;
        else
            places++;
    }
    return places;
}

// What follows a line on the disc has work to do: the mark that asks for a button, or the room before the words Yes and No.
static size_t add_ending(char *to, size_t at, const char *text, size_t length) {
    static const char *const marks[] = {"\x81\xA5", "\x81\x40"};
    for (unsigned i = 0; i < COUNT(marks); i++)
        if (length > 2 && memcmp(text + length - 2, marks[i], 2) == 0) {
            memcpy(to + at, marks[i], 2);
            at += 2;
        }
    if (length && text[length - 1] == ' ')
        for (size_t wide = width(text, length), now = width(to, at); now < wide; now++)
            to[at++] = ' ';
    to[at] = '\0';
    return at;
}

static uint32_t place_line(uint32_t *place, const char *english, const char *text, size_t length) {
    size_t prompts = count_prompts(english);
    if (*place && !prompts)
        return *place;
    char filled[LONGEST_ENGLISH + 0x100];
    size_t size = add_ending(filled, english_with_prompts(english, filled, LONGEST_ENGLISH), text, length);
    if (!*place)                                      // the words of a prompt change with the device used last
        *place = new_place(size + 1 + prompts * LONGEST_PROMPT);
    memcpy(game_pointer(*place), filled, size + 1);
    return *place;
}

// Signs, and wide digits and Latin letters, need no English: the first two rows of the Japanese letters' table.
static bool has_japanese(const char *text) {
    for (const uint8_t *c = (const uint8_t *)text; *c; c++) {
        if (*c < 0x80)
            continue;
        if (c[0] > 0x82 || (c[0] == 0x82 && c[1] > 0x9A))
            return true;
        if (!*++c)
            break;
    }
    return false;
}

// The item files keep their text with every bit turned round. The game measures it like that, before it turns it back to draw it.
static bool is_turned_round(const char *text, size_t length) {
    char turned[LONGEST_ENGLISH];
    if (length > sizeof turned)
        return false;
    for (size_t i = 0; i < length; i++)
        turned[i] = (char)~text[i];
    return find(english_lines, english_line_count, line_key(turned, length)) != NULL;
}

static void report_missing(uint64_t key, uint32_t address, const char *text) {
    static uint64_t told[64];
    for (unsigned i = 0; i < COUNT(told); i++) {
        if (told[i] == key)
            return;
        if (!told[i]) {
            told[i] = key;
            log_line("no English for line %010llx at %08X, %zu bytes", (unsigned long long)key, address, strlen(text));
            return;
        }
    }
}

static size_t fill_japanese(const char *text, size_t length, const char *english, char *to, size_t room) {
    char raw[LONGEST_ENGLISH], plain[LONGEST_ENGLISH];
    snprintf(raw, sizeof raw, "%.*s", (int)length, text);
    size_t size = japanese_for_a_pc(raw, plain, sizeof plain < room ? sizeof plain : room);
    if (strchr(english, '{') && !strstr(english, "{or}"))
        return japanese_with_buttons(plain, english, to, room);
    memcpy(to, plain, size + 1);
    return size;
}

// A line of the disc's own for a PC; the same address when nothing in it changes.
static uint32_t japanese_line(uint32_t address, const EnglishLine *line, const char *text, size_t length) {
    char filled[LONGEST_ENGLISH];
    if (length >= sizeof filled)
        return address;
    size_t size = fill_japanese(text, length, line->english, filled, sizeof filled);
    if (size == length && memcmp(text, filled, size) == 0)
        return address;
    uint32_t *place = &line_places[line - english_lines];
    if (!*place)
        *place = new_place(LONGEST_ENGLISH);              // the Japanese may name a button more often than the English
    memcpy(game_pointer(*place), filled, size + 1);
    return *place;
}

static uint32_t japanese_list(uint32_t list, const EnglishLine *message) {
    enum { ROOM = 256 };
    const uint32_t *lines = game_pointer(list);
    uint32_t count = 0, *place = &list_places[message - english_lists];
    bool changes = false;
    while (lines[count])
        count++;
    if (!*place) {
        *place = new_place((count + 1) * 4);
        for (uint32_t i = 0; i < count; i++)
            ((uint32_t *)game_pointer(*place))[i] = new_place(ROOM);
        ((uint32_t *)game_pointer(*place))[count] = 0;
    }
    const uint32_t *ours = game_pointer(*place);
    for (uint32_t i = 0; i < count; i++) {
        const char *text = game_text(lines[i]);
        fill_japanese(text, strlen(text), message->english, game_pointer(ours[i]), ROOM);
        changes |= strcmp(text, game_text(ours[i])) != 0;
    }
    return changes ? *place : list;
}

// tools/english.py puts the number of a sound file above the key in the same way.
enum { KEY_BITS = 40, SCENES = 100000, VERSIONS = 8 };
static uint64_t scene;                                // the sound file of the scene that plays; 0: none

void english_scene(const char *sound) {
    unsigned number;
    char version;
    scene = sscanf(sound, "s%6u%c", &number, &version) == 2 && version >= 'a' && version < 'a' + VERSIONS
          ? SCENES + (uint64_t)number * VERSIONS + (uint64_t)(version - 'a') : 0;
}

// Without the ends of the lines in message files.
static size_t line_length(const char *text) {
    size_t length = strlen(text);
    return length >= 2 && memcmp(text + length - 2, "\r\n", 2) == 0 ? length - 2 : length;
}

// A question with several answers in one line ("Press? Hot Cold Cancel") has the mark <c7>, white, before each. The game writes <c1>, red, over the
// mark of the answer that is chosen now. The tables have the line as it is on the disc, all white.
enum { WHITE = '7', RED = '1' };

static char *next_colour(const char *text) {
    const char *mark = strstr(text, "<c");
    return mark ? (char *)mark + 2 : NULL;
}

static bool is_with_answers(const char *text) {
    const char *mark = next_colour(text);
    if (!mark)
        return false;
    for (; mark; mark = next_colour(mark))
        if (*mark != WHITE && *mark != RED)
            return false;
    return true;
}

static const EnglishLine *find_with_answers(const char *text, size_t length) {
    char white[LONGEST_ENGLISH];
    if (length >= sizeof white || !is_with_answers(text))
        return NULL;
    memcpy(white, text, length);
    white[length] = '\0';
    for (char *mark = next_colour(white); mark; mark = next_colour(mark))
        *mark = WHITE;
    return find(english_lines, english_line_count, line_key(white, length));
}

static void colour_answers(char *english, const char *text) {
    char *to = next_colour(english);
    for (const char *from = next_colour(text); from && to; from = next_colour(from), to = next_colour(to))
        *to = *from;
}

uint32_t english_line(uint32_t address) {
    if (!prompts_are_ours || !address || is_ours(address))
        return address;
    const char *text = game_text(address);
    size_t length = line_length(text);
    if (!length)
        return address;
    uint64_t key = line_key(text, length);
    const EnglishLine *line = scene ? find(english_lines, english_line_count, key | scene << KEY_BITS) : NULL;
    line = line ? line : find(english_lines, english_line_count, key);
    line = line || !english_is_on ? line : find_with_answers(text, length);
    if (!english_is_on)
        return line ? japanese_line(address, line, text, length) : address;
    if (line && strcmp(line->english, FROM_DISC) == 0 && line_places[line - english_lines])
        return line_places[line - english_lines];
    if (line && strcmp(line->english, FROM_DISC) != 0) {
        uint32_t place = place_line(&line_places[line - english_lines], line->english, text, length);
        if (is_with_answers(text))
            colour_answers(game_pointer(place), text);
        return place;
    }
    if (has_japanese(text) && !is_turned_round(text, length))
        report_missing(key, address, text);
    return address;
}

uint32_t english_spoken(uint32_t address, int32_t speaker, int32_t voice) {
    enum { VOICES_EACH = 10000 };
    const char *text = game_text(address);
    size_t length = line_length(text);
    if (english_is_on && !is_ours(address) && length && speaker >= 0 && voice >= 0) {
        uint64_t key = line_key(text, length) | (uint64_t)(speaker * VOICES_EACH + voice + 1) << KEY_BITS;
        const EnglishLine *line = find(english_lines, english_line_count, key);
        if (line)
            return place_line(&line_places[line - english_lines], line->english, text, length);
    }
    return english_line(address);
}

uint32_t english_list(uint32_t list) {
    if (!prompts_are_ours || !list || is_ours(list))
        return list;
    const uint32_t *lines = game_pointer(list);
    char whole[LONGEST_ENGLISH];
    size_t length = 0;
    for (uint32_t i = 0; lines[i]; i++) {                    // the first line can be an empty one
        int more = snprintf(whole + length, sizeof whole - length, "%s%s", i ? "\n" : "", game_text(lines[i]));
        if (more < 0 || (length += (size_t)more) >= sizeof whole)
            return list;
    }
    const EnglishLine *found = find(english_lists, english_list_count, line_key(whole, length));
    if (!found)
        return list;
    if (!english_is_on)
        return japanese_list(list, found);
    uint32_t *place = &list_places[found - english_lists];
    size_t prompts = count_prompts(found->english);
    bool is_new = !*place;
    if (!is_new && !prompts)
        return *place;
    size_t count = 1, end = length && whole[length - 1] == '\n';     // some lists have the line breaks in their lines
    for (const char *c = found->english; *c; c++)
        count += *c == '\n';
    if (is_new)
        *place = new_place((count + 1) * 4);
    uint32_t *addresses = game_pointer(*place);
    const char *english = found->english;
    for (size_t i = 0; i < count; i++) {
        char line[LONGEST_ENGLISH], filled[LONGEST_ENGLISH + 0x100];
        size_t size = strcspn(english, "\n");
        snprintf(line, sizeof line, "%.*s", (int)size, english);
        size_t written = english_with_prompts(line, filled, LONGEST_ENGLISH);
        if (is_new)
            addresses[i] = new_place(size + end + 1 + prompts * LONGEST_PROMPT);
        memcpy(game_pointer(addresses[i]), filled, written);
        memset((char *)game_pointer(addresses[i]) + written, '\n', end);
        ((char *)game_pointer(addresses[i]))[written + end] = '\0';     // the words of a prompt change with the device used last
        english += size + 1;
    }
    addresses[count] = 0;
    return *place;
}

// ---- What the game's side calls (port/text/, and the files of port/text_files.tsv) -------------------------------------------------------

uint32_t GAME_CALL g_english_line(uint32_t text) { return english_line(text); }
uint32_t GAME_CALL g_english_list(uint32_t list) { return english_list(list); }
uint32_t GAME_CALL g_english_spoken(uint32_t line, int32_t speaker, int32_t voice) { return english_spoken(line, speaker, voice); }
void GAME_CALL g_map_row_has(int32_t floors, int32_t levels) { row_has = (floors ? ROW_FLOORS : 0) | (levels ? ROW_LEVELS : 0); }
void GAME_CALL g_english_scene(uint32_t sound) { english_scene(sound ? game_text(sound) : ""); }
void GAME_CALL g_file_row_has(int32_t pages) { row_has = pages ? ROW_PAGES : 0; }
int32_t GAME_CALL g_english_shows(void) { return english_is_on; }
int32_t GAME_CALL g_prompts_are_ours(void) { return prompts_are_ours; }
