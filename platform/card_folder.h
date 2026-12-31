// A memory card as a folder of the PC: a save is a folder in it, each of its files a file, so saves can be copied like any others.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

typedef struct CardEntry {
    char name[33];
    bool is_folder;
    int32_t size;
    time_t changed;
} CardEntry;
typedef enum { CARD_DONE, CARD_NOT_FOUND, CARD_EXISTS, CARD_FAILED } CardResult;

void card_open(const char *folder);
// For the player: why the last thing that failed did, as far as the PC tells, and where the folder is. Both are short enough for a line of the
// save screens and have only letters that the game's fonts have.
const char *card_problem(void);
const char *card_place(void);
bool card_is_formatted(void);                    // the folder is there
CardResult card_format(void);                    // makes it; never removes anything
int32_t card_used_kilobytes(void);

// Names are as the game gives them: "SAVE/FILE", with or without a slash before.
CardResult card_look(const char *name, CardEntry *entry);
// What a folder holds, in the order of the names. Answers how many were given.
int32_t card_list(const char *folder, CardEntry *entries, int32_t most);
int32_t card_read(const char *name, void *to, int32_t from, int32_t size);          // bytes read; -1 when it cannot be read
CardResult card_write(const char *name, const void *bytes, int32_t size);           // the whole file; the old one stays when it fails
CardResult card_make_file(const char *name);
CardResult card_make_folder(const char *name);
CardResult card_remove(const char *name);        // a file, or an empty folder

// The other game's saves. A name that begins as theirs is looked for in that game's own folder: file1/saves beside file2/saves. It can be read. Nothing under such
// a name is ever made, changed or removed, wherever it lies, with one exception: after this has answered true, the save's main file may be written over
// once, as large as it is. It answers true when all of the other game's saves have been copied into its backups/, under the date, and read back the same.
bool card_back_up_other(void);
