// A text file that a player may change with any editor: lines, and remarks after #. What is wrong with a line is written above it, and the line stays.
#pragma once

#include <stdbool.h>
#include <stddef.h>

// Gives each line to `take`, without its remark and the spaces around it; `rest` is the file after it. `name` stands before what `say` is told.
// False when there is no file. `damaged` becomes true when a line was wrong.
bool text_file_read(const char *path, const char *name, void (*take)(char *text, const char *rest), void (*say)(const char *line), bool *damaged);
// For `take`: what is wrong with this line.
void text_file_wrong(const char *format, ...) __attribute__((format(printf, 1, 2)));
char *text_file_trimmed(char *text);
// Puts this in the place of a file, so that there is always a whole one. `keep_old`: the old one stays beside it, as NAME.old.
bool text_file_replace(const char *path, const char *text, size_t size, bool keep_old);
