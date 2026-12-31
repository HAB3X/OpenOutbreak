#include "question.h"

#include <stddef.h>
#include <stdio.h>

#include "../input/pad.h"
#include "../input/pointer.h"
#include "pages.h"
#include "parts.h"
#include "../platform/port.h"

enum { YES, NO, MIDDLE_X = 320, TOP = 160, LEAST_WIDTH = 368, MOST_WIDTH = 600, BESIDE = 32, LINES_TOP = 34, LINE = 26, ANSWER_WIDTH = 120, ANSWERS_APART = 24, KEYS_Y = 416 };
static const Question *asked;
static int32_t marked, steps_left;
enum { STEPS_A_SECOND = 30 };

void question_ask(const Question *question) {
    asked = question;
    marked = question->yes_first ? YES : NO;
    steps_left = question->seconds * STEPS_A_SECOND;
}

bool question_is_up(void) { return asked != NULL; }

static float height(void) { return asked->second_line || asked->seconds ? 156 : 132; }

static float width(void) {               // as wide as its words
    float first = words_width(asked->line, &PLAIN_WORDS), second = asked->second_line ? words_width(asked->second_line, &PLAIN_WORDS) : 0;
    float wanted = (first > second ? first : second) + 2 * BESIDE;
    return wanted < LEAST_WIDTH ? LEAST_WIDTH : wanted > MOST_WIDTH ? MOST_WIDTH : wanted;
}

static Box answer_box(int32_t answer) {
    float left = answer == YES ? MIDDLE_X - ANSWERS_APART / 2.0f - ANSWER_WIDTH : MIDDLE_X + ANSWERS_APART / 2.0f;
    return (Box){left, TOP + height() - 22 - ROW_HEIGHT, ANSWER_WIDTH, ROW_HEIGHT};
}

static void answer(bool yes) {
    const Question *question = asked;
    asked = NULL;
    page_sound(yes ? SOUND_OF_CHOOSING : SOUND_OF_GOING_BACK);
    question->answered(yes);
}

void question_step(void) {
    if (asked && steps_left && !--steps_left)
        answer(false);
}

void question_press(uint16_t buttons) {
    if (buttons & PAD_CROSS)
        answer(false);
    else if (buttons & PAD_CIRCLE)
        answer(marked == YES);
    else if (buttons & (PAD_LEFT | PAD_RIGHT))
        question_mark(buttons & PAD_LEFT ? YES : NO);
}

void question_mark(int32_t item) {
    if (marked != item)
        page_sound(SOUND_OF_MOVING);
    marked = item;
}

void question_draw(void) {
    static const KeyHint keys[] = {{"{left}{right} Select", 0}, {"{circle} OK", PAD_CIRCLE}, {"{cross} Back", PAD_CROSS}};
    part_window((Box){MIDDLE_X - width() / 2, TOP, width(), height()});
    draw_words(asked->line, MIDDLE_X, TOP + LINES_TOP, WORDS_CENTRE, &PLAIN_WORDS, LIGHT, 1);
    if (asked->second_line)
        draw_words(asked->second_line, MIDDLE_X, TOP + LINES_TOP + LINE, WORDS_CENTRE, &PLAIN_WORDS, DIM, 1);
    if (steps_left) {
        char count[8];
        snprintf(count, sizeof count, "%d", (int)((steps_left + STEPS_A_SECOND - 1) / STEPS_A_SECOND));
        draw_words(count, MIDDLE_X, TOP + LINES_TOP + LINE, WORDS_CENTRE, &PLAIN_WORDS, LIGHT, 1);
    }
    for (int32_t i = YES; i <= NO; i++) {
        Box box = answer_box(i);
        (i == marked ? part_lit_box : part_box)(box, 1);
        draw_words(i == YES ? asked->yes : asked->no, box.x + box.width / 2, box.y + box.height / 2, WORDS_CENTRE, &PLAIN_WORDS, i == marked ? LIGHT : PALE, 1);
    }
    part_keys(keys, COUNT(keys), MIDDLE_X, KEYS_Y, 560);
}

void question_places(void) {
    pointer_question(true, marked);
    for (int32_t i = YES; i <= NO; i++) {
        Box box = answer_box(i);
        page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, PAD_CIRCLE, 1);
    }
}
