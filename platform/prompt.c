#include "prompt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../drawing/prompt_letters.h"
#include "../input/controls.h"
#include "../input/input.h"
#include "player.h"
#include "port.h"
#include "settings.h"
#include "window.h"

const char *const prompt_look_names[PROMPT_LOOKS] = {"brackets", "keys", "round"};

static const struct { const char *name; uint16_t button; } buttons[] = {
    {"circle", PAD_CIRCLE}, {"cross", PAD_CROSS}, {"triangle", PAD_TRIANGLE}, {"square", PAD_SQUARE}, {"l1", PAD_L1}, {"r1", PAD_R1},
    {"l2", PAD_L2}, {"r2", PAD_R2}, {"start", PAD_START}, {"select", PAD_SELECT}, {"up", PAD_UP}, {"down", PAD_DOWN}, {"left", PAD_LEFT},
    {"right", PAD_RIGHT},
};
static const struct { const char *name; InputMode mode; } screens[] = {
    {"play:", MODE_PLAY}, {"title:", MODE_TITLE}, {"pages:", MODE_PAGES}, {"status:", MODE_STATUS}, {"map:", MODE_MAP}, {"pause:", MODE_PAUSE}, {"photo:", MODE_PHOTO},
};

// ---- Names -----------------------------------------------------------------------------------------------------------------------------------------

// Names that are longer, or other, than what is printed on the key; the last is for places with little room.
static const struct { const char *name, *shown, *shorter; } keys[] = {
    {"Return", "Enter", "Enter"}, {"Escape", "Esc", "Esc"}, {"Backspace", "Backspace", "BkSp"}, {"Left Shift", "Left Shift", "LShift"},
    {"Right Shift", "Right Shift", "RShift"}, {"Left Ctrl", "Left Ctrl", "LCtrl"}, {"Right Ctrl", "Right Ctrl", "RCtrl"},
    {"Left Alt", "Left Alt", "LAlt"}, {"Right Alt", "Right Alt", "RAlt"}, {"Left Command", "Left Cmd", "LCmd"}, {"Right Command", "Right Cmd", "RCmd"},
    {"Left GUI", "Left Win", "LWin"}, {"Right GUI", "Right Win", "RWin"}, {"Page Up", "Page Up", "PgUp"}, {"Page Down", "Page Down", "PgDn"},
    {"Insert", "Insert", "Ins"}, {"Delete", "Delete", "Del"}, {"Caps Lock", "Caps Lock", "Caps"}, {"CapsLock", "Caps Lock", "Caps"},
    {"Print Screen", "Print Screen", "PrtSc"}, {"PrintScreen", "Print Screen", "PrtSc"}, {"Scroll Lock", "Scroll Lock", "ScrLk"},
    {"ScrollLock", "Scroll Lock", "ScrLk"}, {"Num Lock", "Num Lock", "NumLk"}, {"Numlock", "Num Lock", "NumLk"},
    {"Mouse Left", "Mouse Left", "LMB"}, {"Mouse Right", "Mouse Right", "RMB"}, {"Mouse Middle", "Mouse Middle", "MMB"},
    {"Mouse Back", "Mouse Back", "Mouse 4"}, {"Mouse Forward", "Mouse Forward", "Mouse 5"},
    {"Pad Left Shoulder", "LB", "LB"}, {"Pad Right Shoulder", "RB", "RB"}, {"Pad Left Trigger", "LT", "LT"}, {"Pad Right Trigger", "RT", "RT"},
    {"Pad Left Stick", "Left Stick", "LS"}, {"Pad Right Stick", "Right Stick", "RS"}, {"Pad Touchpad", "Touchpad", "Touch"},
    {"Pad Left Stick Up", "Left Stick Up", "LS up"}, {"Pad Left Stick Down", "Left Stick Down", "LS dn"},
    {"Pad Left Stick Left", "Left Stick Left", "LS lt"}, {"Pad Left Stick Right", "Left Stick Right", "LS rt"},
    {"Pad Right Stick Up", "Right Stick Up", "RS up"}, {"Pad Right Stick Down", "Right Stick Down", "RS dn"},
    {"Pad Right Stick Left", "Right Stick Left", "RS lt"}, {"Pad Right Stick Right", "Right Stick Right", "RS rt"},
    {"Pad Left Paddle 1", "Left Paddle 1", "L4"}, {"Pad Right Paddle 1", "Right Paddle 1", "R4"}, {"Pad Left Paddle 2", "Left Paddle 2", "L5"},
    {"Pad Right Paddle 2", "Right Paddle 2", "R5"},
    {"Keypad Enter", "Keypad Enter", "NumEnt"}, {"Keypad Slash", "Keypad /", "Num /"}, {"Keypad Star", "Keypad *", "Num *"},
    {"Keypad Minus", "Keypad -", "Num -"}, {"Keypad Plus", "Keypad +", "Num +"}, {"Keypad Period", "Keypad .", "Num ."},
    {"Keypad Equals", "Keypad =", "Num ="}, {"Semicolon", ";", ";"}, {"Apostrophe", "'", "'"}, {"Comma", ",", ","}, {"Period", ".", "."},
    {"Slash", "/", "/"}, {"Minus", "-", "-"}, {"Equals", "=", "="}, {"Left Bracket", "[", "["}, {"Right Bracket", "]", "]"},
    {"Backslash", "Backslash", "BkSl"}, {"\\", "Backslash", "BkSl"}, {"Grave", "Tilde", "Tilde"}, {"`", "Tilde", "Tilde"}, {"Non-US Hash", "#", "#"},
    {"Non-US Backslash", "Left of Z", "L of Z"}, {"Katakana Hiragana", "Kana", "Kana"}, {"No Convert", "No Convert", "NoConv"},
};
static const struct { const char *name; PromptSign sign; } signs[] = {
    {"Up", SIGN_UP}, {"Left", SIGN_LEFT}, {"Right", SIGN_RIGHT}, {"Down", SIGN_DOWN}, {"Pad Up", SIGN_UP}, {"Pad Left", SIGN_LEFT},
    {"Pad Right", SIGN_RIGHT}, {"Pad Down", SIGN_DOWN}, {"Square", SIGN_SQUARE}, {"Circle", SIGN_CIRCLE}, {"Cross", SIGN_CROSS},
    {"Triangle", SIGN_TRIANGLE},
};

enum { SHORT_NAME = 7 };          // letters; what is longer is cut where there is little room

static bool starts_with(const char *text, const char *start) { return strncmp(text, start, strlen(start)) == 0; }

Prompt prompt_of_source(uint16_t source, bool shorter) {
    Prompt prompt = {SIGN_NONE, ""};
    char room[64], plain[64];
    const char *name = source_name(source, room, sizeof room), *own = player_source_name(source);
    if (source == NO_SOURCE || !name)
        return prompt;
    for (unsigned i = 0; i < COUNT(signs); i++)
        if (strcmp(own, signs[i].name) == 0 || strcmp(name, signs[i].name) == 0) {
            prompt.sign = signs[i].sign;
            return prompt;
        }
    if (source == WHEEL_UP || source == WHEEL_DOWN) {
        prompt.sign = source == WHEEL_UP ? SIGN_UP : SIGN_DOWN;
        strcpy(prompt.words, "Wheel");
        return prompt;
    }
    static const struct { const char *start; Source added; const char *shown, *shorter; } together[] = {
        {"Alt+", WITH_ALT, "Alt+", "A+"}, {"Command+", WITH_COMMAND, "Cmd+", "C+"}};
    for (unsigned i = 0; i < COUNT(together); i++)
        if (starts_with(name, together[i].start)) {
            Prompt key = prompt_of_source((uint16_t)(source - together[i].added), true);
            snprintf(plain, sizeof plain, "%s%s", shorter ? together[i].shorter : together[i].shown, key.words[0] ? key.words : name + strlen(together[i].start));
            snprintf(prompt.words, shorter ? SHORT_NAME : sizeof prompt.words, "%s", plain);
            return prompt;
        }
    const char *shown = own;
    bool printed = source >= PAD_SOURCES && strcmp(own, name) != 0;          // the maker's own name, as short as it is
    for (unsigned i = 0; !printed && i < COUNT(keys); i++)
        if (strcmp(own, keys[i].name) == 0 || strcmp(name, keys[i].name) == 0) {
            shown = shorter ? keys[i].shorter : keys[i].shown;
            break;
        }
    if (starts_with(shown, "Pad "))
        shown += 4;
    if (starts_with(shown, "Keypad ")) {
        snprintf(plain, sizeof plain, "%s %s", shorter ? "Num" : "Keypad", shown + 7);
        shown = plain;
    }
    snprintf(prompt.words, shorter ? SHORT_NAME + 1 : sizeof prompt.words, "%s", shown);
    return prompt;
}

// ---- Which key it is ----------------------------------------------------------------------------------------------------------------------------------

enum { UNKNOWN = 0xFFFF };

static Source source_for(const char *name);

// The pause menu lists three buttons of the controller, with what each does by the TYPE that the player chose. The TYPE turns only the
// controller, so with a keyboard the rows are always those of TYPE A (port/text/lines.c), each with the key that does the same.
static Source source_of_pause_row(int row) {
    static const char *const buttons_there[] = {"play:square", "play:cross", "play:circle"}, *const uses[] = {"speak", "cross", "action"};
    return source_for((input_last_device() < FIRST_CONTROLLER ? uses : buttons_there)[row]);
}

static Source source_for(const char *name) {
    if (starts_with(name, "pause_row"))
        return source_of_pause_row(name[strlen("pause_row")] - '1');
    if (starts_with(name, "source "))
        return (Source)atoi(name + strlen("source "));
    int action = action_named(name);
    if (action >= 0) {
        if (input_last_device() < FIRST_CONTROLLER)
            return controls.sources[action][0];
        return input_prompt(actions[action].buttons, (StickWay)actions[action].stick, starts_with(name, "map_") ? MODE_MAP : starts_with(name, "photo_") ? MODE_PHOTO : MODE_PLAY);
    }
    InputMode mode = MODE_MENU;
    for (unsigned i = 0; i < COUNT(screens); i++)
        if (starts_with(name, screens[i].name)) {
            mode = screens[i].mode;
            name += strlen(screens[i].name);
        }
    for (unsigned i = 0; i < COUNT(buttons); i++)
        if (strcmp(name, buttons[i].name) == 0)
            return input_prompt(buttons[i].button, NO_STICK, mode);
    return UNKNOWN;
}

// What moves the map, and what changes its size, each as one thing: a stick, the wheel, "WASD", or the names of the keys one after the other.
static bool find_stick(const char *action, Prompt *prompt) {
    Source source = source_for(action);
    char room[64];
    const char *name = source == NO_SOURCE ? NULL : source_name(source, room, sizeof room);
    if (!name || (!starts_with(name, "Pad Left Stick") && !starts_with(name, "Pad Right Stick")))
        return false;
    *prompt = (Prompt){SIGN_NONE, ""};
    strcpy(prompt->words, name[4] == 'L' ? "LS" : "RS");
    return true;
}

static void find_scroll(bool shorter, Prompt *prompt) {
    static const char *const ways[] = {"map_up", "map_left", "map_down", "map_right"};
    if (find_stick(ways[0], prompt))
        return;
    static const char KEYPAD[] = "Num ";
    int arrows = 0, letters = 0, keypad = 0;
    size_t at = 0;
    *prompt = (Prompt){SIGN_NONE, ""};
    Prompt keys_of_way[COUNT(ways)];
    for (unsigned i = 0; i < COUNT(ways); i++) {
        keys_of_way[i] = prompt_of_source(source_for(ways[i]), true);
        arrows += keys_of_way[i].sign != SIGN_NONE && !keys_of_way[i].words[0];
        letters += strlen(keys_of_way[i].words) == 1;
        keypad += starts_with(keys_of_way[i].words, KEYPAD) && !keys_of_way[i].words[sizeof KEYPAD];
    }
    if (arrows) {
        strcpy(prompt->words, shorter ? "Arrow" : "Arrows");
        return;
    }
    if (keypad == (int)COUNT(ways)) {
        at += (size_t)snprintf(prompt->words, sizeof prompt->words, KEYPAD);
        for (unsigned i = 0; i < COUNT(ways); i++)
            prompt->words[at++] = keys_of_way[i].words[sizeof KEYPAD - 1];
        prompt->words[at] = '\0';
        return;
    }
    for (unsigned i = 0; i < COUNT(ways); i++)
        at += (size_t)snprintf(prompt->words + at, sizeof prompt->words - at, "%s%.4s", i && letters < (int)COUNT(ways) ? " " : "", keys_of_way[i].words);
}

static void find_zoom(bool shorter, Prompt *prompt) {
    if (find_stick("map_nearer", prompt))
        return;
    Prompt nearer = prompt_of_source(source_for("map_nearer"), shorter), farther = prompt_of_source(source_for("map_farther"), shorter);
    bool wheel = source_for("map_nearer") == WHEEL_UP && source_for("map_farther") == WHEEL_DOWN;
    prompt->sign = SIGN_NONE;
    if (wheel)
        strcpy(prompt->words, "Wheel");
    else
        snprintf(prompt->words, sizeof prompt->words, "%.9s %.9s", nearer.words, farther.words);
}

bool prompt_find(const char *name, bool shorter, Prompt *prompt) {
    if (strcmp(name, "scroll") == 0) {
        find_scroll(shorter, prompt);
        return true;
    }
    if (strcmp(name, "zoom") == 0) {
        find_zoom(shorter, prompt);
        return true;
    }
    // A character of the collection is turned with the mouse held on either half of it, whatever the player's keys are.
    Source source = strcmp(name, "turn") == 0 ? MOUSE_LEFT : source_for(name);
    if (source == UNKNOWN)
        return false;
    *prompt = prompt_of_source(source, shorter);
    if (prompt->sign == SIGN_NONE && !prompt->words[0])
        strcpy(prompt->words, "-");
    return true;
}

uint32_t prompts_version(void) { return (uint32_t)input_last_device() * PROMPT_LOOKS + (uint32_t)settings.prompts; }

int prompt_in_text(const char *name, PromptLook look, char *to, size_t room) {
    Prompt prompt;
    char plain[24];
    snprintf(plain, sizeof plain, "%s", name);
    char *mark = strchr(plain, '!');                  // at the end: the short name, where a line has little room
    if (mark)
        *mark = '\0';
    if (!prompt_find(plain, mark != NULL, &prompt))
        stop_program("the English text names a button that is not known: %s", name);
    if (look == PROMPTS_BRACKETS && prompt.sign == SIGN_NONE)
        return snprintf(to, room, "[%s]", prompt.words);
    return prompt_letters(&prompt, look, to, room);
}
