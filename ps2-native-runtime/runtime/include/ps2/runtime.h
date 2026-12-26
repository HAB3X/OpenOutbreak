// What a game's program gives the runtime
#pragma once

#include <stdint.h>

// A game's own setting in the runtime's PC menus (the pause menu's Options and Extras): a row with choices. Its tab: "Gameplay",
// "Display", "Sound" or "Controls" put it on the runtime's own tab of that name (after the runtime's rows), "Extras" on the
// Extras screen (the pause menu has Extras when the game has any), any other name a tab of its own after the runtime's. The
// choice made is saved in the settings folder's options.txt (by its tab, name and choice's label) and set again at the game's
// first vertical blank of each run
typedef struct Ps2GameSetting
{
    const char* tab;              // the Options tab it's on ("Gameplay", "Sound", "Extras"...)
    const char* name;             // its label
    const char* const* choices;   // the choices' labels, ending with NULL ("Off", "On", NULL)
    int (*get)(void);             // the choice now (asked on the presenter's thread: reading the game's memory is fine)
    void (*set)(int choice);      // a choice made (called on the game's side, between its instructions; saved by the runtime)
    const char* group;            // optional: a heading over a run of settings in it (NULL: none)
    const char* description;      // optional: the line the menus show for it while it's chosen (NULL: none)
    int initial;                  // the choice it starts with: what a tab's reset puts back (0 when not given)
    int unsaved;                  // nonzero: the game keeps the value itself (its own save), so the runtime does not save it in options.txt
    int (*visible)(void);         // optional: nonzero while the setting is on its page (NULL: always); a hidden one is skipped by every settings screen
} Ps2GameSetting;

// A game's own action in the PC menus (a button: e.g. a level of the level select). Its tab as a setting's; "Pause" makes it an
// item of the pause menu itself, before Quit (e.g. "Quit to title"). A group's heading is shown over each run of actions in it.
// An action not available now is shown greyed
typedef struct Ps2GameAction
{
    const char* tab;              // the tab ("Extras")
    const char* group;            // a heading over a group of actions (NULL: none)
    const char* name;             // its label
    int (*available)(void);       // whether it can be chosen now (NULL: always)
    void (*run)(void);            // chosen: called on the game's side, between its instructions, with the menu closed
    const char* description;      // optional: the line the menus show for it while it's chosen (NULL: none)
    int (*visible)(void);         // optional: nonzero while the action is on its page (NULL: always), as a setting's
    const char* question;         // optional: asked with a Yes and a No before the action is done (NULL: done at once)
} Ps2GameAction;

// A game's own control on the keyboard and mouse (the PC menus' Controls and bindings.txt), for a game the runtime's defaults
// (the Crash Twinsanity port's) don't suit, or whose controls differ by what's being played (on foot, driving...): what it
// presses on port 0's controller, its keys by default, and its mode. Only the controls of the mode the game is in
// (Ps2GameInfo::mode) press anything, so a key can be a different control in each mode, and a key taken for a control is
// taken from another control of its mode only. The runtime adds the PC menus' key (Escape) to them
typedef struct Ps2GameControl
{
    const char* name;   // its name in bindings.txt ("drive_accelerate")
    const char* label;  // its row in Controls ("Accelerate")
    const char* press;  // what it presses: PS2 buttons as --press names them, joined by + ("cross", "l1", "cross+start"), a
                        // stick's direction ("left_up", "left_down", "left_left", "left_right", "right_up", "right_down",
                        // "right_left", "right_right"), "walk" (the left stick at half, on and off), or "port" (nothing on
                        // the controller: the port's own key, its presses taken with ps2_take_control_presses)
    const char* keys;   // its keys by default as bindings.txt names them, joined by commas ("W, Up"; "" for none)
    int mode;           // its mode: an index into Ps2GameInfo::modes
    int hold;           // optional: nonzero for a control held down for as long as it lasts (run, aim): the PC menus' Hold to
                        // toggle then latches it on at one press and off at the next. Its buttons must be no other control's
                        // in its mode (the latch is the buttons')
    const char* retired; // optional: the keys it had by default before (as `keys`): a bindings.txt written then, whose keys for it
                        // are still exactly those, takes the current default
} Ps2GameControl;

typedef struct Ps2GameInfo
{
    const char* title;
    // The executable SYSTEM.CNF boots, and its size: the recompiled code is for that one
    const char* executable;
    uint32_t executableSize;
    // Called before the boot: the game's own IOP servers (ps2/iop.h) are registered here
    void (*init)(void);
    // Optional. Whether the game is taking typed text now (a name's entry): the keyboard types instead of pressing buttons,
    // and what's typed waits in ps2_take_typed. Asked from the presenter's thread (reading the game's memory is fine)
    int (*typing)(void);
    // Optional. Called at every vertical blank on the game's side, between its instructions (the game's own memory can be
    // changed here: typed text put in)
    void (*vblank)(void);
    // Optional. Whether a menu is up: Return is then cross (confirm) and Backspace triangle (back), and the mouse's left
    // button clicks (ps2_take_click) instead of pressing its bound button
    int (*menu)(void);
    // Optional. The game's own settings and actions in the runtime's PC menus
    const Ps2GameSetting* settings;
    int settingCount;
    const Ps2GameAction* actions;
    int actionCount;
    // Optional. The settings folder's name in the settings root (ps2_settings_root: the saves, the options, the disc's
    // path); NULL: "PS2 Native Runtime/<executable>"
    const char* folder;
    // Optional. Nonzero: the game's own pause menu is kept. The menu key (Escape) is then Start (a game with controls of its own has none: it binds Escape itself), the PC options have no key (they open from the game's own options screen), a gamepad's Back is Select,
    // and the PC menus have no pause menu of their own: their Options (with an Extras tab for the game's Extras and Pause
    // actions) open when the game asks (ps2_open_settings, e.g. from a line of its own options menu), and going back from them
    // goes back to the game
    int ownPause;
    // Optional. The game's own keyboard and mouse controls (above) instead of the runtime's, and their modes: the modes' names
    // (Controls' headings, in this order) and the mode the game is in now (an index into modes; asked on the presenter's
    // thread at each input update, so reading the game's memory is fine). A game with controls of its own decides what Return
    // and Backspace are in its menus: the runtime's own (Return is cross and Backspace triangle while menu says a menu is up)
    // are for its defaults
    const Ps2GameControl* controls;
    int controlCount;
    const char* const* modes;
    int modeCount;
    int (*mode)(void);
    // Optional. Which stick the mouse moves now (0 none, 1 the left, 2 the right), given the PS2 buttons the player is pressing
    // this update: the pointer is captured while it does (the window's relative mouse mode) and the mouse's motion moves that
    // stick beside the keys, across by its speed (a turn as fast as the mouse moves) and up and down by where it was moved to
    // (an aim held high until the mouse comes back down). A game whose aiming is a stick held with a button (the PC releases
    // of Resident Evil 4 and 5 aim with the mouse). PS2_MOUSE_LOOK: the pointer is captured and its motion moves no stick:
    // the game takes it itself (ps2_take_mouse_motion), for a camera of its own turned by the mouse
    int (*mouseStick)(uint32_t pressed);
    // Optional. The DNS server the network configuration names (the address of the revived servers' own, say): the names
    // the game looks up for online play go to it. NULL: the Mac's own resolver. --dns overrides it
    const char* networkDns;
    // Optional. Nonzero: a frame mask that keeps only part of a colour channel is drawn as if that channel were written whole
    // by the GPU renderer (the software GS stays exact). For a game whose masked bits nothing ever reads back or shows: OpenGL
    // can't mask part of a channel, so each such primitive is a shader blend on a copy of the frame, a render pass each where
    // they overlap (Biohazard Outbreak masks red's lowest bit for all its 3D; its bar ran at 4-8 frames a second)
    int gsLooseFrameMasks;
    // Optional. Nonzero: a blend whose texture has a region clamp or repeat is made by the GPU's blending, as every other blend
    // is (its rounding, where the GS truncates: a channel can differ by one a blend), by the GPU renderer (the software GS stays
    // exact). Otherwise each is a shader blend on a copy of the frame, a render pass and a command buffer of its own: effects
    // that build on what they drew before frame after frame (CTTR's glow) need the truncation. For a game whose region modes
    // aren't such effects (Biohazard Outbreak's text: each glyph a region of its texture; its menus ran at 7-22 frames a second)
    int gsRoundedRegionBlends;
    // Optional. Nonzero: VIF1 and VU1 run on a thread of their own between the game's and the GS's, as the PS2's EE goes on
    // while they work: the GS gets the same data in the same order, the EE's reads and writes of VIF1's registers and VU1's
    // memory wait for them. For a game whose VIF1 codes have no interrupt bit (the DMA has ended for the EE before VIF1 gets to
    // it; one stops the program). VU1 was most of the EE's time in Biohazard Outbreak's 3D
    int vu1Thread;
    // Optional. The picture's defaults for this game, where its player hasn't chosen (graphics.txt, the PC menus, --gs and
    // --scale choose): its renderer, "metal" (the GPU through Metal; OpenGL where there's no Apple GPU), "hardware" (through
    // OpenGL) or "software" (NULL: hardware), and its scale, 1-8 times the PS2's resolution (0: 3)
    const char* gsRenderer;
    int gsScale;
    // Optional. The share of a stick's push (0-1) the game itself ignores, measured: the PC menus then offer Compensate game
    // deadzone, which makes a gamepad stick's smallest push past its own rest count (0: not offered)
    float stickDeadzone;
    // Optional. The PC menus' look: "crash" (NULL: the Crash Twinsanity port's options screen) or "outbreak" (Biohazard
    // Outbreak's own menus' look: ui/menutheme.h)
    const char* menuTheme;
    // Optional. Called once at start-up, the settings folder known: the path of a patch to lay over the disc after the --patch ones
    // (the player's language, say), or NULL for none. The text stays valid
    const char* (*extraPatch)(const char* settingsDir);
    // Optional. Widescreen (16:9) for a game that can draw its 3D wider (below): PS2_WIDESCREEN_OFF or PS2_WIDESCREEN_ON, how
    // it is until the player chooses (the PC menus' Display tab, graphics.txt's widescreen); 0: the game has none. While it's
    // on, the picture is shown 16:9 from the game's own 4:3 buffers: the game draws its 3D for that itself, asking
    // ps2_widescreen() where it sets its projection (its view wider, as high: the aspect it gives times 4/3), and the GS draws
    // its 2D (what the EE sends the GIF, paths 2 and 3: menus, text, movies) at three quarters of its width in the middle, so it
    // keeps its shape; what spans the whole picture's width as a fade, a bar or a pattern stays as wide as the 16:9 picture.
    // For a game whose 3D all comes from VU1 (the GIF's path 1)
    int widescreen;
    // Optional. A tab of the PC menus' Options (a setting's tab: "Camera") that a game can open on its own over the running game (the runtime has no key for it: the game asks): not
    // paused and not dimmed, in a narrow panel at the picture's right, so what a row sets is seen as it's set (a camera's
    // framing). The game gets no input meanwhile; Escape closes it. NULL: none. OpenOutbreak does not use it
    const char* liveTab;
    // Optional. Megabytes of main memory beyond the PS2's 32, mapped at 0x02000000 (and at main memory's mirrors: 0x22000000,
    // 0x32000000, 0x82000000, 0xA2000000) for the game's own native code to place things the PS2's memory can't hold (a heap
    // made bigger by an override). The game still sees a PS2's 32 MB (GetMemorySize); the DMAC, the IOP's transfers and
    // --control reach the region as main memory. 0: none (at most 224, below the hardware registers at 0x10000000)
    int extraRamMb;
    // Optional. A disc patch of the game's own, laid after --patch's (`given`, `count` of them, in order): asked once the
    // settings are read, before the disc is read through the patches (a patch a setting decides, built where the player's
    // machine keeps it). NULL or "": none
    const char* (*patch)(const char* const* given, int count);
} Ps2GameInfo;

#define PS2_WIDESCREEN_OFF 1
#define PS2_WIDESCREEN_ON 2

// Whether the picture is widescreen now (16:9: the player's choice, for a game with Ps2GameInfo::widescreen): the game's 3D is
// to be drawn for it. Any thread
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_widescreen(void);

// The picture's width over a 4:3 picture's (1 for 4:3, 4/3 for 16:9, 7/4 for 21:9): the game's projection aspect is made this
// much wider when ps2_widescreen() is not 0. Any thread
#ifdef __cplusplus
extern "C"
#endif
    float
    ps2_widescreen_factor(void);

// The 2D the game sends from now on (until the next call) is its HUD in play (1), or not (0): with the HUD placement at the edges
// it stands there instead of in the middle 4:3. Called from the game's side, in step with the picture's data
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_hud_zone(int on);

// Sharp shadows on (1) or off (0) from the frames drawn after this call (the hardware renderers; nothing at the PS2's resolution):
// a shadow buffer the game lays over the frame a texel a pixel is copied sample for sample at the internal resolution, instead of
// as the game's coordinates say. Off at the start. Called from the game's side; a call that changes nothing costs nothing
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_sharp_shadows(int on);

// The bytes of extra main memory mapped at 0x02000000 (Ps2GameInfo::extraRamMb's, 0 when none): for the game's native code
// that places things there. Any thread
#ifdef __cplusplus
extern "C"
#endif
    uint32_t
    ps2_extra_ram(void);

// A prompt shown over the picture near its bottom (the PC menus' style: e.g. "Hold any button to skip"), NULL to take it down
// (it fades in and out); not shown while the PC menus are up. Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_show_prompt(const char* text);

// Whether the PC menus are up (the game is paused under them: its code stops at its next poll point, its time and sound stand
// still)
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_menus_open(void);

// Whether any button, key or mouse button of the player's is held now (for "hold any button to skip")
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_any_input_held(void);

// The mouse over the picture: where it is (0-1 across and down the PS2's picture; false when it's outside it or hasn't moved
// since the last ask), and its left button's clicks, taken one at a time (where, the same way)
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_mouse_moved(float* x, float* y);
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_take_click(float* x, float* y);

// One of the game's hold controls (Ps2GameControl::hold, by its name) set to toggle: one press switches it on and the next off, so
// its key need not be held. The PC menus' Hold to toggle does the same for all of them at once. Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_control_toggle(const char* name, int on);

// The mouse stick's up and down (Ps2GameInfo::mouseStick's 1 and 2) the other way round: moving the mouse up aims down. Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_mouse_stick_invert(int on);

// While the pointer is captured (the mouse aiming or turning a camera): 1, the mouse's own motion with none of the system's pointer
// speed or acceleration (the default); 0, the motion as the system's pointer would move. Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_mouse_raw(int on);

// A "port" control's presses (Ps2GameControl::press): how many times its keys went down, in its mode, since the last take;
// taken. For a port's own key (a camera's view switched) that is no button of the PS2's. Any thread
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_take_control_presses(const char* name);
// Whether a "port" control's keys are held now (a camera turned for as long as its key is down). Any thread
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_control_held(const char* name);

// While the game says a menu is up (Ps2GameInfo::menu): the mouse's other buttons' clicks (kind: SDL's button numbers, 2 middle, 3
// right, 4 and 5 the extra ones) and the wheel's turns (PS2_MOUSE_WHEEL_UP, PS2_MOUSE_WHEEL_DOWN), each with where the mouse was
// (0-1 over the picture), taken one at a time. The left button's clicks come from ps2_take_click
// The keys pressed while the game says a menu is up (SDL scancodes, as the keys' own: Escape 41, Delete 76), taken one at a time
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_take_key(int* scancode);
// A game's own screen takes the pad: while on, the game is given a still pad, and ps2_read_pad gives the buttons held (PS2 bits, in the order
// select, l3, r3, start, up, right, down, left, l2, r2, l1, r1, triangle, circle, cross, square from bit 0). Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_capture_pad(int on);
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_read_pad(void);
// The sticks as the player pushes them now, whether or not the pad is captured (ps2_capture_pad): each axis -1 to 1, right and down
// positive, from the keys bound to a stick's directions in the game's mode or the gamepad's own sticks. For a screen of the game's own
// that moves something with the sticks while the game is given a still pad (a free camera). Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_read_sticks(float* leftX, float* leftY, float* rightX, float* rightY);
#define PS2_MOUSE_WHEEL_UP 100
#define PS2_MOUSE_WHEEL_DOWN 101
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_take_mouse_event(int* kind, float* x, float* y);

// What's been typed while the game was taking text (UTF-8; '\b' for backspace, '\r' for return), taken: up to max bytes into
// out, the count returned
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_take_typed(char* out, int max);

// The style the player's prompts are in now, as the PC menus' Button prompts setting decides (the device used last, or always
// one): 0 the keyboard and mouse, 1 PlayStation, 2 Xbox, 3 Nintendo Switch. Any thread
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_prompt_style(void);

// The Button prompts choice (0 automatic, 1 keyboard, 2 PlayStation, 3 Xbox, 4 Nintendo Switch) and a way to make it: kept in options.txt
// as if chosen in the PC menus. Any thread
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_prompt_choice(void);
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_prompt_choice(int choice);

// The folder of this game's settings (options.txt, the bindings, what a mod keeps for the player), without a final separator (UTF-8)
#ifdef __cplusplus
extern "C"
#endif
    const char*
    ps2_settings_directory(void);

// What the player presses for one of port 0's controls in the game's current mode, named for a prompt in a style (above): a
// control is a PS2 button or several as --press names them ("cross", "l1"), "left" or "right" (a stick, all its directions),
// or "dpad". On the keyboard, the first key bound to it ("Space"; a stick's or the d-pad's four keys "W/A/S/D", "WASD" and
// "Arrows" for those); on a gamepad, its button's name in the style ("A", "Cross", "B", "LB", "Left stick", "D-pad"). Written to
// out (with its 0, at most size bytes); its length, 0 when nothing presses it. The game's side, between its instructions
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_control_name(const char* control, int style, char* out, int size);

// A stick (0 the left, 1 the right) pushed from the game's side (each axis -1 to 1, as the PS2 reads it: up is -y) for a while
// (seconds of game time), added to what the player's keys and pad push; a game's mouse-driven scrolling and zooming
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_push_stick(int stick, float x, float y, double seconds);

// Whether the left mouse button is down now (from its events: a press and release between two polls still counts until the up)
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_mouse_left_held(void);

// Port 0's buttons (PS2 bits: cross is 1 << 14) pressed from the game's side for a while (seconds of game time)
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_press_buttons(uint32_t buttons, double seconds);

// Whether the program was started with --online-preview: the game's Online screens open on mock data and connect to nothing
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_online_preview(void);

// The DNS server the game's network configuration names from now on (the game reads it when its setup loads the configuration): the old PS2
// Outbreak servers' DNS by default, another server's address to play on it. An empty text is the Mac's own resolver. Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_network_set_dns(const char* address);

// Every name the game looks up from now on is answered with this address (a dotted address of the Mac's or the LAN's: a server of our own that stands in for
// all the old servers), with no DNS server asked. An empty text goes back to the DNS servers. Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_network_set_name_answer(const char* address);

// The gamepad's light bar (DualSense, DualShock 4) set to a colour (0 to 255 each); red below 0 gives it back to the controller. Gamepads without one ignore it
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_gamepad_light(int red, int green, int blue);

// Text put on the system clipboard (an address or a room code to share)
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_clipboard(const char* text);

// The least time between the starts of two taps, in the game's frames (0: none, the default). A tap shorter than the
// game's frame is shown to it for whole frames, and taps close together one after the other; for a menu that ignores input for a
// while after each move, this keeps quick taps from falling in that time (each waits its turn). A key held isn't spaced. Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_tap_spacing(int vblanks);

// The PC menus' Options opened over the game (paused under them), for a game with its own pause menu (Ps2GameInfo::ownPause).
// Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_open_settings(void);

// The Options as text, for a game that draws its own settings screen (the pages and rows of the PC menus' model, none of it drawn
// by the runtime). ps2_settings_open builds the pages and returns how many there are; each page's visible rows are then numbered
// from 0 and read as they are now; a row's value text is what the menus would show. Called on the game's side
#ifdef __cplusplus
extern "C"
{
#endif
typedef struct Ps2SettingsRow
{
    const char* label;
    const char* value;       // the value as text ("" for none)
    const char* description; // the line the menus show while it's chosen ("" for none)
    int kind;                // 0 a heading, 1 a choice or slider (changed with ps2_settings_change), 2 an action, 3 a key binding (see below)
    int place;               // a choice's or slider's place, 0 to maximum
    int maximum;
    int bar;                 // 1 when the values are numbers in a row (a volume): drawn as a bar
    int enabled;             // 0 when it can't be changed now
    int changed;             // 1 when it is not the value it starts with (a reset puts that back)
    const char* question;    // an action's: what the screen asks, with a Yes and a No, before it does it ("" for none)
} Ps2SettingsRow;
int ps2_settings_open(void);       // for the pause settings in play
int ps2_settings_open_title(void); // for the main menu's settings (the cheats switch and the like)
int ps2_settings_open_rules(void); // the main menu's settings with only the Rules page (the scenario select's Rules screen)
int ps2_settings_in_play(void);      // 1 when the settings were opened from a scenario (the pause), 0 from the main menu
const char* ps2_settings_page_title(int page);
int ps2_settings_row_count(int page);
int ps2_settings_row(int page, int row, Ps2SettingsRow* out);
// A choice stepped or a slider moved by `by` (+1 or -1), or an action done
void ps2_settings_change(int page, int row, int by);
void ps2_settings_activate(int page, int row);
// A key binding row (kind 3): the key cells (how many, then each one's key as text, "" for none), a cell bound to a key (source 0:
// an SDL scancode from ps2_take_key; source 1: a mouse button, SDL's number) or cleared, and the controller's control for it
int ps2_settings_binding_columns(void);
const char* ps2_settings_binding_key(int page, int row, int column);
const char* ps2_settings_binding_pad(int page, int row);
void ps2_settings_bind(int page, int row, int column, int source, int code);
void ps2_settings_clear_key(int page, int row, int column);
// A choice or slider put back to the value it starts with (when that is known: Ps2SettingsRow's changed)
void ps2_settings_reset_row(int page, int row);
#ifdef __cplusplus
}
#endif

// The folder the games' settings folders are in, ending in a separator (UTF-8): ~/Library/Application Support/ on macOS,
// %APPDATA%\ on Windows, $XDG_DATA_HOME/ (~/.local/share/) on Linux; $RECOMPLAUNCHER_DATA/ when that's set. Other programs' folders beside them (a launcher's) are
// found from it too. Any thread
#ifdef __cplusplus
extern "C"
#endif
    const char*
    ps2_settings_root(void);

// The folder the memory card images are in now (--memcards, or the settings folder's memcards for the profile in profile.txt)
#ifdef __cplusplus
extern "C"
#endif
    const char*
    ps2_memcard_dir(void);

// A game that keeps its saves another way gives the card's image itself: `source` is asked once, when the game first uses the card,
// for the image's path (NULL: the memory card folder's port0.ps2 as usual). The image is then the game's code's to make, keep and
// back up: the runtime only reads and writes its pages. Set before the game starts
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_memcard_set_image(const char* (*source)(void));

// How many times the card's image has been written so far (a page written or a block erased, each flushed to the file). Any thread
#ifdef __cplusplus
extern "C"
#endif
    unsigned
    ps2_memcard_writes(void);

// The settings folder (options.txt, bindings.txt, the logs, the memory cards, the settings written by the games' own code)
#ifdef __cplusplus
extern "C"
#endif
    const char*
    ps2_settings_dir(void);

// Ps2GameInfo::mouseStick's value for the mouse's motion taken by the game itself (ps2_take_mouse_motion)
#define PS2_MOUSE_LOOK 3

// The mouse's motion while Ps2GameInfo::mouseStick says PS2_MOUSE_LOOK: the window's pixels it moved since the last take (+x
// right, +y down), taken; 0 when it hasn't moved. Any thread
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_take_mouse_motion(float* dx, float* dy);

// The wheel's turns while no menu is up (Ps2GameInfo::menu says none): lines turned since the last take (+ away from the player,
// - towards), taken; 0 when it hasn't turned. For a game's own use of the wheel in play (a camera's zoom). Any thread
#ifdef __cplusplus
extern "C"
#endif
    int
    ps2_take_mouse_wheel(float* lines);

// The speed the game runs at, 1 as the TV's (0.25 to 8): its vertical blanks and its clock go that much faster (fast-forward). Sound
// does not follow. Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_speed(double speed);

// The game's picture saved as a PNG: `path` is the whole path without the ".png" (its folder must exist); taken at the next picture,
// without what the PC menus draw over it. Any thread
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_screenshot(const char* path);

// A crosshair drawn over the middle of the game's picture by the PC menus' overlay (not part of the picture: the picture's
// snapshots and recordings don't have it), until changed; not drawn while the PC menus are up. Sizes in the overlay's
// reference pixels (a 1280 x 720 window's: scaled with the window)
typedef struct Ps2Crosshair
{
    int visible;
    int style;          // 0 a dot, 1 a cross
    float size;         // the dot's radius or the cross's arms' length
    float gap;          // between the middle and each arm (a cross)
    float thickness;    // the arms' (a cross)
    uint32_t rgb;       // 0xRRGGBB
    float dx, dy;       // from the picture's middle (+x right, +y down)
    float opacity;      // 0-1
} Ps2Crosshair;
#ifdef __cplusplus
extern "C"
#endif
    void
    ps2_set_crosshair(const Ps2Crosshair* crosshair);

// Runs the game: parses the options, boots the disc, and returns only when the game ends
int ps2_main(int argc, char** argv, const Ps2GameInfo* game);
