// The game's text in English. The tables are in english/; tools/english.py turns them into the lists below. docs/ENGLISH.md explains.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct EnglishLine {
    uint64_t key;                    // line_key of the disc's own text
    const char *english;
} EnglishLine;
extern const EnglishLine english_lines[], english_lists[];      // each by its key, for a search by halves
extern const uint32_t english_line_count, english_list_count;

extern bool english_is_on;           // false: the disc's own text
extern bool prompts_are_ours;        // in both languages: signs name the player's own keys and buttons. False in original mode, or before the start
void english_start(bool english);

// The first 10 hexadecimal digits of the text's SHA-1. So a table names a line without holding the Japanese.
uint64_t line_key(const char *text, size_t length);

// The English for a line of the game's, as a game address that stays good. The same address when there is none.
uint32_t english_line(uint32_t text);
// The same for a line that somebody says: `speaker`, 0 to 7, with the file `voice` of that character. Where the actor says it in other words than the
// line has, it is those.
uint32_t english_spoken(uint32_t text, int32_t speaker, int32_t voice);
// The sound file of the scene that plays from now on, such as "s011801a"; "" for none. A few captions have other words in one of several versions.
void english_scene(const char *sound);
// The same for the lines of a message: a list of addresses that ends with 0. Its English may have another number of lines.
uint32_t english_list(uint32_t lines);

// A line of the tables with its prompts filled in, { } gone. Answers the length.
size_t english_with_prompts(const char *english, char *to, size_t room);
