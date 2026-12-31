// A line that the player writes: a password, a room's code, chat, a name. It lies over the page; the keyboard writes, Enter takes it, Escape leaves it.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct WrittenLine {
    const char *heading, *first;             // what it is, and what stands there to begin with
    int32_t most;                            // letters
    void (*written)(const char *text);
    bool hidden;                             // it shows a star for each letter
    const char *note;                        // small, under the line; NULL for none
} WrittenLine;
void written_line_ask(const WrittenLine *line);
bool written_line_is_up(void);
void written_line_press(uint16_t buttons);   // a controller's
void written_line_draw(void);
