// Our own pages: PAUSE, OPTIONS and what lies behind them. While one is up the player's keys go to it and the game reads a controller that nobody
// touches, so nothing of the game changes by them. In original mode none of them ever opens.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../input/mode.h"
#include "../input/pad.h"

typedef enum PageName { NO_PAGE, PAGE_PAUSE, PAGE_OPTIONS, PAGE_LIGHTING, PAGE_ON_SCREEN, PAGE_ARRANGE, PAGE_AIMING, PAGE_PICTURE, PAGE_MOUSE, PAGE_CONTROLLER, PAGE_RESOLUTION, PAGE_CONTROLS, PAGE_NETWORK, PAGE_JOIN, PAGE_HOST, PAGE_ROOM, PAGE_RULES, PAGE_JOINING, PAGE_LOST, PAGE_PARTNERS, PAGE_EXIT, PAGE_JUKEBOX, PAGE_PHOTO, PAGE_CHEATS, PAGE_DAILY, PAGE_VOICE_CHAT, PAGE_COUNT } PageName;

typedef struct Page {
    const char *name;                        // for a list of events: "until options graphics"
    InputMode mode;                          // MODE_PAGES where Q and E turn a category
    void (*open)(void);                      // or null: it has just come up
    void (*press)(uint16_t buttons);         // PAD_ bits, once for each press; a direction repeats while it is held
    void (*step)(void);                      // or null: once a step, whether anything is pressed or not
    void (*draw)(void);
    void (*places)(void);                    // says with page_place where the mouse finds what
    void (*mark)(int32_t item);              // the mouse points at it
    void (*drag)(int32_t item, int32_t part);        // or null
} Page;
extern const Page pause_page, options_page, lighting_page, on_screen_page, arrange_page, aiming_page, picture_page, mouse_page, controller_page, resolution_page, controls_page, network_page, join_page, host_page, room_page, rules_page, joining_page, lost_page, partners_page, exit_page, jukebox_page, photo_page, cheats_page, daily_page, voice_page;
void photo_page_take(void);                  // the key for a screenshot, while PHOTO MODE is up

// ---- For the pages -------------------------------------------------------------------------------------------------------------------------------------

void page_open(PageName name);               // over the one that is up
PageName page_on_top(void);
void page_replace(PageName name);            // the one that is up is gone, and going back leads to the one below it
void page_back(void);                        // to the one below; from the last one, out
// What the game is asked to do once the last page has gone.
typedef enum PagesEnd { PAGES_STAY, PAGES_DONE, PAGES_QUIT_PLAY, PAGES_SAVE_DATA, PAGES_MATCH, PAGES_PARTNERS, PAGES_CUSTOM, PAGES_DAILY } PagesEnd;
void pages_leave(PagesEnd why);
typedef enum { SOUND_OF_MOVING, SOUND_OF_CHOOSING, SOUND_OF_GOING_BACK } PageSound;
void page_sound(PageSound sound);            // the game's own three
// `kind` and `click` as in port/menus/pointer.h.
void page_place(int32_t item, float x, float y, float width, float height, int32_t kind, int32_t click, int32_t times);
void page_wheel(int32_t up, int32_t down);   // over the place just given
void page_lifts(void);                       // it can be carried with the mouse (arrange.h)

// ---- For the game's side and the player's ----------------------------------------------------------------------------------------------------------------

// For lists of events: opens a page by its name, "join", whether a player can reach it or not. False when there is none.
bool pages_open_named(const char *name);
void pages_open_rules(void);                 // over DIFFICULTY
void pages_want_cheats(void);                // in place of PAUSE, the next time that opens
bool pages_are_over_play(void);              // else over the menus of the title
bool pages_are_up(void);
const char *pages_name(void);                // of the one that is on top; "pause question" while it asks
InputMode pages_mode(void);
void pages_find(void);                       // once a step, before the player's keys: says what is on the screen
void pages_take(uint16_t buttons);           // the buttons that are held in this step
uint16_t pages_back_buttons(void);
void pages_mark(int32_t item);
void pages_drag(int32_t item, int32_t part);
