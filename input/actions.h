// Everything a player can do with a key or a button, by name, and what the game then sees.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "mode.h"
#include "stick_ways.h"

enum {
    IN_PLAY = 1 << MODE_PLAY, IN_TITLE = 1 << MODE_TITLE, IN_SCENE = 1 << MODE_SCENE, IN_MENU = 1 << MODE_MENU, IN_PAGES = 1 << MODE_PAGES,
    IN_STATUS = 1 << MODE_STATUS, IN_ITEM = 1 << MODE_ITEM, IN_MAP = 1 << MODE_MAP, IN_PAUSE = 1 << MODE_PAUSE, IN_QUESTION = 1 << MODE_QUESTION,
    IN_MESSAGE = 1 << MODE_MESSAGE, IN_TYPING = 1 << MODE_TYPING, IN_PHOTO = 1 << MODE_PHOTO,
    IN_LISTS = IN_MENU | IN_PAGES | IN_STATUS | IN_ITEM | IN_PAUSE | IN_QUESTION,        // where a cursor moves
    ALWAYS = (1 << MODE_COUNT) - 1,
};

// What an action does besides pressing the game's buttons
typedef enum Special {
    NOTHING_SPECIAL,
    TURN_PAGE,          // on a screen with pages its keys do nothing else: E turns the page there and does not choose
    NEW_WAY,            // a controller's button as it is today, in place of what it did on the PS2; nothing in original mode
    CLOSES,             // it closes what another action opened, with the same keys
    WEAPON_BEFORE, WEAPON_NEXT,         // take another weapon in hand
    CAMERA_NEARER, CAMERA_FARTHER,      // only with the camera behind the character; there its keys do nothing else
    USES_POCKET,        // the thing in the pocket whose number ends the name
    WALKS,              // takes the run button away
    QUICK_TURN,
    CHANGE_CAMERA,
    FAST_FORWARD,       // the time of play passes faster while it is held
    SHOW_ALLIES,        // the list of allies is there while it is held
    PARTNER_ORDERS,     // the choice of orders is up while it is held
    WITH_WEAPON,        // only while the weapon is held ready
    GO_BACK,            // presses what goes back on the screen that is up, which is not cross on all of them
    LARGER, SMALLER,    // what the page ARRANGE has chosen
    FULL_SCREEN,
    CHEATS_PAGE, SCREENSHOT,
    TALK,               // VOICE CHAT: the others hear the microphone while it is held
    CLOSE_PROGRAM,
} Special;

typedef struct Action {
    const char *name;            // in the settings file
    const char *label;           // for a player
    uint16_t modes;              // IN_ bits: when it counts
    uint16_t buttons;            // PAD_ bits it presses
    StickWay stick;
    Special special;
    bool held;                   // it lasts as long as its key, so it can be set to switch on and off instead
    const char *sources;         // the names it starts with, with commas; for CLOSES the name of the action that opened
} Action;

enum { ACTION_COUNT = 111, SOURCES_EACH = 4 };
extern const Action actions[ACTION_COUNT];
bool action_is_controller(int action);       // one of the controller's own
int action_named(const char *name);       // -1 when there is none
