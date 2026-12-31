// What the game is doing. The same key does different things in each. Shared with the game's side (port/menus/menus.c), which says it.
#pragma once

typedef enum InputMode {
    MODE_PLAY,
    MODE_TITLE,          // the logos and PRESS START
    MODE_SCENE,          // movies and scenes that can be skipped
    MODE_MENU,
    MODE_PAGES,          // a menu with pages or tabs
    MODE_STATUS,         // in play: the items, the special items and the files
    MODE_ITEM,           // in play: the pick-up question, what can be done with an item, an open file: no page turns there
    MODE_MAP,
    MODE_QUESTION,       // in play: a question, a lock or a puzzle has the controller
    MODE_PAUSE,          // the game's own pause menu
    MODE_MESSAGE,        // "press any button"
    MODE_PHOTO,          // the free camera behind the pause menu
    MODE_TYPING,         // the game's on-screen keyboard: keys type
    MODE_COUNT,
} InputMode;
