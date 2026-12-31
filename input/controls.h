// The player's own controls: which keys and buttons each action has, and how the mouse aims. Kept in a text file that can be edited by
// hand (docs/CONTROLS.md); a settings screen can use the same functions.
#pragma once

#include <stdbool.h>

#include "actions.h"
#include "sources.h"

typedef enum { MARK_NONE, MARK_CROSSHAIR, MARK_LASER, MARK_BOTH, AIM_MARKS } AimMark;      // the first two as bits
extern const char *const aim_mark_names[AIM_MARKS];

typedef struct Controls {
    Source sources[ACTION_COUNT][SOURCES_EACH];       // NO_SOURCE where there are fewer
    bool switched[ACTION_COUNT];                      // one press on, the next off; only for actions that are `held`
    int32_t stick_speed;                              // of the player's own camera, in hundredths
    int32_t stick_rest;                               // how far a stick can be pushed before it counts, in hundredths of all the way
    bool light_bar;                                   // a controller's light shows how the character is
    int32_t mouse_speed, mouse_speed_up_down;         // in hundredths
    bool mouse_upside_down;                           // the mouse pushed away aims lower
    bool mouse_raw;                                   // as the mouse itself moves; off: with what the system makes of it
    bool mouse_acceleration;                          // a quick hand aims further than a slow one over the same way
    bool aims_at_pointer;                             // the character turns to where the pointer is, not by the mouse's motion
    AimMark aim_mark;                                 // what is drawn then
    bool right_button_chooses;                        // on a controller: chooses and acts, and the lower one goes back and runs, as on the Japanese disc
    bool pause_when_left;                            // leaving the window or losing a controller opens the pause menu
    bool start_pauses;                                // on a controller, in play: START the pause menu, SELECT the inventory; off: as on the PS2
} Controls;
extern Controls controls;
enum { LEAST_MOUSE_SPEED = 10, MOST_MOUSE_SPEED = 1000, MOST_STICK_REST = 50 };

void controls_reset(void);
void controls_reset_action(int action);

// Gives an action one more key, at a place from 0 to SOURCES_EACH - 1, or takes it away with NO_SOURCE. The same key may serve several
// actions; controls_other_action finds another one that uses it at the same time, so that a player can be told. -1: none.
void controls_set(int action, int place, Source source);
int controls_other_action(int action, Source source);
// An action's keys, SOURCES_EACH of them: its own, or for one that closes something, those of the action that opened it.
const Source *controls_of(int action);
// The same for one kind of screen. A controller's own buttons can be changed for play only: in menus each stays what it was at first, so that nobody
// is ever without a way to choose or to turn a page.
const Source *controls_in(int action, InputMode mode);
// Whether this key does this action's work now. Where one key has several actions, going back comes first, then closing what was opened, then
// turning pages; of the rest all count. `original` leaves out what only a controller of today has.
bool controls_counts(int action, Source source, InputMode mode, bool original);
void controls_zoom(bool zooms);                         // whether the camera is behind the character, so that the keys for its distance count

// Reads the file. What it does not say, or says in a way nobody can read, stays as it is at first; `say` gets a line for each such thing.
// The same words are put into the file, as a remark above the line they are about, because a player sees the file and not the log; they go
// again once the line is right. False when there is no such file.
bool controls_read(const char *path, void (*say)(const char *line));
// Writes a new file and only then puts it in place, so a crash cannot leave half of one. A file that could not be read in full is kept
// beside it with ".old" at the end.
bool controls_write(const char *path);
