// The disc's Japanese on a PC (japanese.c). platform/english.c asks for it.
#pragma once

#include <stddef.h>
#include <stdint.h>

// A phrase of the disc's and ours, in Shift-JIS: english/japanese_words.tsv, which tools/english.py turns into this list
typedef struct JapaneseWords { const char *disc, *ours; } JapaneseWords;
extern const JapaneseWords japanese_words[];
extern const uint32_t japanese_word_count;

// The text with the names of the player's own keys and buttons. `english` is the line's English: its marks say which button of which screen it is.
size_t japanese_with_buttons(const char *text, const char *english, char *to, size_t room);
// The text without the console: a save folder in place of a memory card. Answers the length.
size_t japanese_for_a_pc(const char *text, char *to, size_t room);
