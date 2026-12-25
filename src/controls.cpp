#include "controls.h"
#include "comfort.h"
#include "narrator.h"
#include "native_online.h"
#include "native_settings.h"
#include "photo.h"

#include "guest_memory.h"
#include "menus.h"
#include "text_map.h"

#include "ps2/iop.h"

#include <algorithm>
#include <atomic>

namespace BiohazardControls
{
namespace
{
enum Mode : int
{
    Play,
    MenuMode,
    Title,
    Pause,
    PhotoMode, // photo mode's free camera over play (src/photo.h)
};

const char* const Modes[] = {"Play", "Menus", "Title, movies and cutscenes", "Pause menu", "Photo mode"};

// Escape is the game's own pause in play (SELECT's pause menu: the game stops, which it doesn't behind the status screen,
// START's, on Tab), SELECT again in that menu (closing it), START in the title and CROSS (back) in the other menus, where
// START is the status screen's own key (Tab): the status screen's cross closes it from its top level. Arrows and WASD are the D-pad in the menus; in play WASD is the left
// stick. The right button does nothing in the menus unless bound (menu_back, menu_confirm); the left button points and clicks
// (src/pointer.h)
const Ps2GameControl Controls[] = {
    // Play: the game's own roles (its controller settings, type A): circle is the action and, with the weapon ready, the
    // attack; cross runs (and cancels); square is the ad-lib; triangle the map screen; L1 reloads; R1 readies, R2 readies
    // forward (no aiming at a target); L2 is the appeal shift (calling a partner by name); the right stick's four ways are
    // the appeals (seen in play: up "Go!", down "This way!", left "Help me!", right thanks or sorry, each character's own
    // line); SELECT the pause menu (settings, quit)
    {"move_forward", "Move forward", "left_up", "W", Play},
    {"move_back", "Move back", "left_down", "S", Play},
    {"move_left", "Move left", "left_left", "A", Play},
    {"move_right", "Move right", "left_right", "D", Play},
    {"walk", "Walk", "walk", "Left Ctrl", Play},
    {"run", "Run (hold)", "cross", "Left Shift", Play, 1},
    {"action", "Action, check, pick up", "circle", "E, Return", Play},
    {"attack", "Attack, fire", "circle", "Mouse Left", Play},
    {"ready", "Ready weapon (hold)", "r1", "Mouse Right", Play, 1},
    {"ready_forward", "Ready forward (hold)", "r2", "Q", Play, 1},
    {"reload", "Reload", "l1", "R", Play},
    {"adlib", "Ad-lib", "square", "Space", Play},
    {"map", "Map", "triangle", "M", Play},
    {"appeal_shift", "Call a partner (hold)", "l2", "F", Play, 1},
    {"appeal_go", "Appeal: Go!", "right_up", "1", Play},
    {"appeal_come", "Appeal: This way!", "right_down", "2", Play},
    {"appeal_help", "Appeal: Help me!", "right_left", "3", Play},
    {"appeal_thanks", "Appeal: Thanks, sorry", "right_right", "4", Play},
    {"pause", "Pause menu", "select", "Escape", Play},
    {"inventory", "Status screen", "start", "Tab", Play},
    {"dpad_up", "D-pad up", "up", "Up", Play},
    {"dpad_down", "D-pad down", "down", "Down", Play},
    {"dpad_left", "D-pad left", "left", "Left", Play},
    {"dpad_right", "D-pad right", "right", "Right", Play},
    {"menu_up", "Up", "up", "Up, W", MenuMode},
    {"menu_down", "Down", "down", "Down, S", MenuMode},
    {"menu_left", "Left", "left", "Left, A", MenuMode},
    {"menu_right", "Right", "right", "Right, D", MenuMode},
    {"menu_confirm", "Confirm (circle)", "circle", "E, Return", MenuMode, 0, "E, Return, Mouse Right"},
    {"menu_back", "Back, close (cross)", "cross", "Escape, Left Shift, Backspace", MenuMode, 0,
     "Escape, Left Shift, Backspace, Mouse Right"},
    {"menu_triangle", "Info window, close map", "triangle", "Space, M", MenuMode},
    {"menu_square", "Square", "square", "F", MenuMode},
    {"menu_tab_previous", "Previous tab (L1)", "l1", "Q, PageUp", MenuMode},
    {"menu_tab_next", "Next tab (R1)", "r1", "R, PageDown", MenuMode},
    {"menu_l2", "L2 (collection pages)", "l2", "Z", MenuMode},
    {"menu_r2", "R2 (collection pages)", "r2", "C", MenuMode},
    {"menu_start", "Close inventory", "start", "Tab", MenuMode},
    {"menu_select", "Default settings", "select", "O", MenuMode},
    {"title_start", "Start, skip", "start", "Escape, Return, Space, E, Tab", Title},
    {"pause_up", "Up", "up", "Up, W", Pause},
    {"pause_down", "Down", "down", "Down, S", Pause},
    {"pause_left", "Left, less", "left", "Left, A", Pause},
    {"pause_right", "Right, more", "right", "Right, D", Pause},
    {"pause_confirm", "Choose", "circle", "E, Return", Pause, 0, "E, Return, Mouse Right"},
    {"pause_back", "Back", "cross", "Backspace, Left Shift", Pause, 0, "Backspace, Left Shift, Mouse Right"},
    {"pause_close", "Close pause menu", "select", "Escape", Pause},
    // Photo mode (src/photo.h): the game gets none of these (its pad is held still); photo mode reads the sticks and buttons they
    // press. The mouse looks around as well, and its wheel zooms
    {"photo_forward", "Camera forward", "left_up", "W", PhotoMode},
    {"photo_back", "Camera back", "left_down", "S", PhotoMode},
    {"photo_left", "Camera left", "left_left", "A", PhotoMode},
    {"photo_right", "Camera right", "left_right", "D", PhotoMode},
    {"photo_look_up", "Look up", "right_up", "Up", PhotoMode},
    {"photo_look_down", "Look down", "right_down", "Down", PhotoMode},
    {"photo_look_left", "Look left", "right_left", "Left", PhotoMode},
    {"photo_look_right", "Look right", "right_right", "Right", PhotoMode},
    {"photo_rise", "Camera up", "r1", "E", PhotoMode},
    {"photo_sink", "Camera down", "l1", "Q", PhotoMode},
    {"photo_zoom_in", "Zoom in", "up", "R", PhotoMode},
    {"photo_zoom_out", "Zoom out", "down", "F", PhotoMode},
    {"photo_take", "Take picture", "circle", "Return, Mouse Left", PhotoMode},
    {"photo_hide", "Hide text", "triangle", "H", PhotoMode},
    {"photo_leave", "Leave", "cross", "Escape, Backspace", PhotoMode},
};

constexpr uint32_t Start = 1u << 3, R1 = 1u << 11, Triangle = 1u << 12, Cross = 1u << 14;
// The status task's screen (statusKind) that is the map
constexpr uint32_t StatusKindMap = 2;

Layout g_layout = {};

uint32_t Word(uint32_t address) { return Pointer::Word(address); }

// Whether a task's function is among the game's active tasks
bool HasTask(uint32_t task)
{
    uint32_t count = std::min<uint32_t>(Word(g_layout.taskCount), 8);
    for (uint32_t n = 0; n < count; n++)
    {
        if (Word(g_layout.taskList + 4 * n) == task)
        {
            return true;
        }
    }
    return false;
}

// A menu the pointer can point at was up at the last vertical blank (the game's side finds them; the modes are asked on the
// presenter's thread)
std::atomic<bool> g_pointerMenu{false};

// The status task's screen (statusKind): 1 the status screen, 2 the map, 4 SELECT's pause menu
constexpr uint32_t StatusKindPause = 4;

// What the game is doing, from its memory alone: the game's loop is play, unless the status task (the status screen, the map,
// the pause) or a menu of its own is over it, or it plays a scene; without it, a cutscene or the title's PRESS START and its
// attract movies (or the executable's loop alone: the boot's movies, loading) are the title's, and the rest are menus
int CurrentMode()
{
    if (HasTask(g_layout.gameTask))
    {
        if (HasTask(g_layout.statusTask))
        {
            return (Word(g_layout.statusKind) & 0xFF) == StatusKindPause ? Pause : MenuMode;
        }
        // a scene the game plays itself in its play loop (File 1's opening credits) is the title's: Escape skips it
        bool scene = HasTask(g_layout.cutsceneTask) ||
                     (g_layout.playState != 0 && *Ps2::EeMemory(g_layout.playState) == g_layout.openingState);
        if (scene)
        {
            return Title;
        }
        if (g_pointerMenu)
        {
            return MenuMode;
        }
        // Play, or photo mode over it: its own keys then, and none of play's
        return Photo::Active() ? PhotoMode : Play;
    }
    if (HasTask(g_layout.cutsceneTask))
    {
        return Title;
    }
    if (g_pointerMenu)
    {
        return MenuMode;
    }
    if (Menus::AtPressStart())
    {
        return Title;
    }
    bool executableAlone = Word(g_layout.taskCount) == 1 && HasTask(g_layout.baseTask);
    return executableAlone && !Menus::TitleRunning() && !Menus::NetworkRunning() ? Title : MenuMode;
}

// (photo mode is no menu: the mouse looks around and its buttons are photo mode's keys, as in play)
int MenuUp()
{
    const int mode = CurrentMode();
    return mode != Play && mode != PhotoMode;
}
}

bool InPlay() { return CurrentMode() == Play; }

bool InPhotoMode() { return CurrentMode() == PhotoMode; }

bool InMenu()
{
    const int mode = CurrentMode();
    return mode == MenuMode || mode == Pause;
}

namespace
{

bool SceneNow()
{
    // (a cutscene takes the game's own task's place in the list; File 1's opening credits are the game's state 14 with its task up)
    return HasTask(g_layout.cutsceneTask) ||
           (HasTask(g_layout.gameTask) && g_layout.playState != 0 && *Ps2::EeMemory(g_layout.playState) == g_layout.openingState);
}

// While the weapon is readied in play (R1, the mouse's right button) the mouse aims, as in the PC releases of Resident Evil 4
// and 5: across it turns toward the targets, up and down it aims high and low (the left stick's, as the game aims)
int MouseStick(uint32_t pressed) { return CurrentMode() == Play && (pressed & R1) != 0 ? 1 : 0; }

// The title's OPTIONS' state, 0 when it isn't up
uint32_t OptionsState()
{
    if (g_layout.optionsState == 0 || HasTask(g_layout.gameTask) || !Menus::TitleRunning())
    {
        return 0;
    }
    uint32_t state = GuestMemory::Pointer(Word(g_layout.optionsState));
    return state != 0 && state < 0x1FFFFF0 ? state : 0;
}

// The options' CONTROLLER SETTINGS (the list's first row) shows the PS2 pad; while the keyboard and mouse were used last it's
// the PC menus' Controls instead: the game's screen is left at once (CROSS) and the PC options open over the list
constexpr uint8_t OptionsScreen = 5;

void ControllerSettings()
{
    static int leaving = 0; // vertical blanks since CROSS was pressed to leave the game's screen (0: not leaving)
    uint32_t state = OptionsState();
    bool inScreen = state != 0 && *Ps2::EeMemory(state + 1) == OptionsScreen && Pointer::Half(state + 4) == 0;
    if (leaving == 0)
    {
        if (inScreen && ps2_prompt_style() == 0)
        {
            ps2_press_buttons(Cross, 0.05);
            leaving = 1;
        }
        return;
    }
    if (!inScreen)
    {
        leaving = 0;
        ps2_open_settings();
        return;
    }
    if (++leaving % 45 == 0) // the press came during the screen's own transition: again
    {
        ps2_press_buttons(Cross, 0.05);
    }
}

// Game side, each vertical blank: the menus' tap spacing, the options' controller screen, and the pointer
void Vblank()
{
    Comfort::Vblank();
    // Each change of mode logged with what decided it (the task list), to find screens taken for the wrong mode
    static int lastMode = -1;
    int mode = CurrentMode();
    if (mode != lastMode)
    {
        uint32_t count = std::min<uint32_t>(Word(g_layout.taskCount), 8);
        Ps2::Log("controls: %s (tasks %u: %08x %08x %08x)", Modes[mode], count, count > 0 ? Word(g_layout.taskList) : 0,
                 count > 1 ? Word(g_layout.taskList + 4) : 0, count > 2 ? Word(g_layout.taskList + 8) : 0);
        lastMode = mode;
    }
    static bool spaced = false;
    bool menu = mode != Play && mode != PhotoMode;
    if (menu != spaced)
    {
        // The game's menus ignore presses that come within 6 game frames of a move: taps closer than 7 wait their turn
        ps2_set_tap_spacing(menu ? 7 : 0);
        spaced = menu;
    }
    // In the title, the movies and the scenes a click is START (it skips them, and starts from PRESS START), as Return is
    float x, y;
    while (mode == Title && ps2_take_click(&x, &y))
    {
        ps2_press_buttons(Start, 0.05);
    }
    // The map closes with CROSS ("Cancel"), and the triangle that opens it (M) closes it too, as the Controls row "Info window, close map" says
    static bool triangleBefore = false;
    const bool triangle = (static_cast<uint32_t>(ps2_read_pad()) & Triangle) != 0;
    if (triangle && !triangleBefore && HasTask(g_layout.gameTask) && HasTask(g_layout.statusTask) && (Word(g_layout.statusKind) & 0xFF) == StatusKindMap)
    {
        ps2_press_buttons(Cross, 0.05);
    }
    triangleBefore = triangle;
    int count = 0;
    const Pointer::Finder* finders = Menus::Finders(count);
    // The native settings screen takes the mouse itself: the pointer's finders leave its clicks alone
    g_pointerMenu = NativeSettings::Open() || NativeOnline::Open() || Pointer::Vblank(finders, count);
    Narrator::Update();
}
}

const Layout File2 = {.taskCount = 0x24ad3c,
                      .taskList = 0x2aa890,
                      .gameTask = 0x344cb0,
                      .cutsceneTask = 0x344c10,
                      .baseTask = 0x1b3fa0,
                      .statusTask = 0x6c8fa0,
                      .statusKind = 0x767254,
                      .optionsState = 0x24b08c};

// File 1's (found by memory diffs: the game's and the status screen's tasks, the status task's screen byte)
const Layout File1 = {.taskCount = 0x23bb30,
                      .taskList = 0x29b0d0,
                      .gameTask = 0x341b80,
                      .cutsceneTask = 0x341af0,
                      .playState = 0x48bf60,
                      .openingState = 14,
                      .baseTask = 0x1b3400,
                      .statusTask = 0x6b9450,
                      .statusKind = 0x720be4,
                      .optionsState = 0x23be40};

bool InCutscene() { return SceneNow(); }

bool GameTaskUp() { return HasTask(g_layout.gameTask); }

int StatusScreen() { return HasTask(g_layout.gameTask) && HasTask(g_layout.statusTask) ? static_cast<int>(Word(g_layout.statusKind) & 0xFF) : 0; }

void Apply(Ps2GameInfo& game, const Layout& layout)
{
    g_layout = layout;
    const bool file2 = &layout == &File2;
    Menus::Use(file2 ? Menus::Disc::File2 : Menus::Disc::File1);
    TextMap::Use(file2 ? TextMap::File2 : TextMap::File1);
    game.ownPause = 1;
    game.controls = Controls;
    game.controlCount = static_cast<int>(sizeof(Controls) / sizeof(Controls[0]));
    game.modes = Modes;
    game.modeCount = static_cast<int>(sizeof(Modes) / sizeof(Modes[0]));
    game.mode = CurrentMode;
    game.menu = MenuUp;
    game.mouseStick = MouseStick;
    game.vblank = Vblank;
}
}
