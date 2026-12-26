// Port 0's controller from the host: the keyboard and mouse (the PC controls, rebindable in bindings.txt), the first gamepad
// SDL finds, and the presses asked for with --press. Read on the presenter's thread, given to the pad server (iop/padman.cpp).
//
// The keyboard and mouse defaults are the Crash Twinsanity native port's: W A S D move (the left stick, a diagonal its corner,
// both axes full), Space jumps (cross), the mouse's left button or J spins (square), Left Shift or K crouches and slides
// (circle), Tab or I is triangle, Z and C the left and right shoulders, Return pauses (start), Left Ctrl toggles walking (the
// stick at half), and Q and E turn the right stick. The arrows are the d-pad (WoC's menus read it). Escape opens the PC menus
// (ui/), as a gamepad's Back button does unless it's set to be Select. Every key can be changed in the PC menus' Controls or in
// the settings folder's bindings.txt, which is written with the defaults the first time; a key of the PC menus' is only theirs.
//
// While the PC menus are up the game is paused and gets nothing; what was held as they closed counts again only once it's let
// go (the Return that chose Resume doesn't pause the game).
//
// While the game takes typed text (its typing hook says so: WoC's name entry), the keyboard types instead: the characters, and
// Backspace and Return, go to the game (ps2_take_typed) and none of them presses a button.
#include "runtime.h"

#include "padmap.h"
#include "ps2/runtime.h"
#include "hold_toggle.h"
#include "ui/menus.h"
#include "ui/menusinternal.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <fstream>
#include <mutex>
#include <sstream>
#include <tuple>

namespace Ps2
{
extern const Ps2GameInfo* g_game;

namespace
{
enum Button : u32
{
    Select = 1 << 0,
    L3 = 1 << 1,
    R3 = 1 << 2,
    Start = 1 << 3,
    Up = 1 << 4,
    Right = 1 << 5,
    Down = 1 << 6,
    Left = 1 << 7,
    L2 = 1 << 8,
    R2 = 1 << 9,
    L1 = 1 << 10,
    R1 = 1 << 11,
    Triangle = 1 << 12,
    Circle = 1 << 13,
    Cross = 1 << 14,
    Square = 1 << 15,
};

const struct
{
    const char* name;
    u32 bit;
} g_names[] = {{"select", Select}, {"l3", L3},       {"r3", R3},         {"start", Start},   {"up", Up},
               {"right", Right},   {"down", Down},   {"left", Left},     {"l2", L2},         {"r2", R2},
               {"l1", L1},         {"r1", R1},       {"triangle", Triangle}, {"circle", Circle}, {"cross", Cross},
               {"square", Square}};

// A bound key: a scancode, or a mouse button
constexpr int MouseBase = 10000;
constexpr int MouseLeft = MouseBase + SDL_BUTTON_LEFT;
constexpr int MouseMiddle = MouseBase + SDL_BUTTON_MIDDLE;
constexpr int MouseRight = MouseBase + SDL_BUTTON_RIGHT;
constexpr int MouseX1 = MouseBase + SDL_BUTTON_X1;
constexpr int MouseX2 = MouseBase + SDL_BUTTON_X2;

// The actions: a PS2 button, a stick's direction (stick 0 left, 1 right; axis 0 x, 1 y; sign), walking (-2) or the PC menus
// (-3); the PC menus' Controls table names each and shows the gamepad's control for it. A game's own control has its mode
// (an index into Ps2GameInfo::modes); the runtime's have none (-1: every mode)
struct Action
{
    const char* name;
    u32 button;
    int stick;
    int axis;
    int sign;
    std::vector<int> defaults;
    std::vector<int> keys;
    const char* label;
    Ui::PadControl pad;
    int mode = -1;
    const char* retired = nullptr; // the keys it had by default before (Ps2GameControl::retired)
};

int KeyFromName(std::string name);

bool GameControls() { return g_game != nullptr && g_game->controls != nullptr && g_game->controlCount > 0; }

// A "port" control (Ps2GameControl::press): an Action's stick then, its presses counted for ps2_take_control_presses
constexpr int PortControl = -4;
std::map<std::string, int> g_portPresses;    // by the control's name, under g_typedLock
std::map<std::string, bool> g_portHeld;      // last update's (the presenter's thread)

// What each of the gamepad's targets (padmap.h: the PS2's buttons, then the D-pad) presses
constexpr u32 g_padTargetBits[PadMap::DpadRight + 1] = {Cross, Circle, Square, Triangle, L1, R1, L2, R2, L3, R3, Start, Select,
                                                       Up, Down, Left, Right};

// The controls the gamepad's are put on: the connected controller's own (controllers/<its id>.txt in the settings folder), else the
// shared set bindings.txt's pad_ lines hold, which every controller without a file of its own starts from and which is edited
// while none is connected
PadMap::Bindings g_padShared;
PadMap::Bindings g_padBindings;

// The gamepad's control for a gamepad control, as the Controls table shows it (the prompts' pictures follow it)
Ui::PadControl ControlOfSource(int index)
{
    using P = Ui::PadControl;
    const PadMap::Source& s = PadMap::SourceAt(index);
    switch (s.kind)
    {
    case PadMap::Kind::None: return P::None;
    case PadMap::Kind::Trigger: return s.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? P::LeftTrigger : P::RightTrigger;
    case PadMap::Kind::StickDirection:
    {
        static const P Directions[2][4] = {{P::LeftStickUp, P::LeftStickDown, P::LeftStickLeft, P::LeftStickRight},
                                           {P::RightStickUp, P::RightStickDown, P::RightStickLeft, P::RightStickRight}};
        const bool left = s.axis == SDL_GAMEPAD_AXIS_LEFTX || s.axis == SDL_GAMEPAD_AXIS_LEFTY;
        const bool vertical = s.axis == SDL_GAMEPAD_AXIS_LEFTY || s.axis == SDL_GAMEPAD_AXIS_RIGHTY;
        return Directions[left ? 0 : 1][(vertical ? 0 : 2) + (s.sign < 0 ? 0 : 1)];
    }
    case PadMap::Kind::Button: break;
    }
    switch (s.button)
    {
    case SDL_GAMEPAD_BUTTON_SOUTH: return P::South;
    case SDL_GAMEPAD_BUTTON_EAST: return P::East;
    case SDL_GAMEPAD_BUTTON_WEST: return P::West;
    case SDL_GAMEPAD_BUTTON_NORTH: return P::North;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return P::LeftShoulder;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return P::RightShoulder;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return P::LeftStick;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return P::RightStick;
    case SDL_GAMEPAD_BUTTON_START: return P::Start;
    case SDL_GAMEPAD_BUTTON_BACK: return P::BackAsSelect;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return P::DpadUp;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return P::DpadDown;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return P::DpadLeft;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return P::DpadRight;
    case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1: return P::PaddleRight1;
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE1: return P::PaddleLeft1;
    case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2: return P::PaddleRight2;
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE2: return P::PaddleLeft2;
    default: return P::None;
    }
}

// The gamepad's control for a PS2 button (the first of several): where it's put
Ui::PadControl PadFor(u32 buttons)
{
    for (int t = 0; t <= PadMap::DpadRight; t++)
    {
        if (buttons & g_padTargetBits[t])
        {
            return ControlOfSource(g_padBindings.source[static_cast<size_t>(t)]);
        }
    }
    return Ui::PadControl::None;
}

// A game's control as an action: what it presses (a stick's direction, walking or buttons) and its default keys
Action GameAction(const Ps2GameControl& control)
{
    using P = Ui::PadControl;
    Action a{control.name, 0, -1, 0, 0, {}, {}, control.label, P::None, control.mode, control.retired};
    const struct
    {
        const char* name;
        int stick;
        int axis;
        int sign;
        P pad;
    } sticks[] = {{"left_up", 0, 1, -1, P::LeftStickUp},     {"left_down", 0, 1, 1, P::LeftStickDown},
                  {"left_left", 0, 0, -1, P::LeftStickLeft}, {"left_right", 0, 0, 1, P::LeftStickRight},
                  {"right_up", 1, 1, -1, P::RightStickUp},   {"right_down", 1, 1, 1, P::RightStickDown},
                  {"right_left", 1, 0, -1, P::RightStickLeft}, {"right_right", 1, 0, 1, P::RightStickRight}};
    std::string press = control.press;
    bool found = false;
    for (const auto& stick : sticks)
    {
        if (press == stick.name)
        {
            a.stick = stick.stick;
            a.axis = stick.axis;
            a.sign = stick.sign;
            a.pad = stick.pad;
            found = true;
        }
    }
    if (press == "walk")
    {
        a.stick = -2;
    }
    else if (press == "port")
    {
        a.stick = PortControl;
    }
    else if (!found)
    {
        a.button = ButtonsFromNames(press);
        a.pad = PadFor(a.button);
    }
    std::stringstream keys(control.keys != nullptr ? control.keys : "");
    std::string key;
    while (std::getline(keys, key, ','))
    {
        int k = KeyFromName(key);
        if (k >= 0)
        {
            a.defaults.push_back(k);
        }
        else if (key.find_first_not_of(" \t") != std::string::npos)
        {
            Log("the game's control %s: no key \"%s\"", control.name, key.c_str());
        }
    }
    return a;
}

// The PC menus' key: the runtime's own action, in every mode
Action MenuAction() { return {"menu", 0, -3, 0, 0, {SDL_SCANCODE_ESCAPE}, {}, "PC menu", Ui::PadControl::BackAsMenu}; }

std::vector<Action> MakeActions()
{
    if (GameControls())
    {
        // A game with its own pause menu has no menu key of the runtime's: Escape is the game's to bind, in each mode
        std::vector<Action> actions;
        if (g_game->ownPause == 0)
        {
            actions.push_back(MenuAction());
        }
        for (int n = 0; n < g_game->controlCount; n++)
        {
            actions.push_back(GameAction(g_game->controls[n]));
        }
        return actions;
    }
    using P = Ui::PadControl;
    return {
        {"move_forward", 0, 0, 1, -1, {SDL_SCANCODE_W}, {}, "Move forward", P::LeftStickUp},
        {"move_back", 0, 0, 1, 1, {SDL_SCANCODE_S}, {}, "Move back", P::LeftStickDown},
        {"move_left", 0, 0, 0, -1, {SDL_SCANCODE_A}, {}, "Move left", P::LeftStickLeft},
        {"move_right", 0, 0, 0, 1, {SDL_SCANCODE_D}, {}, "Move right", P::LeftStickRight},
        {"camera_up", 0, 1, 1, -1, {}, {}, "Camera up", P::RightStickUp},
        {"camera_down", 0, 1, 1, 1, {}, {}, "Camera down", P::RightStickDown},
        {"camera_left", 0, 1, 0, -1, {SDL_SCANCODE_Q}, {}, "Camera left", P::RightStickLeft},
        {"camera_right", 0, 1, 0, 1, {SDL_SCANCODE_E}, {}, "Camera right", P::RightStickRight},
        {"cross", Cross, -1, 0, 0, {SDL_SCANCODE_SPACE}, {}, "Cross", P::South},
        {"square", Square, -1, 0, 0, {MouseLeft, SDL_SCANCODE_J}, {}, "Square", P::West},
        {"circle", Circle, -1, 0, 0, {SDL_SCANCODE_LSHIFT, SDL_SCANCODE_K}, {}, "Circle", P::East},
        {"triangle", Triangle, -1, 0, 0, {SDL_SCANCODE_TAB, SDL_SCANCODE_I}, {}, "Triangle", P::North},
        {"l1", L1, -1, 0, 0, {SDL_SCANCODE_Z}, {}, "L1", P::LeftShoulder},
        {"r1", R1, -1, 0, 0, {SDL_SCANCODE_C}, {}, "R1", P::RightShoulder},
        {"l2", L2, -1, 0, 0, {SDL_SCANCODE_1}, {}, "L2", P::LeftTrigger},
        {"r2", R2, -1, 0, 0, {SDL_SCANCODE_3}, {}, "R2", P::RightTrigger},
        {"start", Start, -1, 0, 0, {SDL_SCANCODE_RETURN}, {}, "Start (the game's pause)", P::Start},
        {"select", Select, -1, 0, 0, {SDL_SCANCODE_BACKSPACE}, {}, "Select", P::BackAsSelect},
        {"l3", L3, -1, 0, 0, {}, {}, "L3", P::LeftStick},
        {"r3", R3, -1, 0, 0, {MouseMiddle}, {}, "R3", P::RightStick},
        {"up", Up, -1, 0, 0, {SDL_SCANCODE_UP}, {}, "D-pad up", P::DpadUp},
        {"down", Down, -1, 0, 0, {SDL_SCANCODE_DOWN}, {}, "D-pad down", P::DpadDown},
        {"left", Left, -1, 0, 0, {SDL_SCANCODE_LEFT}, {}, "D-pad left", P::DpadLeft},
        {"right", Right, -1, 0, 0, {SDL_SCANCODE_RIGHT}, {}, "D-pad right", P::DpadRight},
        {"walk", 0, -2, 0, 0, {SDL_SCANCODE_LCTRL}, {}, "Walk", P::None},
        MenuAction(),
    };
}

std::vector<Action> g_actions = MakeActions();
SDL_Gamepad* g_gamepad = nullptr;
// What was held as the PC menus closed (or a shortcut was pressed), not counted until it's let go: keys, mouse buttons, the
// gamepad's buttons (bits by SDL's numbers; 30 and 31 the triggers)
std::vector<bool> g_ignoredKeys(SDL_SCANCODE_COUNT, false);
SDL_MouseButtonFlags g_ignoredMouse = 0;
uint64_t g_ignoredPad = 0; // a bit for each of the gamepad's controls (padmap.h's sources)
bool g_ignoreAll = false;
// A game's own screen has the pad (ps2_capture_pad): the game gets a still pad, and the buttons held are kept for the screen to read
std::atomic<bool> g_capturePad{false};
std::atomic<u32> g_capturedHeld{0};
// The sticks as the player pushes them (ps2_read_sticks): the four bytes the pad would be given (right x, right y, left x, left y;
// 0x80 at rest), packed lowest byte first
std::atomic<u32> g_playerSticks{0x80808080u};
// The device the player used last (the prompts follow it): the keyboard and mouse, or the gamepad
std::atomic<bool> g_lastKeyboard{true};
SDL_MouseButtonFlags g_mouse = 0;
bool g_walking = false;
bool g_walkHeld = false;
bool g_typing = false;
bool g_menu = false;
// The picture's place in the window's render coordinates (the presenter's), the mouse over it, and its clicks
SDL_FRect g_picture = {0, 0, 0, 0};
float g_mouseX = -1, g_mouseY = -1;
bool g_mouseMoved = false;
std::vector<std::pair<float, float>> g_clicks;
// The other mouse buttons' clicks and the wheel's turns while the game says a menu is up (ps2_take_mouse_event)
struct MouseEvent
{
    int kind;
    float x, y;
};
std::vector<MouseEvent> g_mouseEvents;
// The keys pressed (SDL scancodes) while the game says a menu is up (ps2_take_key)
std::vector<int> g_keyPresses;
// Whether any of the player's buttons (or the left stick) was held at the last update, and the prompt over the picture
std::atomic<bool> g_anyHeld{false};
std::string g_prompt;
std::mutex g_typedLock;
std::string g_typed;
// Buttons the game's side pressed itself (ps2_press_buttons): asked for, then held until a time
u32 g_synthAsked = 0;
double g_synthFor = 0;
u32 g_synthButtons = 0;
double g_synthUntil = 0;

std::string KeyName(int key)
{
    switch (key)
    {
    case MouseLeft: return "Mouse Left";
    case MouseMiddle: return "Mouse Middle";
    case MouseRight: return "Mouse Right";
    case MouseX1: return "Mouse 4";
    case MouseX2: return "Mouse 5";
    default: return SDL_GetScancodeName(static_cast<SDL_Scancode>(key));
    }
}

int KeyFromName(std::string name)
{
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back())))
    {
        name.pop_back();
    }
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.front())))
    {
        name.erase(0, 1);
    }
    if (name.empty())
    {
        return -1;
    }
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return std::tolower(c); });
    if (lower == "mouse left")
    {
        return MouseLeft;
    }
    if (lower == "mouse middle")
    {
        return MouseMiddle;
    }
    if (lower == "mouse right")
    {
        return MouseRight;
    }
    if (lower == "mouse 4")
    {
        return MouseX1;
    }
    if (lower == "mouse 5")
    {
        return MouseX2;
    }
    SDL_Scancode code = SDL_GetScancodeFromName(name.c_str());
    return code == SDL_SCANCODE_UNKNOWN ? -1 : static_cast<int>(code);
}

std::string BindingsPath() { return g_options.settingsDir + "/bindings.txt"; }

void WriteBindings()
{
    std::ofstream out(BindingsPath());
    out << "# The keyboard and mouse controls: an action, then its keys (as SDL names them: Space, Left Shift, J, Up) or\n"
           "# mouse buttons (Mouse Left, Mouse Middle, Mouse Right, Mouse 4, Mouse 5), separated by commas. menu opens the PC\n"
           "# menus. The PC menus' Controls change them too. Delete this file for the defaults.\n";
    int mode = -1;
    for (const Action& a : g_actions)
    {
        if (a.mode != mode && a.mode >= 0 && a.mode < g_game->modeCount)
        {
            out << "# " << g_game->modes[a.mode] << "\n";
        }
        mode = a.mode;
        out << a.name << " =";
        for (size_t n = 0; n < a.keys.size(); n++)
        {
            out << (n == 0 ? " " : ", ") << KeyName(a.keys[n]);
        }
        out << "\n";
    }
    out << "# The controller (the shared set: a controller with its own file in controllers/ uses that). Each of the PS2 controller's controls,\n"
           "# its buttons, the D-pad and the sticks' directions, is put on one of the gamepad's: South, East, West, North, Left Shoulder,\n"
           "# Right Shoulder, Left Trigger, Right Trigger, Left Stick, Right Stick, Start, Back, Dpad Up/Down/Left/Right, Right\n"
           "# Paddle 1, Left Paddle 1, Right Paddle 2, Left Paddle 2, Left Stick Up/Down/Left/Right, Right Stick Up/Down/Left/Right, None\n";
    PadMap::Write(g_padShared, out);
}

// Whether keys are exactly the ones a list of names (bindings.txt's) says
bool KeysAre(const std::vector<int>& keys, const char* list)
{
    std::vector<int> listed;
    std::stringstream names(list);
    std::string name;
    while (std::getline(names, name, ','))
    {
        listed.push_back(KeyFromName(name));
    }
    return keys == listed;
}

void LoadBindings()
{
    for (Action& a : g_actions)
    {
        a.keys = a.defaults;
    }
    g_padShared.Reset();
    g_padBindings.Reset();
    std::error_code ec;
    std::filesystem::create_directories(g_options.settingsDir, ec);
    std::ifstream in(BindingsPath());
    if (!in)
    {
        WriteBindings();
        return;
    }
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos)
        {
            continue;
        }
        std::string name = line.substr(0, eq);
        name.erase(std::remove_if(name.begin(), name.end(), [](unsigned char c) { return std::isspace(c); }), name.end());
        std::string problem;
        if (PadMap::ParseLine(g_padShared, name, line.substr(eq + 1), &problem))
        {
            if (!problem.empty())
            {
                Log("bindings.txt: %s", problem.c_str());
            }
            continue;
        }
        for (Action& a : g_actions)
        {
            if (name != a.name)
            {
                continue;
            }
            a.keys.clear();
            std::stringstream keys(line.substr(eq + 1));
            std::string key;
            while (std::getline(keys, key, ','))
            {
                int k = KeyFromName(key);
                if (k >= 0)
                {
                    a.keys.push_back(k);
                }
                else if (key.find_first_not_of(" \t") != std::string::npos)
                {
                    Log("bindings.txt: no key \"%s\" (%s)", key.c_str(), a.name);
                }
            }
        }
    }
    // A bindings.txt written before a default changed still holds the old one: an action still on exactly its old default moves
    // to the new one (a binding the player changed is left alone)
    for (Action& a : g_actions)
    {
        if (a.retired != nullptr && KeysAre(a.keys, a.retired))
        {
            a.keys = a.defaults;
        }
    }
    g_padBindings = g_padShared;
}

// The connected controller's own file of gamepad controls (the settings folder's controllers/)
std::string PadFilePath() { return g_options.settingsDir + "/controllers/" + PadMap::ControllerKey(g_gamepad) + ".txt"; }

// The gamepad's controls for the controller now connected: its own file when it has one, else the shared set
void UsePadProfile()
{
    g_padBindings = g_padShared;
    if (g_gamepad == nullptr)
    {
        return;
    }
    std::ifstream in(PadFilePath());
    std::string line;
    while (std::getline(in, line))
    {
        const size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos)
        {
            continue;
        }
        std::string name = line.substr(0, eq);
        name.erase(std::remove_if(name.begin(), name.end(), [](unsigned char c) { return std::isspace(c); }), name.end());
        std::string problem;
        if (PadMap::ParseLine(g_padBindings, name, line.substr(eq + 1), &problem) && !problem.empty())
        {
            Log("%s: %s", PadFilePath().c_str(), problem.c_str());
        }
    }
}

// What the Controls tab changed: kept in the connected controller's file, or in the shared set while none is connected
void SavePadBindings()
{
    if (g_gamepad == nullptr)
    {
        g_padShared = g_padBindings;
        WriteBindings();
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(g_options.settingsDir + "/controllers", ec);
    std::ofstream out(PadFilePath());
    const char* name = SDL_GetGamepadName(g_gamepad);
    out << "# The gamepad controls of " << (name != nullptr ? name : "this controller") << " (the Controls tab's Controller rows write this).\n"
           "# Each PS2 control is put on one of the gamepad's, as bindings.txt's pad_ lines name them. Delete this file and the\n"
           "# controller takes the shared set from bindings.txt.\n";
    PadMap::Write(g_padBindings, out);
    if (!out)
    {
        Log("can't write %s", PadFilePath().c_str());
    }
}

// A gamepad connected (or the one in use went): taken up with its own controls. A joystick SDL has no mapping for is given a generic
// one (padmap.h), after the settings folder's gamecontrollerdb.txt, when there is one, has been read
void OpenGamepad(SDL_JoystickID id)
{
    std::string why;
    if (!PadMap::PrepareJoystick(id, g_options.settingsDir + "/gamecontrollerdb.txt", &why))
    {
        Log("joystick %s isn't used: %s", SDL_GetJoystickNameForID(id) != nullptr ? SDL_GetJoystickNameForID(id) : "?", why.c_str());
        return;
    }
    g_gamepad = SDL_OpenGamepad(id);
    if (g_gamepad == nullptr)
    {
        Log("gamepad %u can't be opened: %s", id, SDL_GetError());
        return;
    }
    g_ignoredPad = 0;
    UsePadProfile();
    std::error_code ec;
    Log("gamepad: %s (%s, controls from %s)", SDL_GetGamepadName(g_gamepad), PadMap::ControllerKey(g_gamepad).c_str(),
        std::filesystem::exists(PadFilePath(), ec) ? PadFilePath().c_str() : "bindings.txt");
}

// Keys and mouse buttons pressed since the last update, by their events: one pressed and let go between two updates is no
// longer down by SDL's state, and still counts as held for this update (the pad server then shows it to the game for whole
// frames: iop/padman.cpp)
std::vector<bool> g_keyEdge(SDL_SCANCODE_COUNT, false);
SDL_MouseButtonFlags g_mouseEdge = 0;

// The keys and mouse buttons --key holds now (bindings.txt's names), as the keyboard's state and mouse buttons
std::vector<bool> g_scriptedKeys(SDL_SCANCODE_COUNT, false);
SDL_MouseButtonFlags g_scriptedMouse = 0;

// --control's keys: held until a game time
struct LiveKey
{
    double until;
    std::vector<std::string> keys;
    bool applied = false; // an update has held it (a hold shorter than the updates' spacing still counts once)
};
std::mutex g_liveLock;
std::vector<LiveKey> g_liveKeys;
std::atomic<double> g_liveNow{0};
SDL_FPoint g_liveMouse = {0, 0}; // where --control's mouse is (window coordinates)

void ScriptedKeys(double t)
{
    std::fill(g_scriptedKeys.begin(), g_scriptedKeys.end(), false);
    g_scriptedMouse = 0;
    g_liveNow = t;
    {
        std::lock_guard<std::mutex> lock(g_liveLock);
        for (size_t i = 0; i < g_liveKeys.size();)
        {
            if (t >= g_liveKeys[i].until && g_liveKeys[i].applied)
            {
                g_liveKeys.erase(g_liveKeys.begin() + static_cast<long>(i));
                continue;
            }
            for (const std::string& name : g_liveKeys[i].keys)
            {
                int key = KeyFromName(name);
                if (key >= MouseBase)
                {
                    g_scriptedMouse |= SDL_BUTTON_MASK(key - MouseBase);
                }
                else if (key > SDL_SCANCODE_UNKNOWN && key < SDL_SCANCODE_COUNT)
                {
                    g_scriptedKeys[static_cast<size_t>(key)] = true;
                }
                g_lastKeyboard = true;
            }
            g_liveKeys[i].applied = true;
            i++;
        }
    }
    for (const Options::KeyPress& k : g_options.keys)
    {
        if (t < k.at || t >= k.at + k.hold)
        {
            continue;
        }
        for (const std::string& name : k.keys)
        {
            int key = KeyFromName(name);
            if (key >= MouseBase)
            {
                g_scriptedMouse |= SDL_BUTTON_MASK(key - MouseBase);
            }
            else if (key > SDL_SCANCODE_UNKNOWN && key < SDL_SCANCODE_COUNT)
            {
                g_scriptedKeys[static_cast<size_t>(key)] = true;
            }
            else
            {
                Log("--key: no key \"%s\"", name.c_str());
            }
            g_lastKeyboard = true;
        }
    }
}

}

void InputLiveKeys(const std::vector<std::string>& names, double hold)
{
    {
        // A key pressed through the control pipe is a key press to a game's own screen as well (ps2_take_key)
        std::lock_guard<std::mutex> lock(g_typedLock);
        for (const std::string& name : names)
        {
            const SDL_Scancode code = SDL_GetScancodeFromName(name.c_str());
            if (code != SDL_SCANCODE_UNKNOWN && g_menu && g_keyPresses.size() < 32)
            {
                g_keyPresses.push_back(static_cast<int>(code));
            }
        }
    }
    std::lock_guard<std::mutex> lock(g_liveLock);
    g_liveKeys.push_back({g_liveNow.load() + hold, names});
}

namespace
{
// What a key does in a game's mode: the buttons and stick directions of its controls there
std::vector<std::tuple<u32, int, int, int>> Effect(int key, int mode)
{
    std::vector<std::tuple<u32, int, int, int>> out;
    for (const Action& a : g_actions)
    {
        if ((a.mode < 0 || a.mode == mode) && std::find(a.keys.begin(), a.keys.end(), key) != a.keys.end())
        {
            out.emplace_back(a.button, a.stick, a.axis, a.sign);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

// The game's mode changed: a key or mouse button held across it keeps meaning what it did until it's let go. One whose control
// is different in the new mode is ignored until it's released (Escape held as a status screen's back closes it, then would be
// START in play and open it again; a key held to skip a cutscene would act in play), one with the same control goes on (Shift
// held to run)
void IgnoreChangedHeld(int from, int to, const bool* keyboard)
{
    for (int k = 0; k < SDL_SCANCODE_COUNT; k++)
    {
        if ((keyboard[k] || g_scriptedKeys[static_cast<size_t>(k)]) && Effect(k, from) != Effect(k, to))
        {
            g_ignoredKeys[static_cast<size_t>(k)] = true;
        }
    }
    for (int b = SDL_BUTTON_LEFT; b <= SDL_BUTTON_X2; b++)
    {
        if (((g_mouse | g_scriptedMouse) & SDL_BUTTON_MASK(b)) && Effect(MouseBase + b, from) != Effect(MouseBase + b, to))
        {
            g_ignoredMouse |= SDL_BUTTON_MASK(b);
        }
    }
}

bool Held(int key, const bool* keyboard)
{
    if (key >= MouseBase)
    {
        return ((g_mouse | g_scriptedMouse | g_mouseEdge) & ~g_ignoredMouse & SDL_BUTTON_MASK(key - MouseBase)) != 0;
    }
    return key > SDL_SCANCODE_UNKNOWN && key < SDL_SCANCODE_COUNT &&
           (keyboard[key] || g_scriptedKeys[static_cast<size_t>(key)] || g_keyEdge[static_cast<size_t>(key)]) &&
           !g_ignoredKeys[static_cast<size_t>(key)];
}

bool MenuKey(int key);

// The Mac's keyboard as the game's USB keyboard (iop/usbkb.cpp): while the game takes typed text, the keys held (all but the
// arrows, which still press the pad's d-pad then, and the PC menus' key) in a HID boot report, SDL's scancodes being the
// usages; all keys up otherwise. A key held as typing starts is left out until it's let go (it pressed something of the pad's)
void UsbKeyboard(bool typing, const bool* keyboard)
{
    static std::array<bool, SDL_SCANCODE_COUNT> leftOut{};
    static bool wasTyping = false;
    u8 report[8] = {};
    int keys = 0;
    for (int k = SDL_SCANCODE_A; k < SDL_SCANCODE_COUNT && k <= SDL_SCANCODE_RGUI; k++)
    {
        const bool held = keyboard[k] || g_scriptedKeys[static_cast<size_t>(k)] || g_keyEdge[static_cast<size_t>(k)];
        if (typing && !wasTyping)
        {
            leftOut[static_cast<size_t>(k)] = held;
        }
        if (!held)
        {
            leftOut[static_cast<size_t>(k)] = false;
            continue;
        }
        if (!typing || leftOut[static_cast<size_t>(k)] || MenuKey(k) || k == SDL_SCANCODE_UP || k == SDL_SCANCODE_DOWN ||
            k == SDL_SCANCODE_LEFT || k == SDL_SCANCODE_RIGHT)
        {
            continue;
        }
        if (k >= SDL_SCANCODE_LCTRL)
        {
            report[0] |= static_cast<u8>(1 << (k - SDL_SCANCODE_LCTRL));
        }
        else if (keys < 6)
        {
            report[2 + keys++] = static_cast<u8>(k);
        }
        else
        {
            // More than six keys: the boot protocol's rollover error in every key's place
            std::memset(report + 2, 0x01, 6);
        }
    }
    wasTyping = typing;
    UsbKb::Report(report);
}

// A key of the PC menus' (theirs only: it presses nothing of the PS2's)
bool MenuKey(int key)
{
    for (const Action& a : g_actions)
    {
        if (a.stick == -3)
        {
            return std::find(a.keys.begin(), a.keys.end(), key) != a.keys.end();
        }
    }
    return false;
}

// What's let go of is counted again
void ForgetReleased(const bool* keyboard)
{
    for (size_t k = 0; k < g_ignoredKeys.size(); k++)
    {
        if (g_ignoredKeys[k] && !keyboard[k] && !g_scriptedKeys[k])
        {
            g_ignoredKeys[k] = false;
        }
    }
    g_ignoredMouse &= g_mouse | g_scriptedMouse;
    g_ignoredPad = g_gamepad != nullptr ? PadMap::ForgetReleased(g_gamepad, g_ignoredPad) : 0;
}

u8 Axis(Sint16 v) { return static_cast<u8>(std::clamp((static_cast<int>(v) + 32768) >> 8, 0, 255)); }

// A gamepad stick (SDL's axes) as the PS2 reads it. With Compensate game deadzone (for a game that says its dead zone,
// Ps2GameInfo::stickDeadzone) a push past the stick's own rest starts at the game's dead zone's edge and reaches full at full,
// along the push's direction, so the smallest push moves; at rest it stays centred
constexpr float StickRest = 0.12f; // a gamepad's stick at rest reads up to about this far off the middle
void CompensatedStick(Sint16 sx, Sint16 sy, u8* outX, u8* outY)
{
    float deadzone = g_game != nullptr ? g_game->stickDeadzone : 0;
    if (deadzone <= 0 || !Ui::ControlOptions().compensateDeadzone)
    {
        *outX = Axis(sx);
        *outY = Axis(sy);
        return;
    }
    float x = std::clamp(sx / 32767.0f, -1.0f, 1.0f), y = std::clamp(sy / 32767.0f, -1.0f, 1.0f);
    float push = std::min(1.0f, std::hypot(x, y));
    float k = 0;
    if (push > StickRest)
    {
        float wanted = deadzone + (1.0f - deadzone) * (push - StickRest) / (1.0f - StickRest);
        k = wanted / push;
    }
    *outX = static_cast<u8>(std::clamp(static_cast<int>(std::lround(128.0f + x * k * 127.5f)), 0, 255));
    *outY = static_cast<u8>(std::clamp(static_cast<int>(std::lround(128.0f + y * k * 127.5f)), 0, 255));
}

void Typed(const std::string& text)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    g_typed += text;
}
}

u32 ButtonsFromNames(const std::string& names)
{
    u32 bits = 0;
    size_t start = 0;
    while (start <= names.size())
    {
        size_t plus = names.find('+', start);
        std::string name = names.substr(start, plus == std::string::npos ? std::string::npos : plus - start);
        bool found = false;
        for (const auto& n : g_names)
        {
            if (name == n.name)
            {
                bits |= n.bit;
                found = true;
            }
        }
        if (!found)
        {
            Log("--press: no button \"%s\"", name.c_str());
        }
        if (plus == std::string::npos)
        {
            break;
        }
        start = plus + 1;
    }
    return bits;
}

void InputInit()
{
    // The game's own controls, now that the game is known
    g_actions = MakeActions();
    LoadBindings();
}

void InputPicture(float x, float y, float w, float h)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    g_picture = {x, y, w, h};
}

// --control's events: SDL events pushed as the window's own would be, so the whole event path is what runs
namespace
{
SDL_Event LiveMouseEvent(SDL_EventType type)
{
    SDL_Event e = {};
    e.type = type;
    e.motion.windowID = 0;
    e.motion.x = g_liveMouse.x;
    e.motion.y = g_liveMouse.y;
    return e;
}
}

void InputLiveButton(const std::string& name, bool down, bool up)
{
    int key = KeyFromName(name);
    if (key < 0)
    {
        Log("--control: no key \"%s\"", name.c_str());
        return;
    }
    for (int phase = 0; phase < 2; phase++)
    {
        if (!(phase == 0 ? down : up))
        {
            continue;
        }
        SDL_Event e = {};
        if (key >= MouseBase)
        {
            e = LiveMouseEvent(phase == 0 ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP);
            e.button.button = static_cast<Uint8>(key - MouseBase);
            e.button.down = phase == 0;
            e.button.x = g_liveMouse.x;
            e.button.y = g_liveMouse.y;
        }
        else
        {
            e.type = phase == 0 ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            e.key.scancode = static_cast<SDL_Scancode>(key);
            e.key.key = SDL_GetKeyFromScancode(e.key.scancode, SDL_KMOD_NONE, false);
            e.key.down = phase == 0;
        }
        SDL_PushEvent(&e);
    }
}

// The mouse moving a stick (Ps2GameInfo::mouseStick): its motion since the last update (the window's relative mode's, or
// --control's move) and the up and down it has been moved to while it does
static float g_mouseDx = 0, g_mouseDy = 0;
// The wheel's turns in play (not over a menu), kept for the game (ps2_take_mouse_wheel)
static float g_mouseWheel = 0;
static float g_mouseAim = 0;
static bool g_mouseCaptured = false;
// The mouse stick's up and down swapped (ps2_set_mouse_stick_invert)
static std::atomic<bool> g_mouseStickInvert{false};
// Full deflection across at this many pixels of motion in an update (a 60th of a second); up and down at this many in all
constexpr float MouseTurnPixels = 12.0f;
constexpr float MouseAimPixels = 120.0f;

// A motion of the mouse's as the game gets it: the PC menus' Mouse speed, and with Mouse acceleration a faster motion (more pixels
// in one of the mouse's reports) counting for more, from half below AccelPixels to twice at twice it
constexpr float AccelPixels = 6.0f;
float MouseScale(float dx, float dy)
{
    Ui::InputOptions o = Ui::ControlOptions();
    float k = o.mouseSpeed;
    if (o.mouseAcceleration)
    {
        k *= std::clamp(std::hypot(dx, dy) / AccelPixels, 0.5f, 2.0f);
    }
    return k;
}

void InputLiveMove(float dx, float dy)
{
    float k = MouseScale(dx, dy);
    std::lock_guard<std::mutex> lock(g_typedLock);
    g_mouseDx += dx * k;
    g_mouseDy += dy * k;
}

// --control's left stick: pushed this far (each axis -1 to 1, as the PS2 reads it, no dead zone of ours) until a game time
float g_liveStickX = 0, g_liveStickY = 0;
double g_liveStickUntil = -1;

// The game's own pushes of a stick (ps2_push_stick): each stick's push and the game time it lasts to; and whether the left
// mouse button is down (kept from its events: a press shorter than a poll still counts as down until its up is seen)
float g_pushStick[2][2] = {};
double g_pushUntil[2] = {-1, -1};
std::atomic<bool> g_leftHeld{false};

void InputLiveStick(float x, float y, double hold)
{
    std::lock_guard<std::mutex> lock(g_liveLock);
    g_liveStickX = std::clamp(x, -1.0f, 1.0f);
    g_liveStickY = std::clamp(y, -1.0f, 1.0f);
    g_liveStickUntil = g_liveNow + hold;
}

void InputLiveMouse(float x, float y)
{
    SDL_FRect picture;
    {
        std::lock_guard<std::mutex> lock(g_typedLock);
        picture = g_picture;
    }
    g_liveMouse = {picture.x + x * picture.w, picture.y + y * picture.h};
    SDL_Event e = LiveMouseEvent(SDL_EVENT_MOUSE_MOTION);
    SDL_PushEvent(&e);
}

void InputLiveWheel(float lines)
{
    SDL_Event e = LiveMouseEvent(SDL_EVENT_MOUSE_WHEEL);
    e.wheel.y = lines;
    e.wheel.mouse_x = g_liveMouse.x;
    e.wheel.mouse_y = g_liveMouse.y;
    SDL_PushEvent(&e);
}

void InputEvent(const SDL_Event& e)
{
    if ((e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) && e.button.button == SDL_BUTTON_LEFT)
    {
        g_leftHeld = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    }
    InputNoteDevice(e);
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode < SDL_SCANCODE_COUNT)
    {
        g_keyEdge[e.key.scancode] = true;
        if (g_menu)
        {
            std::lock_guard<std::mutex> lock(g_typedLock);
            if (g_keyPresses.size() < 32)
            {
                g_keyPresses.push_back(static_cast<int>(e.key.scancode));
            }
        }
    }
    else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
    {
        g_mouseEdge |= SDL_BUTTON_MASK(e.button.button);
    }
    if ((e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) && g_picture.w > 0)
    {
        float mx = e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.x : e.button.x;
        float my = e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.y : e.button.y;
        float x = (mx - g_picture.x) / g_picture.w, y = (my - g_picture.y) / g_picture.h;
        std::lock_guard<std::mutex> lock(g_typedLock);
        if (e.type == SDL_EVENT_MOUSE_MOTION)
        {
            g_mouseX = x;
            g_mouseY = y;
            g_mouseMoved = true;
            if (g_mouseCaptured)
            {
                float k = MouseScale(e.motion.xrel, e.motion.yrel);
                g_mouseDx += e.motion.xrel * k;
                g_mouseDy += e.motion.yrel * k;
            }
        }
        else if (g_menu && x >= 0 && x < 1 && y >= 0 && y < 1)
        {
            if (e.button.button == SDL_BUTTON_LEFT)
            {
                g_clicks.emplace_back(x, y);
            }
            else
            {
                g_mouseEvents.push_back({e.button.button, x, y});
            }
        }
    }
    else if (e.type == SDL_EVENT_MOUSE_WHEEL && g_menu && e.wheel.y != 0)
    {
        std::lock_guard<std::mutex> lock(g_typedLock);
        g_mouseEvents.push_back({e.wheel.y > 0 ? PS2_MOUSE_WHEEL_UP : PS2_MOUSE_WHEEL_DOWN, g_mouseX, g_mouseY});
    }
    else if (e.type == SDL_EVENT_MOUSE_WHEEL && e.wheel.y != 0)
    {
        std::lock_guard<std::mutex> lock(g_typedLock);
        g_mouseWheel += e.wheel.y;
    }
    if ((e.type == SDL_EVENT_GAMEPAD_ADDED || e.type == SDL_EVENT_JOYSTICK_ADDED) && g_gamepad == nullptr)
    {
        OpenGamepad(e.type == SDL_EVENT_GAMEPAD_ADDED ? e.gdevice.which : e.jdevice.which);
    }
    else if (e.type == SDL_EVENT_GAMEPAD_REMOVED && g_gamepad != nullptr &&
             SDL_GetGamepadID(g_gamepad) == e.gdevice.which)
    {
        SDL_CloseGamepad(g_gamepad);
        g_gamepad = nullptr;
        g_ignoredPad = 0;
        UsePadProfile();
        // Another one connected takes over
        int count = 0;
        SDL_JoystickID* others = SDL_GetGamepads(&count);
        if (others != nullptr && count > 0)
        {
            OpenGamepad(others[0]);
        }
        SDL_free(others);
    }
    else if (e.type == SDL_EVENT_TEXT_INPUT && g_typing)
    {
        Typed(e.text.text);
    }
    else if (e.type == SDL_EVENT_KEY_DOWN && g_typing)
    {
        if (e.key.scancode == SDL_SCANCODE_BACKSPACE)
        {
            Typed("\b");
        }
        else if (e.key.scancode == SDL_SCANCODE_RETURN || e.key.scancode == SDL_SCANCODE_KP_ENTER)
        {
            Typed("\r");
        }
    }
}

namespace
{
// The game's actuators on the gamepad (PadRumble): the DualShock 2's small motor (on or off) as the high-frequency rumble, its big
// one (0-255) as the low; off while the PC menus are up. SDL ends a rumble after its duration, so a running one is renewed: a
// game that stops, or hangs, leaves the gamepad still within RumbleMs
constexpr u32 RumbleMs = 1000;
constexpr u64 RumbleRenewMs = 500;

void Rumble(bool menus)
{
    bool small;
    u8 big;
    PadRumble(0, small, big);
    if (menus)
    {
        small = false;
        big = 0;
    }
    u32 want = (small ? 0x100u : 0u) | big;
    static u32 applied = 0;
    static u64 renewed = 0;
    static SDL_JoystickID on = 0;
    SDL_JoystickID pad = g_gamepad != nullptr ? SDL_GetGamepadID(g_gamepad) : 0;
    u64 now = SDL_GetTicks();
    bool changed = want != applied || on != pad;
    if (!changed && (want == 0 || now - renewed < RumbleRenewMs))
    {
        return;
    }
    if (changed)
    {
        PS2_LOG(LogInput, "input: rumble small %s, big %u%s", small ? "on" : "off", big, g_gamepad == nullptr ? " (no gamepad)" : "");
    }
    if (g_gamepad != nullptr &&
        !SDL_RumbleGamepad(g_gamepad, static_cast<Uint16>(big * 257), small ? 0xFFFF : 0, want != 0 ? RumbleMs : 0) &&
        Once("gamepad rumble"))
    {
        Log("gamepad: %s can't rumble: %s", SDL_GetGamepadName(g_gamepad), SDL_GetError());
    }
    applied = want;
    renewed = now;
    on = pad;
}
}

// The controls the game has asked to toggle one by one (ps2_set_control_toggle), by name
std::mutex g_toggleLock;
std::set<std::string> g_toggleNames;

// Hold to toggle: the buttons of the mode's controls the game marks as holds (Ps2GameControl::hold) latch on at a press and off at
// the next, from the keys, the mouse or a gamepad alike: all of them with the PC menus' Hold to toggle on, otherwise the ones the game
// asked for by name. The latch itself is src/hold_toggle.h's
u32 HoldsToggled(u32 pressed, int mode, bool menus)
{
    static HoldLatch latch;
    if (!GameControls())
    {
        return pressed;
    }
    const bool all = Ui::ControlOptions().holdToToggle;
    u32 toggled = 0;
    {
        std::lock_guard<std::mutex> lock(g_toggleLock);
        for (int i = 0; i < g_game->controlCount; i++)
        {
            const Ps2GameControl& c = g_game->controls[i];
            if (c.hold != 0 && c.mode == mode && (all || g_toggleNames.count(c.name) != 0))
            {
                toggled |= ButtonsFromNames(c.press);
            }
        }
    }
    return latch.Apply(pressed, toggled, mode, menus);
}

void InputUpdate(double t, SDL_Window* window)
{
    u32 pressed = 0;
    float sticks[2][2] = {};
    for (const Options::Press& p : g_options.presses)
    {
        if (t >= p.at && t < p.at + p.hold)
        {
            pressed |= p.buttons;
        }
    }
    {
        std::lock_guard<std::mutex> lock(g_typedLock);
        if (g_synthAsked != 0)
        {
            g_synthButtons = g_synthAsked;
            g_synthUntil = t + g_synthFor;
            g_synthAsked = 0;
        }
    }
    if (t < g_synthUntil)
    {
        pressed |= g_synthButtons;
    }
    ScriptedKeys(t);
    TestPadUpdate(t, window == nullptr);
    static size_t clickNext = 0;
    while (clickNext < g_options.clicks.size() && t >= g_options.clicks[clickNext].at)
    {
        const Options::Click& click = g_options.clicks[clickNext++];
        std::lock_guard<std::mutex> lock(g_typedLock);
        g_mouseX = click.x;
        g_mouseY = click.y;
        g_mouseMoved = true;
        g_clicks.emplace_back(click.x, click.y);
    }
    static size_t typedNext = 0;
    while (typedNext < g_options.typed.size() && t >= g_options.typed[typedNext].first)
    {
        Typed(g_options.typed[typedNext++].second);
    }
    // The game taking typed text: the keyboard types (SDL's text input on while it does)
    bool typing = g_game != nullptr && g_game->typing != nullptr && g_game->typing() != 0;
    if (window != nullptr && typing != g_typing)
    {
        if (typing)
        {
            SDL_StartTextInput(window);
        }
        else
        {
            SDL_StopTextInput(window);
        }
    }
    g_typing = typing;
    g_menu = g_game != nullptr && g_game->menu != nullptr && g_game->menu() != 0;
    // The game's mode: only its controls press anything (and the runtime's own, in every mode)
    int mode = GameControls() && g_game->mode != nullptr ? g_game->mode() : 0;
    // The runtime's menus' keys (Return is cross, Backspace triangle) are for its own controls: a game's are its own
    bool remap = g_menu && !GameControls();
    // The PC menus up: the game gets nothing (it's paused); what's held as they close waits to be let go
    bool menus = Ui::MenusOpen();
    Rumble(menus);
    // A game that says when a menu is up has the mouse pointer over its menus only (hidden in play)
    static int pointerShown = -1;
    if (window != nullptr && g_game != nullptr && g_game->menu != nullptr && pointerShown != (menus || g_menu ? 1 : 0))
    {
        pointerShown = menus || g_menu ? 1 : 0;
        pointerShown != 0 ? SDL_ShowCursor() : SDL_HideCursor();
    }
    if (window != nullptr && (menus || g_ignoreAll))
    {
        InputIgnoreHeld();
        g_ignoreAll = menus;
    }
    if (menus)
    {
        pressed = 0;
    }
    // The keys (headless, without a window, only --key's)
    if ((window != nullptr || !g_options.keys.empty() || !g_options.controlPath.empty()) && !menus)
    {
        static const bool noKeys[SDL_SCANCODE_COUNT] = {};
        const bool* keyboard = window != nullptr ? SDL_GetKeyboardState(nullptr) : noKeys;
        g_mouse = window != nullptr ? SDL_GetMouseState(nullptr, nullptr) : 0;
        ForgetReleased(keyboard);
        static int lastMode = -1;
        if (GameControls() && lastMode >= 0 && mode != lastMode)
        {
            IgnoreChangedHeld(lastMode, mode, keyboard);
        }
        lastMode = mode;
        bool walkHeld = false;
        for (const Action& a : g_actions)
        {
            if (a.mode >= 0 && a.mode != mode)
            {
                continue;
            }
            bool held = false;
            for (int key : a.keys)
            {
                // While typing only the mouse and the arrows still press buttons
                if (typing && key < MouseBase && key != SDL_SCANCODE_UP && key != SDL_SCANCODE_DOWN &&
                    key != SDL_SCANCODE_LEFT && key != SDL_SCANCODE_RIGHT)
                {
                    continue;
                }
                // In a menu the mouse's left button clicks (ps2_take_click), Return confirms and Backspace goes back
                if ((g_menu && key == MouseLeft) || (remap && (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_BACKSPACE)))
                {
                    continue;
                }
                // The PC menus' keys are theirs
                if (a.stick != -3 && MenuKey(key))
                {
                    continue;
                }
                held |= Held(key, keyboard);
            }
            if (a.stick == PortControl)
            {
                std::lock_guard<std::mutex> lock(g_typedLock);
                bool& was = g_portHeld[a.name];
                if (held && !was)
                {
                    g_portPresses[a.name]++;
                }
                was = held;
                continue;
            }
            if (!held)
            {
                continue;
            }
            if (a.stick >= 0)
            {
                sticks[a.stick][a.axis] += static_cast<float>(a.sign);
            }
            else if (a.stick == -2)
            {
                walkHeld = true;
            }
            else if (a.stick == -3)
            {
                // A game with its own pause menu has the menu key as its Start
                if (g_game != nullptr && g_game->ownPause != 0)
                {
                    pressed |= Start;
                }
                continue;
            }
            else
            {
                pressed |= a.button;
            }
        }
        if (remap && !typing && Held(SDL_SCANCODE_RETURN, keyboard))
        {
            pressed |= Cross;
        }
        if (remap && !typing && Held(SDL_SCANCODE_BACKSPACE, keyboard))
        {
            pressed |= Triangle;
        }
        if (walkHeld && !g_walkHeld)
        {
            g_walking = !g_walking;
        }
        g_walkHeld = walkHeld;
    }
    // The mouse moving a stick while the game asks (not with the PC menus or a game's menu up)
    int mouseStick = g_game != nullptr && g_game->mouseStick != nullptr && !menus && !g_menu ? g_game->mouseStick(pressed) : 0;
    if ((mouseStick != 0) != g_mouseCaptured)
    {
        g_mouseCaptured = mouseStick != 0;
        if (window != nullptr)
        {
            SDL_SetWindowRelativeMouseMode(window, g_mouseCaptured);
        }
        std::lock_guard<std::mutex> lock(g_typedLock);
        g_mouseDx = g_mouseDy = 0;
        g_mouseAim = 0;
    }
    // PS2_MOUSE_LOOK: the motion is kept for the game (ps2_take_mouse_motion)
    if (mouseStick == 1 || mouseStick == 2)
    {
        float dx, dy;
        {
            std::lock_guard<std::mutex> lock(g_typedLock);
            dx = g_mouseDx;
            dy = g_mouseDy;
            g_mouseDx = g_mouseDy = 0;
        }
        // (up and down the other way round when the game asked: ps2_set_mouse_stick_invert)
        g_mouseAim = std::clamp(g_mouseAim + (g_mouseStickInvert ? -dy : dy) / MouseAimPixels, -1.0f, 1.0f);
        int s = mouseStick == 1 ? 0 : 1;
        sticks[s][0] += std::clamp(dx / MouseTurnPixels, -1.0f, 1.0f);
        sticks[s][1] += g_mouseAim;
    }
    {
        std::lock_guard<std::mutex> lock(g_liveLock);
        if (g_liveNow < g_liveStickUntil && !menus)
        {
            sticks[0][0] += g_liveStickX;
            sticks[0][1] += g_liveStickY;
        }
        for (int stick = 0; stick < 2 && !menus; stick++)
        {
            if (g_liveNow < g_pushUntil[stick])
            {
                sticks[stick][0] += g_pushStick[stick][0];
                sticks[stick][1] += g_pushStick[stick][1];
            }
        }
    }
    // A stick from keys: a diagonal is both axes at full, as a PS2 stick pushed into its corner reads (and PCSX2's keys give):
    // scaled to the circle (both at 1/sqrt(2)) games take it for a stick half pushed, CTTR's Crash walking. Walking at half
    u8 out[4] = {0x80, 0x80, 0x80, 0x80}; // right x, right y, left x, left y
    for (int s = 0; s < 2; s++)
    {
        float x = std::clamp(sticks[s][0], -1.0f, 1.0f), y = std::clamp(sticks[s][1], -1.0f, 1.0f);
        if (s == 0 && g_walking)
        {
            x *= 0.5f;
            y *= 0.5f;
        }
        int at = s == 0 ? 2 : 0;
        out[at] = static_cast<u8>(std::clamp(static_cast<int>(std::lround(128.0f + x * 127.5f)), 0, 255));
        out[at + 1] = static_cast<u8>(std::clamp(static_cast<int>(std::lround(128.0f + y * 127.5f)), 0, 255));
    }
    if ((window != nullptr || !g_options.joy.empty()) && g_gamepad != nullptr && !menus)
    {
        // Each PS2 control from the gamepad's it's put on (the Back button only while it's Select, else it's the PC menus')
        const PadMap::Reading pad = PadMap::Read(g_gamepad, g_padBindings, g_ignoredPad, Ui::PadBackIsSelect());
        for (int t = 0; t <= PadMap::DpadRight; t++)
        {
            if (pad.held & (1u << t))
            {
                pressed |= g_padTargetBits[t];
            }
        }
        // The gamepad's sticks unless the keys moved them
        for (int s = 0; s < 4; s += 2)
        {
            if (out[s] == 0x80 && out[s + 1] == 0x80)
            {
                CompensatedStick(pad.sticks[s], pad.sticks[s + 1], &out[s], &out[s + 1]);
            }
        }
    }
    if (menus)
    {
        out[0] = out[1] = out[2] = out[3] = 0x80;
    }
    // The left stick counts once it's pushed a quarter of the way: a gamepad's stick at rest is seldom exactly in the middle,
    // and counted as held it kept "any button held" on for good (the skip never started, its prompt never came back)
    constexpr int StickHeld = 0x20;
    {
        static const bool noKeys[SDL_SCANCODE_COUNT] = {};
        UsbKeyboard(typing && !menus, window != nullptr ? SDL_GetKeyboardState(nullptr) : noKeys);
    }
    std::fill(g_keyEdge.begin(), g_keyEdge.end(), false);
    g_mouseEdge = 0;
    g_anyHeld = pressed != 0 || std::abs(out[2] - 0x80) > StickHeld || std::abs(out[3] - 0x80) > StickHeld;
    if (!ReplayActive())
    {
        const u32 held = HoldsToggled(pressed, mode, menus);
        g_capturedHeld = held;
        g_playerSticks = static_cast<u32>(out[0]) | (static_cast<u32>(out[1]) << 8) | (static_cast<u32>(out[2]) << 16) |
                         (static_cast<u32>(out[3]) << 24);
        if (g_capturePad)
        {
            static const u8 still[4] = {0x80, 0x80, 0x80, 0x80};
            PadSetInput(0, 0, still);
        }
        else
        {
            PadSetInput(0, held, out);
        }
    }
}

void InputIgnoreHeld()
{
    const bool* keyboard = SDL_GetKeyboardState(nullptr);
    for (size_t k = 0; k < g_ignoredKeys.size(); k++)
    {
        g_ignoredKeys[k] = g_ignoredKeys[k] || keyboard[k];
    }
    g_ignoredMouse |= SDL_GetMouseState(nullptr, nullptr);
    if (g_gamepad != nullptr)
    {
        g_ignoredPad |= PadMap::HeldNow(g_gamepad);
    }
}

void InputNoteDevice(const SDL_Event& e)
{
    switch (e.type)
    {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_WHEEL:
        g_lastKeyboard = true;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        g_lastKeyboard = false;
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (e.gaxis.value > 20000 || e.gaxis.value < -20000)
        {
            g_lastKeyboard = false;
        }
        break;
    default:
        break;
    }
}

bool InputMenuUp() { return g_menu; }

bool InputLastKeyboard() { return g_lastKeyboard || g_gamepad == nullptr; }

SDL_Gamepad* InputGamepad() { return g_gamepad; }

int InputActionCount() { return static_cast<int>(g_actions.size()); }

std::string InputActionLabel(int action)
{
    const Action& a = g_actions[static_cast<size_t>(action)];
    // With the game's own pause menu the menu key is its pause, and the gamepad's Back its Select
    if (a.stick == -3 && g_game != nullptr && g_game->ownPause != 0)
    {
        return "Pause";
    }
    return a.label;
}

Ui::PadControl InputActionPad(int action)
{
    const Action& a = g_actions[static_cast<size_t>(action)];
    if (a.button != 0)
    {
        return PadFor(a.button);
    }
    if (a.stick == 0 || a.stick == 1)
    {
        // A stick's direction: up, down, left, right of the left stick's targets, then the right's
        const int direction = a.axis == 1 ? (a.sign < 0 ? 0 : 1) : (a.sign < 0 ? 2 : 3);
        return ControlOfSource(g_padBindings.source[static_cast<size_t>(PadMap::LeftStickUp + 4 * a.stick + direction)]);
    }
    return a.pad;
}

int InputPadButtonCount() { return PadMap::TargetCount; }

std::string InputPadButtonLabel(int button) { return PadMap::TargetLabel(button); }

// The gamepad's controls as the connected controller calls them (a PlayStation pad's Cross, a Switch pad's B)
std::vector<std::string> InputPadSourceLabels()
{
    const PadMap::Family family = PadMap::FamilyOf(g_gamepad);
    std::vector<std::string> labels;
    for (int s = 0; s < PadMap::SourceCount(); s++)
    {
        labels.push_back(PadMap::SourceLabel(s, family));
    }
    return labels;
}

int InputPadBinding(int button) { return g_padBindings.source[static_cast<size_t>(button)]; }

void InputSetPadBinding(int button, int source)
{
    PadMap::Bind(g_padBindings, button, source);
    SavePadBindings();
}

void InputResetPad()
{
    g_padBindings.Reset();
    SavePadBindings();
}

std::string InputPadName()
{
    const char* name = g_gamepad != nullptr ? SDL_GetGamepadName(g_gamepad) : nullptr;
    return name != nullptr ? name : "";
}

std::string InputActionGroup(int action)
{
    int mode = g_actions[static_cast<size_t>(action)].mode;
    return mode >= 0 && mode < g_game->modeCount ? g_game->modes[mode] : "";
}

int InputActionKey(int action, int slot)
{
    const std::vector<int>& keys = g_actions[static_cast<size_t>(action)].keys;
    return slot < static_cast<int>(keys.size()) ? keys[static_cast<size_t>(slot)] : -1;
}

std::string InputKeyName(int key)
{
    if (key < 0)
    {
        return "";
    }
    std::string name = KeyName(key);
    return name.empty() ? "?" : name;
}

int InputMouseKey(int button) { return button >= SDL_BUTTON_LEFT && button <= SDL_BUTTON_X2 ? MouseBase + button : -1; }

int InputKeyFromName(const std::string& name) { return KeyFromName(name); }

int InputBindKey(int action, int slot, int key)
{
    // The key taken from wherever else it was (that slot given this one's old key: the two swap), then put in the slot
    std::vector<int>& keys = g_actions[static_cast<size_t>(action)].keys;
    int old = slot < static_cast<int>(keys.size()) ? keys[static_cast<size_t>(slot)] : -1;
    int swapped = -1;
    int mode = g_actions[static_cast<size_t>(action)].mode;
    for (size_t other = 0; other < g_actions.size(); other++)
    {
        // A key can be a different control in each of a game's modes
        int theirMode = g_actions[other].mode;
        if (mode >= 0 && theirMode >= 0 && mode != theirMode)
        {
            continue;
        }
        std::vector<int>& theirs = g_actions[other].keys;
        for (size_t n = 0; n < theirs.size(); n++)
        {
            if (theirs[n] == key && !(static_cast<int>(other) == action && static_cast<int>(n) == slot))
            {
                if (old >= 0)
                {
                    theirs[n] = old;
                }
                else
                {
                    theirs.erase(theirs.begin() + static_cast<long>(n));
                }
                swapped = static_cast<int>(other);
                break;
            }
        }
    }
    slot = std::min(slot, static_cast<int>(keys.size()));
    if (slot < static_cast<int>(keys.size()))
    {
        keys[static_cast<size_t>(slot)] = key;
    }
    else
    {
        keys.push_back(key);
    }
    WriteBindings();
    return swapped == action ? -1 : swapped;
}

void InputClearKey(int action, int slot)
{
    std::vector<int>& keys = g_actions[static_cast<size_t>(action)].keys;
    if (slot < static_cast<int>(keys.size()))
    {
        keys.erase(keys.begin() + slot);
        WriteBindings();
    }
}

void InputResetKeys()
{
    for (Action& a : g_actions)
    {
        a.keys = a.defaults;
    }
    WriteBindings();
}

bool InputIsMenuKey(int key) { return MenuKey(key); }

std::string InputPrompt()
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    return g_prompt;
}
}

using namespace Ps2;

// Text put on the system clipboard (an address or a room code to share)
extern "C" void ps2_set_clipboard(const char* text)
{
    if (text != nullptr)
    {
        SDL_SetClipboardText(text);
    }
}

// The gamepad's light (a DualSense's or DualShock 4's bar): a colour, or red below 0 to give it back to the controller. Other gamepads have none and ignore it
extern "C" void ps2_set_gamepad_light(int red, int green, int blue)
{
    static int last = -2;
    if (g_gamepad == nullptr)
    {
        last = -2;
        return;
    }
    const int now = red < 0 ? -1 : (red << 16) | (green << 8) | blue;
    if (now == last)
    {
        return;
    }
    last = now;
    if (red >= 0 && SDL_GetBooleanProperty(SDL_GetGamepadProperties(g_gamepad), SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN, false))
    {
        SDL_SetGamepadLED(g_gamepad, static_cast<Uint8>(red), static_cast<Uint8>(green), static_cast<Uint8>(blue));
    }
}

extern "C" void ps2_press_buttons(uint32_t buttons, double seconds)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    g_synthAsked = buttons;
    g_synthFor = seconds;
}

extern "C" void ps2_push_stick(int stick, float x, float y, double seconds)
{
    if (stick < 0 || stick > 1)
    {
        return;
    }
    std::lock_guard<std::mutex> lock(g_liveLock);
    g_pushStick[stick][0] = std::clamp(x, -1.0f, 1.0f);
    g_pushStick[stick][1] = std::clamp(y, -1.0f, 1.0f);
    g_pushUntil[stick] = g_liveNow + seconds;
}

extern "C" int ps2_mouse_left_held(void) { return g_leftHeld ? 1 : 0; }

extern "C" int ps2_any_input_held(void) { return g_anyHeld ? 1 : 0; }

namespace
{
// The keys of a stick's (or the d-pad's) four directions in the current mode, as one name: "WASD", "Arrows", or the first keys
// joined ("I/J/K/L"; the bound ones only)
std::string FourKeys(const int (&directions)[4][3], int mode)
{
    std::string keys[4];
    for (int d = 0; d < 4; d++)
    {
        for (const Action& a : g_actions)
        {
            bool match = directions[d][0] >= 0 ? (a.stick == directions[d][0] && a.axis == directions[d][1] &&
                                                  a.sign == directions[d][2])
                                               : (a.stick == -1 && a.button == static_cast<u32>(directions[d][1]));
            if (match && (a.mode < 0 || a.mode == mode) && !a.keys.empty() && keys[d].empty())
            {
                keys[d] = KeyName(a.keys[0]);
            }
        }
    }
    if (keys[0] == "W" && keys[1] == "A" && keys[2] == "S" && keys[3] == "D")
    {
        return "WASD";
    }
    if (keys[0] == "Up" && keys[1] == "Left" && keys[2] == "Down" && keys[3] == "Right")
    {
        return "Arrows";
    }
    // Keys of their own for up and down (a car's stick, where W and S are the pedals): its left and right, which it's mostly for
    if (!keys[1].empty() && !keys[3].empty())
    {
        return keys[1] + "/" + keys[3];
    }
    std::string joined;
    for (const std::string& k : keys)
    {
        if (!k.empty())
        {
            joined += (joined.empty() ? "" : "/") + k;
        }
    }
    return joined;
}

std::string ControlName(const std::string& control, int style)
{
    using P = Ui::PadControl;
    int mode = GameControls() && g_game->mode != nullptr ? g_game->mode() : 0;
    // A stick's directions (up, left, down, right) and the d-pad's buttons
    static const int left[4][3] = {{0, 1, -1}, {0, 0, -1}, {0, 1, 1}, {0, 0, 1}};
    static const int right[4][3] = {{1, 1, -1}, {1, 0, -1}, {1, 1, 1}, {1, 0, 1}};
    static const int dpad[4][3] = {{-1, Up, 0}, {-1, Left, 0}, {-1, Down, 0}, {-1, Right, 0}};
    if (style == static_cast<int>(Ui::PromptStyle::Keyboard))
    {
        if (control == "left" || control == "right" || control == "dpad")
        {
            // The d-pad and the left stick move alike: one with no keys is said as the other
            std::string keys = FourKeys(control == "left" ? left : control == "right" ? right : dpad, mode);
            if (keys.empty() && control != "right")
            {
                keys = FourKeys(control == "left" ? dpad : left, mode);
            }
            return keys;
        }
        u32 buttons = ButtonsFromNames(control);
        for (const Action& a : g_actions)
        {
            if (a.stick == -1 && a.button == buttons && (a.mode < 0 || a.mode == mode) && !a.keys.empty())
            {
                return KeyName(a.keys[0]);
            }
        }
        return "";
    }
    auto pad = static_cast<Ui::PromptStyle>(style);
    bool ps = pad == Ui::PromptStyle::PlayStation, sw = pad == Ui::PromptStyle::Switch;
    if (control == "left" || control == "right")
    {
        return control == "left" ? "Left stick" : "Right stick";
    }
    if (control == "dpad")
    {
        return "D-pad";
    }
    P p = PadFor(ButtonsFromNames(control));
    switch (p)
    {
    case P::South: return ps ? "Cross" : sw ? "B" : "A";
    case P::East: return ps ? "Circle" : sw ? "A" : "B";
    case P::West: return ps ? "Square" : sw ? "Y" : "X";
    case P::North: return ps ? "Triangle" : sw ? "X" : "Y";
    case P::None: return "";
    default: return Ui::PadControlText(p, pad);
    }
}
}

extern "C" int ps2_control_name(const char* control, int style, char* out, int size)
{
    std::string name = ControlName(control, style);
    if (size <= 0)
    {
        return 0;
    }
    int n = std::min(static_cast<int>(name.size()), size - 1);
    std::memcpy(out, name.data(), static_cast<size_t>(n));
    out[n] = 0;
    return n;
}

// The PC menus' overlay draws the prompt over the picture
extern "C" void ps2_show_prompt(const char* text)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    g_prompt = text != nullptr ? text : "";
}

extern "C" int ps2_menus_open(void) { return Ui::MenusOpen() ? 1 : 0; }

extern "C" int ps2_take_mouse_motion(float* dx, float* dy)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    *dx = g_mouseDx;
    *dy = g_mouseDy;
    g_mouseDx = g_mouseDy = 0;
    return *dx != 0 || *dy != 0 ? 1 : 0;
}

extern "C" void ps2_set_control_toggle(const char* name, int on)
{
    std::lock_guard<std::mutex> lock(g_toggleLock);
    if (on != 0)
    {
        g_toggleNames.insert(name);
    }
    else
    {
        g_toggleNames.erase(name);
    }
}

extern "C" void ps2_set_mouse_stick_invert(int on) { g_mouseStickInvert = on != 0; }

extern "C" void ps2_set_mouse_raw(int on)
{
    // SDL's relative mouse mode gives the mouse's own motion when this hint is 0, and the motion after the system's pointer speed
    // and acceleration when it is 1. Read by SDL each time the mode is turned on, so it holds from the next capture
    SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, on != 0 ? "0" : "1");
}

extern "C" int ps2_take_mouse_wheel(float* lines)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    *lines = g_mouseWheel;
    g_mouseWheel = 0;
    return *lines != 0 ? 1 : 0;
}

extern "C" int ps2_mouse_moved(float* x, float* y)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    if (!g_mouseMoved || g_mouseX < 0 || g_mouseX >= 1 || g_mouseY < 0 || g_mouseY >= 1)
    {
        return 0;
    }
    g_mouseMoved = false;
    *x = g_mouseX;
    *y = g_mouseY;
    return 1;
}

extern "C" int ps2_control_held(const char* name)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    auto found = g_portHeld.find(name);
    return found != g_portHeld.end() && found->second ? 1 : 0;
}

extern "C" int ps2_take_control_presses(const char* name)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    auto found = g_portPresses.find(name);
    if (found == g_portPresses.end())
    {
        return 0;
    }
    int presses = found->second;
    found->second = 0;
    return presses;
}

extern "C" int ps2_take_click(float* x, float* y)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    if (g_clicks.empty())
    {
        return 0;
    }
    *x = g_clicks.front().first;
    *y = g_clicks.front().second;
    g_clicks.erase(g_clicks.begin());
    return 1;
}

extern "C" int ps2_take_mouse_event(int* kind, float* x, float* y)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    if (g_mouseEvents.empty())
    {
        return 0;
    }
    *kind = g_mouseEvents.front().kind;
    *x = g_mouseEvents.front().x;
    *y = g_mouseEvents.front().y;
    g_mouseEvents.erase(g_mouseEvents.begin());
    return 1;
}

extern "C" void ps2_capture_pad(int on)
{
    const bool was = g_capturePad.exchange(on != 0);
    if (was && on == 0)
    {
        InputIgnoreHeld(); // what is still held as the screen closes is let go before the game sees it
    }
}

extern "C" int ps2_read_pad(void) { return static_cast<int>(g_capturedHeld.load()); }

extern "C" void ps2_read_sticks(float* leftX, float* leftY, float* rightX, float* rightY)
{
    // A stick's byte (0 to 255, 0x80 at rest) as -1 to 1
    const u32 packed = g_playerSticks.load();
    const auto axis = [packed](int byte) {
        const int value = static_cast<int>((packed >> (8 * byte)) & 0xFF) - 0x80;
        return std::clamp(static_cast<float>(value) / 127.0f, -1.0f, 1.0f);
    };
    *rightX = axis(0);
    *rightY = axis(1);
    *leftX = axis(2);
    *leftY = axis(3);
}

extern "C" int ps2_take_key(int* scancode)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    if (g_keyPresses.empty())
    {
        return 0;
    }
    *scancode = g_keyPresses.front();
    g_keyPresses.erase(g_keyPresses.begin());
    return 1;
}

extern "C" int ps2_take_typed(char* out, int max)
{
    std::lock_guard<std::mutex> lock(g_typedLock);
    int n = std::min(max, static_cast<int>(g_typed.size()));
    std::memcpy(out, g_typed.data(), static_cast<size_t>(n));
    g_typed.erase(0, static_cast<size_t>(n));
    return n;
}
