/* What the game's side of the mouse in menus tells the PC side (input/pointer.c). Shared by both: only numbers. */
#ifndef POINTER_KINDS_H
#define POINTER_KINDS_H

/* Whether a menu is up, and whether it would take a button now. */
typedef enum MenuState {
    NO_MENU,
    MENU_BUSY,          /* it opens or closes */
    MENU_TURNING,       /* it carries out what the player pressed: a wheel turns. More presses wait for it */
    MENU_READY
} MenuState;

/* The screens. Those with pages or windows add a number of their own. */
enum {
    INTRO = 1, SCENE, SUSPENDED_QUESTION, MAIN_MENU, SINGLE_PLAY, SCENARIOS, SCENARIO_LIST, CHARACTERS, CHARACTER_LIST, PARTNERS,
    DIFFICULTY, OPTIONS_LIST, CONTROLLER_SETTINGS, SOUND_SETTINGS, BRIGHTNESS, SCREEN_PLACE, SAVE_AND_LOAD, RECORD_KINDS,
    COLLECTION_GRID, COLLECTION_VIEWER, SOFT_KEYBOARD, INVENTORY, INVENTORY_ACTIONS, INVENTORY_LIST, OPEN_FILE,
    PAUSE_MENU, PAUSE_QUESTION, PLAY_MAP, PLAY_QUESTION, RESULTS, PICK_UP,
    COLLECTION_CHOICE, EXTRA_CHARACTERS, INFINITY_MODE, NIGHTMARE_MODE, DATA_CONVERT,         /* File 2 alone */
    RECORD_PAGES = 40, COLLECTION_WINDOWS = 60, OUR_PAGES = 500, CARD_MESSAGES = 1000
};

/* In place of PAD_ bits for a click: whatever goes back on this screen, readied as for the key. */
enum { POINT_GOES_BACK = 0x10000 };
/* Or, for a POINT_HELD place, one of the sticks' ways, plus its number in input/actions.h. */
enum { POINT_STICK = 0x20000 };

/* The kinds of place. */
enum {
    POINT_ROW,          /* pointing marks it; a click marks it and presses the button */
    POINT_BUTTON,       /* nothing to mark: a click presses the button */
    POINT_HELD,         /* the same, for as long as the mouse button is down, so that the game repeats it */
    POINT_SLIDER,       /* pointing marks it, and the held mouse button sets its value by the place across */
    POINT_SCROLL        /* the same, by the place down */
};

#ifdef GAME_SIDE        /* the game's side; platform/menu_pointer.c answers. Buttons are PAD_ numbers of input/pad.h. */
#include "common.h"

/* The menu that is up. `name` tells one screen from another. The buttons: the wheel's two ways, and a click on no place. */
void point_menu(s32 name, s32 state, s32 wheel_up, s32 wheel_down, s32 elsewhere);
s32 point_menu_up(void);                        /* the name last given in this step; 0 for none */
/* The wheel moves the list of the menu just named; its cursor stays with the pointer. */
void point_scrolls(void);
/* The menu just named is a question: a pointer that only happens to lie on an answer leaves the game's own first choice marked. One that
   saves, erases, buys or leaves takes no click before the mouse has moved on it, and goes back to its first choice when the pointer leaves the answers.
   `marked` is the answer that is marked now. */
void point_question(s32 changes_much, s32 marked);
/* A place in the picture, 640 by 448. The first one that holds the pointer counts. `times`: how often a click presses. */
void point_place(s32 item, s32 x, s32 y, s32 width, s32 height, s32 kind, s32 click, s32 times);
/* Only the dots of the place just given that its picture fills count: port_place_is_solid (menus.c) says which. */
void point_outline(void);
/* What lies at the place just given can be picked up and dropped somewhere else (port/play/carry.c). */
void point_lifts(void);
/* The place just given is a bar: where its grip is now, down the picture. */
void point_grip(s32 top, s32 length);
/* What the wheel does over the place just given, where it is not what the menu does. */
void point_wheel(s32 up, s32 down);
/* Where the thing really was drawn that has this place on the disc's screen: in English the words are often wider or stand elsewhere. Give the
   disc's place, in the dots that menus count in. Answers 0 when nothing was drawn there in the last step, or only things that cannot be seen.
   A key's sign and its word beside it are one; of two things over each other the last one counts. While a menu fades in or out this answers
   as long as something can be seen: whether it takes clicks then is for point_menu to say. (drawing/drawn_places.c) */
typedef struct DrawnPlace {
    s16 x, y, width, height;
} DrawnPlace;
s32 drawn_place(s32 x, s32 y, s32 width, s32 height, DrawnPlace *where);
/* A place that takes clicks where a key's sign and its word really were drawn; none when they were not. */
void point_words(s32 x, s32 y, s32 width, s32 height, s32 kind, s32 click);
/* The sign for a button, "cross" or "pages:left", as platform/prompt.c writes it into a line; 0 when it is not to be shown. */
s32 key_sign(const char *button, char *text, s32 size);
/* Our own pages (pages/pages.c). While one is up the game reads a controller that nobody touches. */
s32 pages_are_up(void);
s32 pages_mode(void);           /* a MODE_ number of input/mode.h */
void pages_find(void);          /* gives the mouse their places */
void pages_draw(void);
void pages_open_pause(void);
void pages_open_options(void);  /* from the main menu */
void pages_open_network(void);  /* NETWORK PLAY */
void pages_open_partners(void);
void pages_open_daily(void);    /* over SCENARIO SELECT */
s32 pages_open_room_again(void);        /* after a match; 0: there is no room any more */
void pages_open_exit(void);     /* the question before the program ends */
void pages_draw_exit(s32 x, s32 y, s32 colour);         /* the main menu's word for it */
enum { EXIT_WIDTH = 47 };
enum { HINT_BACK, HINT_DAILY };
s32 pages_draw_hint(s32 which, s32 x, s32 y, s32 middle);          /* a key and what it does, in English; where it begins << 16 | how wide */
s32 pages_end(void);            /* once after the last page has gone, why: PAGES_ below */
enum { PAGES_STAY, PAGES_DONE, PAGES_QUIT_PLAY, PAGES_SAVE_DATA, PAGES_MATCH, PAGES_PARTNERS, PAGES_CUSTOM, PAGES_DAILY };
/* CUSTOM of DIFFICULTY (pages/rules.c): the game's number of the scenario, a bit for each difficulty there is, and the one to begin with. */
void pages_open_custom(s32 scenario, s32 difficulties, s32 difficulty);
s32 custom_difficulty(void);    /* the one chosen there, under the rules */
void custom_not_chosen(void);   /* one of the game's own was */
s32 online_program_is_loaded(void);
#endif

#endif
