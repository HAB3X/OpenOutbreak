/* The screens before a scenario: scenario, character, partners, difficulty, and the question about a suspended game (title.c). */
#include "title_decls.h"
#include "port/drawing/renderer.h"
#include "port/menus/menus.h"
#include "port/menus/select_work.h"

#define gTitleWork D_0023BE34
extern TitleWork *gTitleWork;
void request_bank_twelve_sound_by_event(s32 id);
void play_bank_sound_default(s32 id, s32 pad);
extern s16 gCharWheelPlaces[][2];
extern char kYesWord[], kSlashNoWord[];

enum { STEP_QUESTION = 3, STEP_SCENARIO = 8, STEP_CHARACTER, STEP_PARTNERS, STEP_DIFFICULTY };          /* SelectWork.state */
enum { WHEEL_READY = 1, WHEEL_TURNS = 2, SCENARIO_LIST_UP = 3, CHARACTER_LIST_UP = 6, PARTNERS_ASKED = 3, DIFFICULTY_ASKED = 5 };
enum { CHARACTER_PICTURES = 128, PORTRAITS = 9, FRONT_PLACE = 2, EXTRA_CHARACTER = 8, LINES_SHOWN = 12 };
/* Elements of each screen */
enum { LIST_UP_ARROW_FROM_CLOSE = 2, SCENARIO_LIST_FIRST = 62, PARTNER_ROWS = 266, DIFFICULTY_ROWS = 275, ALL_PICTURES = 283 };
#ifdef VERSION_F2
/* File 2 has one figure more. The partners are chosen on the wheel too, and so are the extra characters behind it. A second list, of messages, lies
   behind the first. Two more questions can follow the difficulty. */
enum { STEP_INFINITY = STEP_DIFFICULTY + 1, STEP_NIGHTMARE, STEP_EXTRAS = 15 };
enum { SCENARIO_MESSAGES_UP = 6, CHARACTER_MESSAGES_UP = 7 };
enum { BIG_PICTURE = 147, CHARACTER_ARROW_LEFT = 152, COSTUME_ARROW_UP = 183, CHARACTER_LIST_FIRST = 185, SCENARIO_LIST_BACK = 99, CHARACTER_LIST_BACK = 234,
       HINT_PAGE = 0 };
#else
enum { BIG_PICTURE = 146, CHARACTER_ARROW_LEFT = 151, COSTUME_ARROW_UP = 182, CHARACTER_LIST_FIRST = 184, HINT_PAGE = 5 };
#endif
enum { HINT_HEIGHT = 24, LIST_ITEM = 100, GRIP_Y = 0x9A, GRIP_WAY = 200 };
/* Where the words that name the arrows are in the texture */
enum { WORDS_SCROLL = 320, WORDS_CHARACTER = 344, WORDS_SCENARIO = 416, WORDS_COSTUME = 440 };

static void give_element(s32 item, UiElem *e, s32 around, s32 kind, s32 click, s32 times) {
    point_place(item, e->bx - around, e->by - around, e->bw + 2 * around, e->bh + 2 * around, kind, click, times);
}

/* The button a help picture stands for, by its place in the texture that holds them all; 0 for none. */
static s32 hint_button(UiElem *e) {
    if (e->visible == 0 || e->page != HINT_PAGE || e->u0 != 0 || e->v1 != HINT_HEIGHT) {
        return 0;
    }
    switch (e->v0) {
#ifdef VERSION_F2
    case 0:                     /* the other list */
#endif
    case 296:                   /* close the list */
    case 368:                   /* open the list */
        return PAD_TRIANGLE;
    case 392:                   /* back to the title */
    case 464:                   /* back */
        return PAD_CROSS;
    case 488:
        return PAD_CIRCLE;
    }
    return 0;
}

static void give_hints(SelectWork *s, s32 first, s32 end) {
    s32 i;

    for (i = first; i < end; i++) {
        s32 button = hint_button(&s->elems[i]);

        if (button) {
            UiElem *e = &s->elems[i];
            point_words(e->bx, e->by, e->bw, e->bh, POINT_BUTTON, button);
        }
    }
}

/* The words that name the arrows: the wheel's two ways, or up and down. */
static void give_arrow_words(SelectWork *s, s32 first, s32 end) {
    s32 i;

    for (i = first; i < end; i++) {
        UiElem *e = &s->elems[i];

        if (e->visible == 0 || e->page != HINT_PAGE || e->u0 != 0 || e->v1 != HINT_HEIGHT) {
            continue;
        }
        if (e->v0 == WORDS_SCENARIO || e->v0 == WORDS_CHARACTER) {
            DrawnPlace p;

            if (drawn_place(e->bx, e->by, e->bw, e->bh, &p)) {
                point_place(0, p.x - 2, p.y - 2, p.width / 2 + 2, p.height + 4, POINT_BUTTON, PAD_LEFT, 1);
                point_place(0, p.x + p.width / 2, p.y - 2, p.width - p.width / 2 + 2, p.height + 4, POINT_BUTTON, PAD_RIGHT, 1);
            }
        } else if (e->v0 == WORDS_COSTUME || e->v0 == WORDS_SCROLL) {
            point_words(e->bx, e->by, e->bw, e->bh, POINT_HELD, PAD_DOWN);
        }
    }
}

/* The list that is up: how many things it holds, which is its first line, and its bar. */
typedef struct List {
    s32 length;
    s32 *first;
    s32 bar_step, bar_height;
} List;

#ifdef VERSION_F2
static s32 has_messages(SelectWork *s) {
    return s->sel == (s->state == STEP_SCENARIO ? SCENARIO_MESSAGES_UP : CHARACTER_MESSAGES_UP);
}
#endif

static List list_of(SelectWork *s) {
    List list;
    s32 file = s->file[s->cur];

#ifdef VERSION_F2
    if (has_messages(s)) {
        list.length = s->extraItemCount[file];
        list.first = &s->extraScroll;
        list.bar_step = s->extraBarStep[file];
        list.bar_height = s->extraBarHeight[file];
        return list;
    }
    list.length = s->itemCount[file];
#else
    list.length = s->itemCount[s->state == STEP_SCENARIO ? file : s->cur];
#endif
    list.first = &s->scroll;
    list.bar_step = s->itemBarStep[file];
    list.bar_height = s->itemBarHeight[file];
    return list;
}

static s32 list_is_up(SelectWork *s) {
#ifdef VERSION_F2
    if (has_messages(s)) {
        return s->state <= STEP_PARTNERS || s->state == STEP_EXTRAS;
    }
    if (s->state == STEP_PARTNERS || s->state == STEP_EXTRAS) {
        return s->sel == CHARACTER_LIST_UP;
    }
#endif
    return (s->state == STEP_SCENARIO && s->sel == SCENARIO_LIST_UP) || (s->state == STEP_CHARACTER && s->sel == CHARACTER_LIST_UP);
}

/* The list of things done, which lies over the scenario or the character screen. */
static s32 give_list(SelectWork *s, s32 name, s32 first) {
    UiElem *e = &s->elems[first];
    List list = list_of(s);

    point_menu(name, MENU_READY, 0, 0, 0);
    point_scrolls();
    give_hints(s, first, first + 1);
#ifdef VERSION_F2
    first = first == SCENARIO_LIST_FIRST ? SCENARIO_LIST_BACK : CHARACTER_LIST_BACK;
    give_hints(s, first, first + 1);
    first = e - s->elems;
#endif
    give_arrow_words(s, first, first + 2);
    give_element(0, &e[LIST_UP_ARROW_FROM_CLOSE], 2, POINT_HELD, PAD_UP, 1);
    give_element(0, &e[LIST_UP_ARROW_FROM_CLOSE + 1], 2, POINT_HELD, PAD_DOWN, 1);
    if (list.length > LINES_SHOWN) {
        UiElem *track = &e[LIST_UP_ARROW_FROM_CLOSE + 2];

        point_place(LIST_ITEM, track->bx, GRIP_Y, track->bw, GRIP_WAY, POINT_SCROLL, 0, 1);
        point_grip(GRIP_Y + list.bar_step * *list.first, list.bar_height);
    }
    return 1;
}

static s32 wheel_state(SelectWork *s) {
    return s->sel == WHEEL_TURNS ? MENU_TURNING : s->sel == WHEEL_READY && s->timer2 == 0 ? MENU_READY : MENU_BUSY;
}

static s32 find_scenarios(SelectWork *s) {
    s32 far;
    s32 side;

    if (list_is_up(s)) {
        return give_list(s, SCENARIO_LIST, SCENARIO_LIST_FIRST);
    }
    if (s->sel > WHEEL_TURNS) {
        return 0;
    }
    point_menu(SCENARIOS, wheel_state(s), PAD_LEFT, PAD_RIGHT, 0);
    give_hints(s, SELECT_PIC_WHEEL_PAGE, SELECT_PIC_EVENT_LIST);
    give_arrow_words(s, SELECT_PIC_WHEEL_PAGE, SELECT_PIC_EVENT_LIST);
    if (s->elems[SELECT_PIC_ARROW_LEFT].visible) {
        give_element(0, &s->elems[SELECT_PIC_ARROW_LEFT], 6, POINT_BUTTON, PAD_LEFT, 1);
    }
    if (s->elems[SELECT_PIC_ARROW_RIGHT].visible) {
        give_element(0, &s->elems[SELECT_PIC_ARROW_RIGHT], 6, POINT_BUTTON, PAD_RIGHT, 1);
    }
    /* The scenario in front, then those beside it, nearest first: they lie under it. */
    give_element(0, &s->elems[s->cur], 0, POINT_BUTTON, PAD_CIRCLE, 1);
    for (far = 1; far < s->files; far++) {
        for (side = -1; side <= 1; side += 2) {
            s32 i = s->cur + side * far;

            if (i >= 0 && i < s->files && s->elems[i].visible) {
                give_element(0, &s->elems[i], 0, POINT_BUTTON, side < 0 ? PAD_LEFT : PAD_RIGHT, far);
            }
        }
    }
    return 1;
}

#ifdef VERSION_F2
static s32 figures(SelectWork *s) {
    return s->wheelCount;
}

/* How many ways the character in front can be dressed, or how many extra ones stand behind that place */
static s32 choices_in_front(TitleWork *w, SelectWork *s) {
    if (s->state == STEP_EXTRAS) {
        return s->f2_unk8B60;
    }
    return w->cursor < EXTRA_CHARACTER && gBootInfo.file != 0 ? s->costumes[w->cursor] : 0;
}

/* The wheel does not stop at somebody who has been chosen (step_wheel_off_entry), nor at a place with no extra character (skip_empty_wheel_row). */
static s32 is_passed_over(SelectWork *s, s32 who) {
    enum { YOKO = 6 };

    if (s->state == STEP_EXTRAS) {
        return s->pickCount[who] == 0;
    }
    if (s->state != STEP_PARTNERS || who >= EXTRA_CHARACTER) {
        return 0;
    }
    return (who == gBootInfo.playerCharacter[0] && gBootInfo.playerModel[0] == 0) ||
           (gBootInfo.partnerCount != 0 && who == gBootInfo.partnerCharacter[0] && gBootInfo.partnerModel[0] == 0) || (who == YOKO && s->f2_unkACF4 != 0);
}
#else
static s32 figures(SelectWork *s) {
    return s->extraCount != 0 ? 9 : 8;
}

static s32 choices_in_front(TitleWork *w, SelectWork *s) {
    return w->cursor == EXTRA_CHARACTER ? s->extraCount : s->costumes[w->cursor];
}

static s32 is_passed_over(SelectWork *s, s32 who) {
    return 0;
}
#endif

/* How many presses bring the figure at this place to the front: below 0 to the left, and 0 when it cannot be had. */
static s32 presses_to_front(TitleWork *w, SelectWork *s, s32 place) {
    s32 way = place < FRONT_PLACE ? -1 : 1;
    s32 count = figures(s);
    s32 presses = 0;
    s32 passed = 1;
    s32 at;

    for (at = FRONT_PLACE; at != place; ) {
        at += way;
        passed = is_passed_over(s, (w->cursor + at - FRONT_PLACE + count) % count);
        if (!passed) {
            presses += way;
        }
    }
    return passed ? 0 : presses;
}

static s32 find_characters(TitleWork *w, SelectWork *s, s32 name) {
    s32 i;

    if (list_is_up(s)) {
        return give_list(s, CHARACTER_LIST, CHARACTER_LIST_FIRST);
    }
    if (s->sel > WHEEL_TURNS) {
        return 0;
    }
    point_menu(name, wheel_state(s), PAD_LEFT, PAD_RIGHT, 0);
    give_hints(s, BIG_PICTURE, COSTUME_ARROW_UP);
    give_arrow_words(s, BIG_PICTURE, COSTUME_ARROW_UP);
    give_element(0, &s->elems[CHARACTER_ARROW_LEFT], 6, POINT_BUTTON, PAD_LEFT, 1);
    give_element(0, &s->elems[CHARACTER_ARROW_LEFT + 1], 6, POINT_BUTTON, PAD_RIGHT, 1);
    if (choices_in_front(w, s) > 1) {
        give_element(0, &s->elems[COSTUME_ARROW_UP], 4, POINT_HELD, PAD_UP, 1);
        give_element(0, &s->elems[COSTUME_ARROW_UP + 1], 4, POINT_HELD, PAD_DOWN, 1);
    }
    if (s->elems[BIG_PICTURE].visible) {                /* it stands in front of the small figures */
        give_element(0, &s->elems[BIG_PICTURE], 0, POINT_BUTTON, PAD_CIRCLE, 1);
        point_outline();
    }
    for (i = 0; i < figures(s); i++) {
        UiElem *figure = &s->elems[CHARACTER_PICTURES + PORTRAITS + i];
        s32 presses = presses_to_front(w, s, s->wheel[i]);

        if (s->wheel[i] == FRONT_PLACE) {
            give_element(0, figure, 0, POINT_BUTTON, PAD_CIRCLE, 1);
        } else if (presses != 0) {
            give_element(0, figure, 0, POINT_BUTTON, presses < 0 ? PAD_LEFT : PAD_RIGHT, presses < 0 ? -presses : presses);
        }
    }
    return 1;
}

/* Whether the big portrait covers this dot, and not the clear part of its picture. */
s32 portrait_is_solid(s32 x, s32 y) {
    SelectWork *s = gSelectWork;
    UiElem *e = &s->elems[BIG_PICTURE];

    return e->bw > 0 && e->bh > 0 &&
           renderer_dot_is_solid(s->tex[e->page], e->u0 + (x - e->bx) * e->u1 / e->bw, e->v0 + (y - e->by) * e->v1 / e->bh);
}

/* The answers of the partner question, or the difficulties: every second picture from `first`. */
static s32 find_rows(SelectWork *s, s32 name, s32 asked, s32 first, s32 count) {
    s32 i;

    if (s->sel > asked) {
        return 0;
    }
    point_menu(name, s->sel == asked ? MENU_READY : MENU_BUSY, 0, 0, 0);
    if (name != DIFFICULTY) {
        point_question(0, gTitleWork->rowSel);
    }
    for (i = 0; i < count; i++) {
        give_element(i, &s->elems[first + i * 2], 4, POINT_ROW, PAD_CIRCLE, 1);
    }
    give_hints(s, CHARACTER_PICTURES * 2, ALL_PICTURES);
    return 1;
}

#ifndef VERSION_F2
static s32 find_suspended_question(void) {
    enum { X = 0x118, Y = 0xE0, LETTER = 0x14 };
    s32 yes = text_width(kYesWord, LETTER);

    point_menu(SUSPENDED_QUESTION, MENU_READY, 0, 0, 0);
    point_question(1, gSelectWork->sel);
    point_place(0, X - 6, Y - 4, yes + 6 + LETTER / 2, LETTER + 8, POINT_ROW, PAD_CIRCLE, 1);
    point_place(1, X + yes + LETTER / 2, Y - 4, text_width(kSlashNoWord, LETTER), LETTER + 8, POINT_ROW, PAD_CIRCLE, 1);
    return 1;
}

#endif

s32 find_select_screen(void) {
    TitleWork *w = gTitleWork;
    SelectWork *s = gSelectWork;

    if (w->state != 2 || w->chosenEntry != 0 || w->sub != 5 || w->step != 1) {
        return 0;
    }
#ifdef VERSION_F2
    if (w->savedChoice != 0) {                          /* CONTINUE: the card's screen (save_question.c) */
        return 0;
    }
#endif
    switch (s->state) {
#ifndef VERSION_F2
    case STEP_QUESTION:
        return find_suspended_question();
#endif
    case STEP_SCENARIO:
        return find_scenarios(s);
    case STEP_CHARACTER:
        return find_characters(w, s, CHARACTERS);
#ifdef VERSION_F2
    case STEP_PARTNERS:
        return find_characters(w, s, PARTNERS);
    case STEP_EXTRAS:
        return find_characters(w, s, EXTRA_CHARACTERS);
    case STEP_INFINITY:
        return find_rows(s, INFINITY_MODE, DIFFICULTY_ASKED, DIFFICULTY_ROWS, w->rows);
    case STEP_NIGHTMARE:
        return find_rows(s, NIGHTMARE_MODE, DIFFICULTY_ASKED, DIFFICULTY_ROWS, w->rows);
#else
    case STEP_PARTNERS:
        return find_rows(s, PARTNERS, PARTNERS_ASKED, PARTNER_ROWS, 2);
#endif
    case STEP_DIFFICULTY:
        if (!find_rows(s, DIFFICULTY, DIFFICULTY_ASKED, DIFFICULTY_ROWS, w->rows)) {
            return 0;
        }
        if (has_custom_row()) {
            UiElem *box = &s->elems[DIFFICULTY_ROWS];

            point_place(w->rows, box->bx - 4, custom_row_y() - 4, box->bw + 8, box->bh + 8, POINT_ROW, PAD_CIRCLE, 1);
        }
        return 1;
    }
    return 0;
}

void mark_select_row(s32 item) {
    SelectWork *s = gSelectWork;

    s->idle = 0;                /* the screens go back by themselves after five minutes without a button */
    if (s->state == STEP_QUESTION && s->sel != item) {
        s->sel = item;
        play_bank_sound_default(SOUND_MOVE, 0);
    } else if (s->state >= STEP_PARTNERS && gTitleWork->rowSel != item) {
        gTitleWork->rowSel = item;
        request_bank_twelve_sound_by_event(SOUND_MOVE);
    }
}

void drag_select_list(s32 part) {
    List list = list_of(gSelectWork);

    *list.first = dragged(part, list.length - LINES_SHOWN);
}

void scroll_select_list(s32 lines) {
    List list = list_of(gSelectWork);

    *list.first = scrolled(*list.first, lines, list.length - LINES_SHOWN);
}

/* File 1's lists close with the button that opened them. The question about a suspended game has no way back: either answer ends that game's
   save, so it has to be chosen. */
s32 back_from_select_screen(void) {
    SelectWork *s = gSelectWork;

#ifndef VERSION_F2
    if (list_is_up(s)) {
        return PAD_TRIANGLE;
    }
#endif
    return s->state == STEP_QUESTION ? 0 : PAD_CROSS;
}
