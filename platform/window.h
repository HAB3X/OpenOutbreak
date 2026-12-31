// The game's window. Without window_open none of the others do anything.
#pragma once

#include <stdbool.h>
#include <stdint.h>

// WINDOW_UNSEEN is for tests: it has a size and takes events, but no screen shows it, and it knows no real keyboard, mouse or controller.
typedef enum { WINDOW_FOR_METAL, WINDOW_FOR_VULKAN, WINDOW_UNSEEN } WindowKind;
void window_open(WindowKind kind);
bool window_is_open(void);
// Ends the program with a sentence for the player: in a box too, when nobody would read it otherwise.
_Noreturn void window_stop_for_player(const char *sentence);

// Takes in what happened since last time: keys, controllers, a new size, closing (which ends the run).
void window_take_events(void);
// False while nothing of it can be seen, when drawing it would only wait.
bool window_can_be_seen(void);
// Whether pictures are wanted: it can be seen, or it is a test's, which has no screen but is timed as if it had one.
bool window_wants_pictures(void);
void window_size(int32_t *width, int32_t *height);        // in dots of the screen
void window_set_size(int32_t width, int32_t height);      // in the system's own units
void window_fit(int32_t width, int32_t height);           // in dots; smaller in the same shape where the screen has no room for it
double window_refresh_rate(void);
// For tests: how often the screen of an unseen window would refresh.
void window_pretend_rate(double rate);                         // of the screen it is on, in Hz; 0 when it is not known

// For the graphics systems
void *window_metal_layer(void);
const char *const *window_vulkan_extensions(uint32_t *count);
bool window_vulkan_surface(void *instance, void *surface);     // a VkInstance, and where to put the VkSurfaceKHR

// How the window lies on the screen, by the names of the settings file. Borderless covers the screen as it is; fullscreen has the screen for itself.
typedef enum { WINDOW_WINDOWED, WINDOW_BORDERLESS, WINDOW_FULLSCREEN, WINDOW_MODES } WindowMode;
extern const char *const window_mode_names[WINDOW_MODES];
WindowMode window_mode(void);
void window_set_mode(WindowMode mode);                    // before the window opens, too: then it opens so
// To the whole screen and back, in the way that was used last.
void window_change_full_screen(void);
void window_show_pointer(bool shows);
// The game's own arrow, for the size the picture has in the window; orange (`active`) over something that can be clicked.
void window_point_with(bool active);
// The arrow as it is now, `size` dots wide and high, for a saved picture; null when it is not known.
const uint8_t *window_arrow(int32_t *size);
// Held, the mouse cannot leave the window and only its motion counts: for aiming.
void window_hold_mouse(bool held, bool raw);      // raw: as the mouse itself moves, without the system's own speed
// Where the pointer is, in the window's dots; false while it is hidden.
bool window_pointer(float *x, float *y);
// What a key is called on the player's own keyboard; null for a source that is no key.
const char *window_key_name(uint16_t source);
// What a controller's button is called on this controller, "Cross" or "A"; null when it is no button, or has no such name.
// The light of the controller used last, 0xRRGGBB; 0 gives it back.
bool window_has_light(void);
void window_light(uint32_t colour);
const char *window_button_name(int device, uint16_t source);
// The motors of the controller used last, from 0 to 1, until the next call.
void window_shake(float small, float big);
