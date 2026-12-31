// A question, answered with one of two words. The second, which changes nothing, is lit first. It takes the place of what the page shows: a page draws
// its heading and then either itself or the question.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct Question {
    const char *line, *second_line;          // the second may be null
    const char *yes, *no;
    int32_t seconds;                         // 0: it waits. Else it counts down, and answers itself with the second word
    bool yes_first;                          // the first word is lit first
    void (*answered)(bool yes);
} Question;

void question_ask(const Question *question);     // kept as it is until it is answered: give one that stays
bool question_is_up(void);
void question_step(void);                    // once a step
void question_press(uint16_t buttons);
void question_draw(void);
void question_places(void);
void question_mark(int32_t item);
