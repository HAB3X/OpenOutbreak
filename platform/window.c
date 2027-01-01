#include "window.h"

#include <math.h>
#include <stdlib.h>

#include "arrow.h"
#include "port.h"
#include "sdl.h"

#include "../drawing/renderer.h"
#include "../input/input.h"
#include "../input/typing.h"
#include "player.h"

static SDL_Window *window;
static SDL_MetalView metal_view;
static SDL_Gamepad *gamepads[MOST_DEVICES];     // from FIRST_CONTROLLER on
static bool full_screen, unseen, in_front = true, pointer_shown = true;
static double pretended_rate;               // of the screen that an unseen window has not got
static float pointer_x, pointer_y;           // in the window's dots

// ---- The whole screen --------------------------------------------------------------------------------------------------------------------------------------------

const char *const window_mode_names[WINDOW_MODES] = {"windowed", "borderless", "fullscreen"};
static WindowMode whole_mode = WINDOW_BORDERLESS;        // the way it covers the screen, now or next time

WindowMode window_mode(void) { return full_screen ? whole_mode : WINDOW_WINDOWED; }

static void cover_screen(void) {
    const SDL_DisplayMode *screen = sdl.SDL_GetCurrentDisplayMode(sdl.SDL_GetDisplayForWindow(window));
    sdl.SDL_SetWindowFullscreenMode(window, whole_mode == WINDOW_FULLSCREEN ? screen : NULL);
    sdl.SDL_SetWindowFullscreen(window, full_screen);
}

void window_set_mode(WindowMode mode) {
    full_screen = mode != WINDOW_WINDOWED;
    if (full_screen)
        whole_mode = mode;
    if (window)
        cover_screen();
}

void window_change_full_screen(void) { window_set_mode(full_screen ? WINDOW_WINDOWED : whole_mode); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------

void window_open(WindowKind kind) {
    static const char *const real_devices[] = {SDL_HINT_JOYSTICK_HIDAPI, SDL_HINT_JOYSTICK_IOKIT, SDL_HINT_JOYSTICK_MFI};
    SDL_WindowFlags graphics = kind == WINDOW_FOR_METAL ? SDL_WINDOW_METAL : SDL_WINDOW_VULKAN;
    sdl_load();
    unseen = kind == WINDOW_UNSEEN;
    if (unseen) {
        graphics = 0;
        sdl.SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        for (unsigned i = 0; i < COUNT(real_devices); i++)
            sdl.SDL_SetHint(real_devices[i], "0");
    }
    if (!sdl.SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
        stop_program("SDL could not start: %s", sdl.SDL_GetError());
    // Without Vulkan there is still a window, for what the graphics layer then has to say.
    if (graphics == SDL_WINDOW_VULKAN && !sdl.SDL_Vulkan_LoadLibrary(NULL)) {
        log_line("SDL has no Vulkan for the window: %s", sdl.SDL_GetError());
        graphics = 0;
    }
    // The shape of the TV the game was made for
    window = sdl.SDL_CreateWindow("OpenOutbreak", 960, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | graphics);
    if (!window)
        stop_program("SDL could not open a window: %s", sdl.SDL_GetError());
    if (full_screen)
        cover_screen();
}

void window_stop_for_player(const char *sentence) {
    if (window && !unseen && !log_is_read())
        sdl.SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenOutbreak", sentence, window);
    stop_for_player("%s", sentence);
}

void window_pretend_rate(double rate) { pretended_rate = rate; }
bool window_is_open(void) { return window != NULL; }

bool window_can_be_seen(void) {
    return window && !unseen && !(sdl.SDL_GetWindowFlags(window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN | SDL_WINDOW_OCCLUDED));
}

bool window_wants_pictures(void) { return unseen || window_can_be_seen(); }

void window_size(int32_t *width, int32_t *height) {
    int w = 0, h = 0;
    if (window)
        sdl.SDL_GetWindowSizeInPixels(window, &w, &h);
    *width = w;
    *height = h;
}

void window_set_size(int32_t width, int32_t height) { sdl.SDL_SetWindowSize(window, width, height); }

void window_fit(int32_t width, int32_t height) {
    enum { TITLE_BAR = 32 };
    int across, down, dots_across, dots_down;
    SDL_Rect room;
    sdl.SDL_GetWindowSize(window, &across, &down);
    sdl.SDL_GetWindowSizeInPixels(window, &dots_across, &dots_down);
    if (dots_across <= 0)
        return;
    float unit = (float)across / (float)dots_across, wide = (float)width * unit, high = (float)height * unit, part = 1;
    if (!unseen && sdl.SDL_GetDisplayUsableBounds(sdl.SDL_GetDisplayForWindow(window), &room))
        part = fminf(1, fminf((float)room.w / wide, (float)(room.h - TITLE_BAR) / high));
    window_set_size((int32_t)lroundf(wide * part), (int32_t)lroundf(high * part));
}

double window_refresh_rate(void) {
    if (unseen)
        return pretended_rate;
    const SDL_DisplayMode *mode = window ? sdl.SDL_GetCurrentDisplayMode(sdl.SDL_GetDisplayForWindow(window)) : NULL;
    return mode ? (double)mode->refresh_rate : 0;
}

void *window_metal_layer(void) {
    if (!metal_view)
        metal_view = sdl.SDL_Metal_CreateView(window);
    if (!metal_view)
        stop_program("SDL gave the window no place for Metal to draw: %s", sdl.SDL_GetError());
    return sdl.SDL_Metal_GetLayer(metal_view);
}

const char *const *window_vulkan_extensions(uint32_t *count) { return sdl.SDL_Vulkan_GetInstanceExtensions(count); }

bool window_vulkan_surface(void *instance, void *surface) {
    return sdl.SDL_Vulkan_CreateSurface(window, instance, NULL, surface);
}

void window_show_pointer(bool shows) {
    if (shows == pointer_shown)
        return;
    pointer_shown = shows;
    if (shows)
        sdl.SDL_ShowCursor();
    else
        sdl.SDL_HideCursor();
}

static uint8_t *arrow;                       // arrow_size dots wide and high, in the screen's dots
static int32_t arrow_size;

// `dots` for each of the system's units, 2 on many screens: the system takes a small picture, and a finer one with it.
static SDL_Cursor *make_cursor(bool active, float dots) {
    int32_t size = (int32_t)((float)arrow_size / dots + 0.5f);
    uint8_t *small = malloc((size_t)size * (size_t)size * 4);
    if (!small)
        return NULL;
    arrow_draw(active, size, small);
    SDL_Surface *surface = sdl.SDL_CreateSurfaceFrom(size, size, SDL_PIXELFORMAT_RGBA32, small, size * 4);
    SDL_Surface *finer = dots > 1 ? sdl.SDL_CreateSurfaceFrom(arrow_size, arrow_size, SDL_PIXELFORMAT_RGBA32, arrow, arrow_size * 4) : NULL;
    if (surface && finer)
        sdl.SDL_AddSurfaceAlternateImage(surface, finer);
    int point = size * ARROW_POINT / ARROW_SIZE;
    SDL_Cursor *cursor = surface ? sdl.SDL_CreateColorCursor(surface, point, point) : NULL;
    sdl.SDL_DestroySurface(finer);
    sdl.SDL_DestroySurface(surface);
    free(small);
    return cursor;
}

void window_point_with(bool active) {
    static int found = -1;
    static bool active_now;
    static SDL_Cursor *cursors[2];           // white, orange: made once for a size, so that going over buttons costs nothing
    int across = 0, down = 0;
    int32_t width, height;
    if (found < 0 && !(found = arrow_load()))
        log_line("the disc has no arrow for the mouse; the system's own is used");
    window_size(&width, &height);
    sdl.SDL_GetWindowSize(window, &across, &down);
    int32_t size = renderer_size_in_window(width, height, ARROW_SIZE);
    if (!found || size < 1 || across < 1 || (size == arrow_size && active == active_now))
        return;
    bool other_size = size != arrow_size;
    uint8_t *made = realloc(arrow, (size_t)size * (size_t)size * 4);
    if (!made)
        return;
    arrow = made;
    arrow_size = size;
    active_now = active;
    arrow_draw(active, size, arrow);
    SDL_Cursor *before[2] = {cursors[0], cursors[1]};
    if (other_size)
        cursors[0] = cursors[1] = NULL;
    if (!cursors[active])
        cursors[active] = make_cursor(active, (float)width / (float)across);
    if (cursors[active])
        sdl.SDL_SetCursor(cursors[active]);
    for (int i = 0; other_size && i < 2; i++)
        if (before[i])
            sdl.SDL_DestroyCursor(before[i]);
}

const uint8_t *window_arrow(int32_t *size) {
    *size = arrow_size;
    return arrow;
}

void window_hold_mouse(bool held, bool raw) {
    static bool is_held;
    if (held != is_held) {
        sdl.SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, raw ? "0" : "1");
        sdl.SDL_SetWindowRelativeMouseMode(window, held);
    }
    is_held = held;
}

const char *window_key_name(uint16_t source) {
    return source < KEY_COUNT ? sdl.SDL_GetKeyName(sdl.SDL_GetKeyFromScancode((SDL_Scancode)source, SDL_KMOD_NONE, false)) : NULL;
}

// What is printed on the buttons beside the four, where a maker has names of its own. Null: as on most controllers.
static const char *name_by_maker(SDL_GamepadType type, uint16_t source) {
    enum { SONY_3, SONY_4, SONY_5, NINTENDO, XBOX_TODAY, MAKERS };
    static const struct { uint16_t source; const char *names[MAKERS]; } all[] = {
        {PAD_SOURCES + SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, {"L1", "L1", "L1", "L", NULL}},
        {PAD_SOURCES + SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, {"R1", "R1", "R1", "R", NULL}},
        {PAD_AXES + 2 * SDL_GAMEPAD_AXIS_LEFT_TRIGGER + 1, {"L2", "L2", "L2", "ZL", NULL}},
        {PAD_AXES + 2 * SDL_GAMEPAD_AXIS_RIGHT_TRIGGER + 1, {"R2", "R2", "R2", "ZR", NULL}},
        {PAD_SOURCES + SDL_GAMEPAD_BUTTON_LEFT_STICK, {"L3", "L3", "L3", NULL, NULL}},
        {PAD_SOURCES + SDL_GAMEPAD_BUTTON_RIGHT_STICK, {"R3", "R3", "R3", NULL, NULL}},
        {PAD_SOURCES + SDL_GAMEPAD_BUTTON_BACK, {"Select", "Share", "Create", "-", "View"}},
        {PAD_SOURCES + SDL_GAMEPAD_BUTTON_START, {"Start", "Options", "Options", "+", "Menu"}},
    };
    int maker = type == SDL_GAMEPAD_TYPE_PS3 ? SONY_3 : type == SDL_GAMEPAD_TYPE_PS4 ? SONY_4 : type == SDL_GAMEPAD_TYPE_PS5 ? SONY_5 :
                type == SDL_GAMEPAD_TYPE_XBOXONE ? XBOX_TODAY : type >= SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO && type <= SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR ? NINTENDO : MAKERS;
    for (unsigned i = 0; maker < MAKERS && i < COUNT(all); i++)
        if (all[i].source == source)
            return all[i].names[maker];
    return NULL;
}

const char *window_button_name(int device, uint16_t source) {
    static const char *const names[] = {
        [SDL_GAMEPAD_BUTTON_LABEL_A] = "A",         [SDL_GAMEPAD_BUTTON_LABEL_B] = "B",
        [SDL_GAMEPAD_BUTTON_LABEL_X] = "X",         [SDL_GAMEPAD_BUTTON_LABEL_Y] = "Y",
        [SDL_GAMEPAD_BUTTON_LABEL_CROSS] = "Cross", [SDL_GAMEPAD_BUTTON_LABEL_CIRCLE] = "Circle",
        [SDL_GAMEPAD_BUTTON_LABEL_SQUARE] = "Square", [SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE] = "Triangle",
    };
    if (device < FIRST_CONTROLLER || !gamepads[device] || source < PAD_SOURCES)
        return NULL;
    const char *printed = name_by_maker(sdl.SDL_GetGamepadType(gamepads[device]), source);
    if (printed || source >= PAD_AXES)
        return printed;
    unsigned label = sdl.SDL_GetGamepadButtonLabel(gamepads[device], (SDL_GamepadButton)(source - PAD_SOURCES));
    return label < COUNT(names) ? names[label] : NULL;
}

// ---- Events -----------------------------------------------------------------------------------------------------------------------

bool window_pointer(float *x, float *y) {
    *x = pointer_x;
    *y = pointer_y;
    return window && pointer_shown;
}

// SDL counts the mouse in the window's own units, which are not the screen's dots on every screen.
static void in_picture(float *x, float *y) {
    int across = 0, down = 0;
    int32_t width, height;
    sdl.SDL_GetWindowSize(window, &across, &down);
    window_size(&width, &height);
    if (across <= 0 || down <= 0)
        return;
    pointer_x = *x * (float)width / (float)across;
    pointer_y = *y * (float)height / (float)down;
    renderer_place_in_picture(width, height, pointer_x, pointer_y, x, y);
}

static void mouse_button(const SDL_MouseButtonEvent *button) {
    static const Source sources[] = {[SDL_BUTTON_LEFT] = MOUSE_LEFT, [SDL_BUTTON_MIDDLE] = MOUSE_MIDDLE, [SDL_BUTTON_RIGHT] = MOUSE_RIGHT,
                                     [SDL_BUTTON_X1] = MOUSE_BACK, [SDL_BUTTON_X2] = MOUSE_FORWARD};
    if (button->button >= COUNT(sources) || !sources[button->button])
        return;
    float x = button->x, y = button->y;
    in_picture(&x, &y);
    input_mouse_button(sources[button->button], button->down, x, y);
}

static void mouse_moved(const SDL_MouseMotionEvent *motion) {
    float x = motion->x, y = motion->y;
    in_picture(&x, &y);
    input_mouse_moved(x, y, motion->xrel, motion->yrel);
}

static void wheel_turned(const SDL_MouseWheelEvent *wheel) {
    float x = wheel->mouse_x, y = wheel->mouse_y;
    in_picture(&x, &y);
    input_wheel(wheel->direction == SDL_MOUSEWHEEL_FLIPPED ? -wheel->y : wheel->y, x, y);
}

static int device_of(SDL_JoystickID id) {
    for (int i = FIRST_CONTROLLER; i < MOST_DEVICES; i++)
        if (gamepads[i] && sdl.SDL_GetGamepadID(gamepads[i]) == id)
            return i;
    return -1;
}

static void controller_went(SDL_JoystickID id) {
    int device = device_of(id);
    if (device < 0)
        return;
    sdl.SDL_CloseGamepad(gamepads[device]);
    gamepads[device] = NULL;
    input_device_gone(device);
    if (input_last_device() == device)
        player_leaves();
}

static void axis_moved(int device, int axis, int16_t value) {
    // -32768 to 32767; a trigger has only the upper half
    float way = value < 0 ? (float)value / 32768 : (float)value / 32767;
    Source lower = (Source)(PAD_AXES + axis * 2);
    input_axis(device, lower, way < 0 ? -way : 0);
    input_axis(device, (Source)(lower + 1), way > 0 ? way : 0);
}

// A controller tells its state to every program at once. Only the one in front may listen.
static void controller_axis(const SDL_GamepadAxisEvent *axis) {
    int device = device_of(axis->which);
    if (in_front && device >= 0 && axis->axis < SDL_GAMEPAD_AXIS_COUNT)
        axis_moved(device, axis->axis, axis->value);
}

static void controller_button(const SDL_GamepadButtonEvent *button) {
    int device = device_of(button->which);
    if ((in_front || !button->down) && device >= 0 && PAD_SOURCES + button->button < PAD_AXES)
        input_button(device, (Source)(PAD_SOURCES + button->button), button->down);
}

// SDL tells only of changes, so how a controller's sticks stand is asked for when the program begins to listen.
static void look_at_sticks(int device) {
    for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; i++) {
        int16_t value = sdl.SDL_GetGamepadAxis(gamepads[device], (SDL_GamepadAxis)i);
        if (value)
            axis_moved(device, i, value);
    }
}

static void window_came_to_front(bool front) {
    if (front && !in_front) {
        player_is_back();
        input_window_back();
        for (int i = FIRST_CONTROLLER; i < MOST_DEVICES; i++)
            if (gamepads[i])
                look_at_sticks(i);
    }
    if (!front) {
        input_window_left();
        player_leaves();
    }
    in_front = front;
}

static void controller_came(SDL_JoystickID id) {
    int place = FIRST_CONTROLLER;
    while (place < MOST_DEVICES && gamepads[place])
        place++;
    if (place == MOST_DEVICES || device_of(id) >= 0)
        return;
    gamepads[place] = sdl.SDL_OpenGamepad(id);
    if (!gamepads[place]) {
        log_line("a controller cannot be used: %s", sdl.SDL_GetError());
        return;
    }
    if (!in_front)
        return;
    look_at_sticks(place);
    for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT && PAD_SOURCES + i < PAD_AXES; i++)
        if (sdl.SDL_GetGamepadButton(gamepads[place], (SDL_GamepadButton)i))
            input_button(place, (Source)(PAD_SOURCES + i), true);
}

static void key_event(const SDL_KeyboardEvent *key) {
    if (key->scancode <= 0 || key->scancode >= KEY_COUNT)
        return;
    if (key->down && player_is_typing()) {
        if (key->scancode == SDL_SCANCODE_V && key->mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL) && !(key->mod & SDL_KMOD_ALT) && typing_is_ours()) {
            char *copied = sdl.SDL_GetClipboardText();
            if (copied)
                typing_pastes(copied);
            sdl.SDL_free(copied);
            return;
        }
        // The letter it writes on this player's keyboard, with Shift and AltGr as they are
        SDL_Keycode letter = sdl.SDL_GetKeyFromScancode(key->scancode, key->mod, false);
        typing_key((uint16_t)key->scancode, letter < 0x110000 ? letter : 0, key->mod & SDL_KMOD_SHIFT, key->mod & SDL_KMOD_CTRL);
    }
    if (!key->repeat)
        input_button(KEYBOARD_AND_MOUSE, (Source)key->scancode, key->down);
}

void window_take_events(void) {
    SDL_Event event;
    while (window && sdl.SDL_PollEvent(&event))
        switch (event.type) {
        case SDL_EVENT_QUIT: end_run();
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: key_event(&event.key); break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: mouse_button(&event.button); break;
        case SDL_EVENT_MOUSE_MOTION: mouse_moved(&event.motion); break;
        case SDL_EVENT_MOUSE_WHEEL: wheel_turned(&event.wheel); break;
        case SDL_EVENT_WINDOW_FOCUS_LOST: window_came_to_front(false); break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED: window_came_to_front(true); break;
        case SDL_EVENT_WINDOW_ENTER_FULLSCREEN: full_screen = true; break;       // the system's own button does it too
        case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN: full_screen = false; break;
        case SDL_EVENT_GAMEPAD_ADDED: controller_came(event.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_REMOVED: controller_went(event.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: controller_axis(&event.gaxis); break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP: controller_button(&event.gbutton); break;
        }
}

bool window_has_light(void) {
    int last = input_last_device();
    return last >= FIRST_CONTROLLER && gamepads[last] && sdl.SDL_GetBooleanProperty(sdl.SDL_GetGamepadProperties(gamepads[last]), SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN, false);
}

void window_light(uint32_t colour) {
    static uint32_t shown;
    static SDL_Gamepad *on;
    int last = input_last_device();
    if (last < FIRST_CONTROLLER || !gamepads[last] || (on == gamepads[last] && shown == colour) || (on != gamepads[last] && !colour))
        return;
    on = gamepads[last];
    shown = colour;
    uint32_t light = colour ? colour : 0x000040;          // its own blue, as nearly as a program can give it back
    sdl.SDL_SetGamepadLED(on, (uint8_t)(light >> 16), (uint8_t)(light >> 8), (uint8_t)light);
}

void window_shake(float small, float big) {
    const uint32_t LONGEST = 10000;         // thousandths of a second, in case the game never says stop
    static int shaken;
    int last = input_last_device();
    if (last >= FIRST_CONTROLLER && last != shaken) {
        if (gamepads[shaken])
            sdl.SDL_RumbleGamepad(gamepads[shaken], 0, 0, 0);
        shaken = last;
    }
    if (gamepads[shaken])
        sdl.SDL_RumbleGamepad(gamepads[shaken], (uint16_t)(big * 0xFFFF), (uint16_t)(small * 0xFFFF), LONGEST);
}
