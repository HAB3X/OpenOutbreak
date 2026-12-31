#include "events_file.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../drawing/drawn_places.h"
#include "../drawing/renderer.h"
#include "../input/pointer.h"
#include "../input/sources.h"
#include "../network/the_game.h"
#include "../pages/pages.h"
#include "game_addresses.h"
#include "port.h"
#include "sdl.h"
#include "window.h"

enum { LONGEST_LINE = 256, MOST_WORDS = 8, CONTROLLERS = 4, LONGEST_WAIT = 3000, PAD_BUTTONS = SDL_GAMEPAD_BUTTON_TOUCHPAD + 1 };
static const uint32_t STEP_COUNTER = ADDRESS_D_0023BA98;       // the engine adds 1 for each picture it finishes

// What a saved game opens, and where each game keeps it. tests/scripts/unlocked.txt says what File 1's are.
typedef struct Unlocks {
    uint32_t words[5][2];                              // address, value
    uint32_t flags[2][2];                              // the same, a byte: ways to play, and difficulties
    uint32_t for_sale, bought, size, points;           // of the collection
} Unlocks;
static const Unlocks unlocks[] = {
    [FILE_1] = {{{0x301D64, 0x03030303}, {0x301D68, 0x03030303}, {0x301D6C, 0x1F}, {0x30229C, 0xFFFFF}, {0x305DD8, 0x1F}},
                {{0x301D7F, 5}, {0x301D83, 15}}, 0x305DF4, 0x305E54, 32, 0x301D60},
    // costumes, twice four characters; everybody else; the scenarios, in both of its lists (Unlock_SetFlag)
    [FILE_2] = {{{0x311D38, 0x03030303}, {0x311D3C, 0x03030303}, {0x311D58, 0x1F}, {0x3130BC, 0xFFF}, {0x312758, 0xFFF}},
                {{0x311D53, 5}, {0x311D55, 15}}, 0x3130D8, 0x31313C, 100, 0x311D34},
};

static FILE *file;
static unsigned line_number;
static const char *folder;
static uint32_t go_on_at;                              // the game's step to go on at
static char awaited[LONGEST_LINE];                     // the screen being waited for; empty for none
static uint32_t gives_up_at;
static bool playing, ending, tells;
static int pretended = -1;                             // an InputMode
static float mouse_x, mouse_y;
static SDL_JoystickID ids[CONTROLLERS];
static SDL_Joystick *controllers[CONTROLLERS];
static int32_t screen_now = -1;
static InputMode real_mode;                            // whatever is pretended

static uint32_t steps(void) {
    uint32_t value;
    memcpy(&value, game_pointer(STEP_COUNTER), sizeof value);
    return value;
}

static void say(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *format, ...) {
    char text[512];
    va_list values;
    va_start(values, format);
    vsnprintf(text, sizeof text, format, values);
    va_end(values);
    printf("step %u: %s\n", steps(), text);
}

static _Noreturn void wrong(const char *why, const char *what) { stop_program("events, line %u: %s: %s", line_number, why, what); }

void events_file_open(const char *path, const char *pictures) {
    folder = pictures;
    playing = true;
    file = fopen(path, "r");
    if (!file)
        wrong("cannot be opened", path);
}

bool events_file_plays(void) { return playing; }

// ---- Screens ------------------------------------------------------------------------------------------------------------------------

// Those of the save screens' messages that a list may wait for by name: CARD_MSG_ in the game's mcjob.h.
static const char *card_message_name(int32_t message) {
    static const char *const names[] = {
        [0x0E] = "memory card: format?", [0x10] = "memory card: not formatted", [0x13] = "memory card: overwrite?",
        [0x15] = "memory card: saved", [0x16] = "memory card: not saved",
        [0x36] = "memory card: cannot be read", [0x37] = "memory card: leave unsaved?", [0x39] = "memory card: damaged",
    };
    return message < (int32_t)COUNT(names) && names[message] ? names[message] : "memory card";
}

static const char *screen_name(int32_t name) {
    static const char *const names[] = {
        [INTRO] = "intro", [SUSPENDED_QUESTION] = "suspended game", [MAIN_MENU] = "main menu",
        [SINGLE_PLAY] = "single play", [SCENARIOS] = "scenarios", [SCENARIO_LIST] = "scenario list", [CHARACTERS] = "characters",
        [CHARACTER_LIST] = "character list", [PARTNERS] = "partners", [DIFFICULTY] = "difficulty", [OPTIONS_LIST] = "options",
        [CONTROLLER_SETTINGS] = "controller settings", [SOUND_SETTINGS] = "sound settings", [BRIGHTNESS] = "brightness",
        [SCREEN_PLACE] = "screen adjust", [SAVE_AND_LOAD] = "save and load", [RECORD_KINDS] = "character log",
        [COLLECTION_GRID] = "collection", [COLLECTION_VIEWER] = "collection picture",
        [SOFT_KEYBOARD] = "on-screen keyboard", [SCENE] = "scene", [INVENTORY] = "inventory",
        [INVENTORY_ACTIONS] = "inventory actions", [INVENTORY_LIST] = "inventory list", [OPEN_FILE] = "open file",
        [PAUSE_MENU] = "pause", [PAUSE_QUESTION] = "pause question", [PLAY_MAP] = "map", [PLAY_QUESTION] = "question", [RESULTS] = "results", [PICK_UP] = "pick up",
        [COLLECTION_CHOICE] = "collection choice", [EXTRA_CHARACTERS] = "extra characters", [INFINITY_MODE] = "infinity", [NIGHTMARE_MODE] = "nightmare", [DATA_CONVERT] = "data convert",
    };
    if (pages_are_up())
        return pages_name();
    if (name >= CARD_MESSAGES)
        return card_message_name(name - CARD_MESSAGES);
    if (name >= COLLECTION_WINDOWS)
        return "collection window";
    if (name >= RECORD_PAGES)
        return "character log page";
    return name > 0 && name < (int32_t)COUNT(names) && names[name] ? names[name] : "between screens";
}

static bool awaited_is_up(void) {
    if (strcmp(awaited, "play") == 0)
        return real_mode == MODE_PLAY && pointer_state() == NO_MENU;
    const char *name = screen_name(pointer_menu_name());
    bool any_message = strcmp(awaited, "memory card") == 0 && strncmp(name, awaited, strlen(awaited)) == 0;
    return (any_message || strcmp(name, awaited) == 0) && pointer_state() == MENU_READY;
}

// ---- Events -------------------------------------------------------------------------------------------------------------------------

static float number(const char *text) {
    char *end;
    float value = strtof(text, &end);
    if (end == text || *end)
        wrong("not a number", text);
    return value;
}

static bool is_down(const char *word) {
    if (strcmp(word, "down") != 0 && strcmp(word, "up") != 0)
        wrong("down, up or tap is meant", word);
    return strcmp(word, "down") == 0;
}

static void key(const char *name, bool down) {
    Source source = source_named(name);
    if (source == NO_SOURCE || source >= KEY_COUNT)
        wrong("there is no such key", name);
    SDL_Event event = {.key = {.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP, .scancode = (SDL_Scancode)source, .down = down}};
    static SDL_Keymod modifiers;
    static const SDL_Keymod of_key[] = {SDL_KMOD_LCTRL, SDL_KMOD_LSHIFT, SDL_KMOD_LALT, SDL_KMOD_LGUI, SDL_KMOD_RCTRL, SDL_KMOD_RSHIFT,
                                        SDL_KMOD_RALT, SDL_KMOD_RGUI};
    if (source >= SDL_SCANCODE_LCTRL && source <= SDL_SCANCODE_RGUI)
        modifiers = (SDL_Keymod)(down ? modifiers | of_key[source - SDL_SCANCODE_LCTRL] : modifiers & ~of_key[source - SDL_SCANCODE_LCTRL]);
    event.key.mod = modifiers;
    event.key.key = sdl.SDL_GetKeyFromScancode(event.key.scancode, modifiers, true);
    sdl.SDL_PushEvent(&event);
}

static void mouse_button(const char *name, bool down) {
    static const char *const names[] = {[SDL_BUTTON_LEFT] = "left", [SDL_BUTTON_MIDDLE] = "middle", [SDL_BUTTON_RIGHT] = "right",
                                        [SDL_BUTTON_X1] = "back", [SDL_BUTTON_X2] = "forward"};
    uint8_t i = SDL_BUTTON_LEFT;
    while (i < COUNT(names) && strcmp(names[i], *name ? name : "left") != 0)
        i++;
    if (i == COUNT(names))
        wrong("there is no such mouse button", name);
    SDL_Event event = {.button = {.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP, .button = i, .down = down,
                                  .clicks = 1, .x = mouse_x, .y = mouse_y}};
    sdl.SDL_PushEvent(&event);
}

static void mouse_moves(float x, float y) {
    SDL_Event event = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .x = x, .y = y, .xrel = x - mouse_x, .yrel = y - mouse_y}};
    mouse_x = x;
    mouse_y = y;
    sdl.SDL_PushEvent(&event);
}

static void wheel(float lines) {
    SDL_Event event = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = lines, .mouse_x = mouse_x, .mouse_y = mouse_y}};
    sdl.SDL_PushEvent(&event);
}

static void window_focus(bool here) {
    // SDL is to tell of controllers all the time, so that a list shows whether the program itself leaves them alone
    sdl.SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_Event event = {.window = {.type = here ? SDL_EVENT_WINDOW_FOCUS_GAINED : SDL_EVENT_WINDOW_FOCUS_LOST}};
    sdl.SDL_PushEvent(&event);
}

// A PlayStation controller has other names on its buttons.
static void plug_in(int i, bool playstation) {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = PAD_BUTTONS;
    desc.button_mask = (1u << PAD_BUTTONS) - 1;
    desc.axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1;
    desc.name = "A controller for tests";
    if (playstation) {
        desc.vendor_id = 0x054C;
        desc.product_id = 0x0CE6;
    }
    if (controllers[i])
        wrong("this controller is plugged in already", "in");
    ids[i] = sdl.SDL_AttachVirtualJoystick(&desc);
    controllers[i] = ids[i] ? sdl.SDL_OpenJoystick(ids[i]) : NULL;
    if (!controllers[i])
        wrong("SDL made no controller", sdl.SDL_GetError());
    sdl.SDL_SetJoystickVirtualAxis(controllers[i], SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768);          // let go
    sdl.SDL_SetJoystickVirtualAxis(controllers[i], SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
}

static void pull_out(int i) {
    sdl.SDL_CloseJoystick(controllers[i]);
    sdl.SDL_DetachVirtualJoystick(ids[i]);
    controllers[i] = NULL;
}

static void axis(int i, SDL_GamepadAxis which, float amount) {
    if (amount < -1 || amount > 1)
        wrong("a stick goes from -1 to 1", "stick");
    sdl.SDL_SetJoystickVirtualAxis(controllers[i], which, (int16_t)(amount * 32767));
}

// controller N in | in playstation | out | down BUTTON | up BUTTON | stick left ACROSS DOWN | trigger left AMOUNT
static void controller(char words[][LONGEST_LINE], const char *rest) {
    int i = (int)number(words[1]) - 1;
    const char *what = words[2];
    bool left = strcmp(words[3], "left") == 0;
    if (i < 0 || i >= CONTROLLERS)
        wrong("controllers are numbered from 1 to 4", words[1]);
    if (strcmp(what, "in") == 0) {
        plug_in(i, strcmp(words[3], "playstation") == 0);
        return;
    }
    if (!controllers[i])
        wrong("this controller is not plugged in", words[1]);
    if (strcmp(what, "out") == 0) {
        pull_out(i);
    } else if (strcmp(what, "stick") == 0) {
        axis(i, left ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX, number(words[4]));
        axis(i, left ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY, number(words[5]));
    } else if (strcmp(what, "trigger") == 0) {
        axis(i, left ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, number(words[4]) * 2 - 1);
    } else {
        char name[LONGEST_LINE + 4];
        snprintf(name, sizeof name, "Pad %s", rest);
        Source source = source_named(name);
        if (source < PAD_SOURCES || source >= PAD_SOURCES + PAD_BUTTONS)
            wrong("a controller has no such button", rest);
        sdl.SDL_SetJoystickVirtualButton(controllers[i], source - PAD_SOURCES, is_down(what));
    }
    sdl.SDL_UpdateJoysticks();          // SDL looks at a controller now and then; a tap in between must be seen as well
}

// ---- The other orders -----------------------------------------------------------------------------------------------------------------

static void take_picture(const char *name) {
    static char path[1024];             // kept until the picture is made, in the same step
    if (!folder || !*name || strchr(name, '/') || snprintf(path, sizeof path, "%s/%s.ppm", folder, name) >= (int)sizeof path)
        wrong("a picture needs a name and --pictures a folder", name);
    renderer_save_next(path);
    go_on_at = steps() + 1;             // one picture a step
}

static void unlock_all(void) {
    const Unlocks *u = &unlocks[the_game()];
    for (unsigned i = 0; i < COUNT(u->words); i++)
        memcpy(game_pointer(u->words[i][0]), &u->words[i][1], 4);
    for (unsigned i = 0; i < COUNT(u->flags); i++)
        *(uint8_t *)game_pointer(u->flags[i][0]) = (uint8_t)u->flags[i][1];
    memset(game_pointer(u->for_sale), 0xFF, u->size);
    memset(game_pointer(u->bought), 0x55, u->size);  // every second thing is bought already
    *(uint32_t *)game_pointer(u->points) = 100000;   // to buy the rest with
}

// Where the thing really is that has this place on the disc's screen.
static bool find_drawn(char words[][LONGEST_LINE], DrawnPlace *here) {
    int16_t box[4];
    for (int i = 0; i < 4; i++)
        box[i] = (int16_t)number(words[i]);
    return place_find((DrawnPlace){box[0], box[1], (int16_t)(box[0] + box[2]), (int16_t)(box[1] + box[3])}, here);
}

static void tell_drawn(char words[][LONGEST_LINE]) {
    DrawnPlace here;
    if (find_drawn(words + 1, &here))
        say("drawn: %d %d, %d by %d", here.left, here.top, here.right - here.left, here.bottom - here.top);
    else
        say("drawn: nothing");
}

// To the first letter of a thing, or a little to the left of it. Only in a window of the first size, which shows the game's picture whole.
static void mouse_to_drawn(bool on, char words[][LONGEST_LINE]) {
    enum { INSIDE = 2, BESIDE = 7 };
    DrawnPlace here;
    if (!find_drawn(words, &here))
        wrong("nothing is drawn there", words[0]);
    mouse_moves((float)(here.left + (on ? INSIDE : -BESIDE)) * 960 / 640, (float)(here.top + here.bottom) / 2 * 720 / 448);
}

// In the game's picture: number, corner, size, kind, buttons
static void list_places(void) {
    const PointerPlace *p;
    for (int i = 0; (p = pointer_place_at(i)); i++)
        say("place %d %d %d %d %d kind %d click %04X times %d", p->item, p->x, p->y, p->width, p->height, p->kind, p->click, p->times);
}

int32_t GAME_CALL g_port_player_heading(void);             // port/play/aiming.c
int32_t GAME_CALL g_port_player_act(void);

void GAME_CALL g_port_ask_question(void);                   // port/play/questions.c
void GAME_CALL g_port_ask_save_question(int32_t message);    // port/menus/save_question.c

int32_t GAME_CALL g_port_option(int32_t which);              // port/menus/game_options.c

static void tell_options(void) {
    say("the game's options: brightness %d, music %d, effects %d, mono %d, vibration %d, layout %d", g_port_option(0), g_port_option(1), g_port_option(2),
        g_port_option(3), g_port_option(4), g_port_option(5));
}

static void tell_heading(void) {
    int32_t heading = g_port_player_heading();
    if (heading < 0)
        wrong("only in play", "heading");
    say("the character looks to %.1f degrees; it is in step %04X", heading * 360.0 / 0x10000, g_port_player_act());
}

static void pretend(const char *mode) {
    static const char *const names[MODE_COUNT] = {"play", "title", "scene", "menu", "pages", "inventory", "item", "map", "question", "pause", "message", "photo", "typing"};
    pretended = -1;
    for (int i = 0; i < MODE_COUNT; i++)
        if (strcmp(names[i], mode) == 0)
            pretended = i;
    if (pretended < 0 && strcmp(mode, "off") != 0)
        wrong("play, title, scene, menu, pages, inventory, map, question, pause, message, typing or off is meant", mode);
}

// "477314&FFFF", or with "=8FC" behind it, as in a script (tests/scripts/README.md): a place in the game's memory, and which bits of it.
static void look_or_set(const char *text, bool sets) {
    char *end;
    uint32_t address = (uint32_t)strtoul(text, &end, 16), mask = 0xFFFFFFFF, value;
    if (*end == '&')
        mask = (uint32_t)strtoul(end + 1, &end, 16);
    if (end == text || *end != (sets ? '=' : '\0') || !game_memory_has(address, 4))
        wrong("not a place in the game's memory", text);
    memcpy(&value, game_pointer(address), 4);
    if (sets) {
        value = (value & ~mask) | ((uint32_t)strtoul(end + 1, NULL, 16) & mask);
        memcpy(game_pointer(address), &value, 4);
    } else {
        say("%s is %X", text, value & mask);
    }
}

static void obey(char words[][LONGEST_LINE], const char *line) {
    const char *word = words[0], *what = words[1], *more = words[2];
    // What follows the first two or three words, for names with spaces
    const char *after_one = line + strcspn(line, " ");
    after_one += strspn(after_one, " ");
    const char *after_two = after_one + strcspn(after_one, " ");
    after_two += strspn(after_two, " ");
    const char *after_three = after_two + strcspn(after_two, " ");
    after_three += strspn(after_three, " ");
    if (strcmp(word, "wait") == 0) {
        go_on_at = steps() + (uint32_t)number(what);
    } else if (strcmp(word, "until") == 0) {
        snprintf(awaited, sizeof awaited, "%s", after_one);
        gives_up_at = steps() + LONGEST_WAIT;
    } else if (strcmp(word, "still") == 0) {
        snprintf(awaited, sizeof awaited, "%s", after_one);
        gives_up_at = steps();
        if (!awaited_is_up())
            wrong("this screen is not up any more", awaited);
    } else if (strcmp(word, "key") == 0 && strcmp(what, "tap") == 0) {
        key(after_two, true);
        key(after_two, false);
    } else if (strcmp(word, "key") == 0) {
        key(after_two, is_down(what));
    } else if (strcmp(word, "mouse") == 0 && strcmp(what, "to") == 0) {
        mouse_moves(number(more), number(words[3]));
    } else if (strcmp(word, "mouse") == 0 && (strcmp(what, "on") == 0 || strcmp(what, "beside") == 0)) {
        mouse_to_drawn(strcmp(what, "on") == 0, words + 2);
    } else if (strcmp(word, "mouse") == 0 && strcmp(what, "by") == 0) {
        mouse_moves(mouse_x + number(more), mouse_y + number(words[3]));
    } else if (strcmp(word, "click") == 0) {
        mouse_button(what, true);
        mouse_button(what, false);
    } else if (strcmp(word, "button") == 0) {
        mouse_button(more, is_down(what));
    } else if (strcmp(word, "wheel") == 0) {
        float lines = *more ? number(more) : 1;
        wheel(is_down(what) ? -lines : lines);
    } else if (strcmp(word, "window") == 0 && strcmp(what, "size") == 0) {
        window_set_size((int32_t)number(more), (int32_t)number(words[3]));
    } else if (strcmp(word, "window") == 0 && (strcmp(what, "left") == 0 || strcmp(what, "back") == 0)) {
        window_focus(*what == 'b');
    } else if (strcmp(word, "controller") == 0) {
        controller(words, after_three);
    } else if (strcmp(word, "picture") == 0) {
        take_picture(what);
    } else if (strcmp(word, "tell") == 0) {
        tells = strcmp(what, "off") != 0;
    } else if (strcmp(word, "pretend") == 0) {
        pretend(what);
    } else if (strcmp(word, "places") == 0) {
        list_places();
    } else if (strcmp(word, "drawn") == 0) {
        tell_drawn(words);
    } else if (strcmp(word, "settings") == 0) {
        tell_options();
    } else if (strcmp(word, "value") == 0 || strcmp(word, "set") == 0) {
        look_or_set(what, *word == 's');
    } else if (strcmp(word, "heading") == 0) {
        tell_heading();
    } else if (strcmp(word, "question") == 0) {
        g_port_ask_question();
    } else if (strcmp(word, "save") == 0 && strcmp(what, "question") == 0) {
        g_port_ask_save_question((int32_t)number(more));
    } else if (strcmp(word, "page") == 0) {
        if (!pages_open_named(what))
            wrong("we have no page of this name", what);
    } else if (strcmp(word, "unlock") == 0) {
        unlock_all();
    } else {
        wrong("not understood", line);
    }
}

void events_file_at_refresh(void) {
    static bool started;
    if (!playing && !ending)
        return;
    if (!started) {
        started = true;
        window_focus(true);
    }
    if (ending)                         // a refresh later, so that the last picture is made
        end_run();
    while (playing && steps() >= go_on_at) {
        if (*awaited && !awaited_is_up()) {
            if (steps() > gives_up_at)
                wrong("this screen did not come", awaited);
            return;
        }
        *awaited = '\0';
        char line[LONGEST_LINE], words[MOST_WORDS][LONGEST_LINE] = {{0}};
        if (!fgets(line, sizeof line, file)) {
            fclose(file);
            playing = false;
            ending = true;
            say("the list is at its end");
            return;
        }
        line_number++;
        line[strcspn(line, "#\r\n")] = '\0';
        size_t length = strlen(line);
        while (length && line[length - 1] == ' ')
            line[--length] = '\0';
        if (sscanf(line, "%255s %255s %255s %255s %255s %255s", words[0], words[1], words[2], words[3], words[4], words[5]) < 1)
            continue;
        const char *text = line + strspn(line, " ");
        say("> %s", text);
        obey(words, text);
    }
}

// ---- What the game sees ---------------------------------------------------------------------------------------------------------------

void events_file_mode(InputMode *mode) {
    if (!playing)
        return;
    if (*mode != real_mode && *mode == MODE_PLAY)
        say("play");
    real_mode = *mode;
    if (pointer_menu_name() != screen_now) {
        screen_now = pointer_menu_name();
        say("on the screen: %s", screen_name(screen_now));
    }
    if (pretended >= 0)
        *mode = (InputMode)pretended;
}

bool events_file_pretends(void) { return playing && pretended >= 0; }

void events_file_closes(void) {
    if (!playing)
        return;
    say("the player closed the program");
    playing = false;
}

void events_file_sees(PadInput pad, Aim aim) {
    static const char *const names[] = {"SELECT", "L3", "R3", "START", "up", "right", "down", "left",
                                        "L2", "R2", "L1", "R1", "triangle", "circle", "cross", "square"};
    static PadInput before = {0, {0x80, 0x80, 0x80, 0x80}};
    static bool pointer_before;
    float x, y;
    bool pointer = window_pointer(&x, &y);
    if (tells && memcmp(&pad, &before, sizeof pad) != 0) {
        char text[256] = "";
        for (unsigned i = 0; i < COUNT(names); i++)
            if (pad.buttons >> i & 1)
                snprintf(text + strlen(text), sizeof text - strlen(text), " %s", names[i]);
        for (unsigned i = 0; i < 4; i += 2)
            if (pad.sticks[i] != 0x80 || pad.sticks[i + 1] != 0x80)
                snprintf(text + strlen(text), sizeof text - strlen(text), " %s stick (%d across, %d down)", i ? "left" : "right",
                         pad.sticks[i] - 0x80, pad.sticks[i + 1] - 0x80);
        say("the game reads:%s", *text ? text : " nothing pressed");
    }
    static double turned;
    static int32_t height;
    if (aim.turn) {
        turned += aim.turn * 360.0 / 0x10000;
        if (tells)
            say("the mouse turns the character by %.2f degrees; %.2f in all", aim.turn * 360.0 / 0x10000, turned);
    }
    if (tells && aim.height != height)
        say("the weapon points %s", aim.height > 0 ? "high" : aim.height < 0 ? "low" : "level");
    height = aim.height;
    if (tells && pointer != pointer_before)
        say("the pointer is %s", pointer ? "shown" : "hidden");
    before = pad;
    pointer_before = pointer;
}
