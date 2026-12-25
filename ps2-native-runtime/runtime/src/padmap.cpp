// Which of a gamepad's controls does what (padmap.h)
#include "padmap.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ostream>

namespace Ps2::PadMap
{
namespace
{
constexpr int PressedAxis = 16000; // a trigger or a stick direction counts as pressed past about half

const Source g_sources[] = {
    // The twelve a gamepad's own controls have always been put on, in the order the first bindings.txt files gave them
    {"South", Kind::Button, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"East", Kind::Button, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"West", Kind::Button, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"North", Kind::Button, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Left Shoulder", Kind::Button, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Right Shoulder", Kind::Button, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Left Trigger", Kind::Trigger, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1},
    {"Right Trigger", Kind::Trigger, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1},
    {"Left Stick", Kind::Button, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Right Stick", Kind::Button, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Start", Kind::Button, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Back", Kind::Button, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_AXIS_INVALID, 0},
    // The D-pad, and the paddles on the back of a Steam Deck, an Xbox Elite or a DualSense Edge
    {"Dpad Up", Kind::Button, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Dpad Down", Kind::Button, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Dpad Left", Kind::Button, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Dpad Right", Kind::Button, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Right Paddle 1", Kind::Button, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Left Paddle 1", Kind::Button, SDL_GAMEPAD_BUTTON_LEFT_PADDLE1, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Right Paddle 2", Kind::Button, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Left Paddle 2", Kind::Button, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, SDL_GAMEPAD_AXIS_INVALID, 0},
    {"Left Stick Up", Kind::StickDirection, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_LEFTY, -1},
    {"Left Stick Down", Kind::StickDirection, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_LEFTY, 1},
    {"Left Stick Left", Kind::StickDirection, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_LEFTX, -1},
    {"Left Stick Right", Kind::StickDirection, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_LEFTX, 1},
    {"Right Stick Up", Kind::StickDirection, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_RIGHTY, -1},
    {"Right Stick Down", Kind::StickDirection, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_RIGHTY, 1},
    {"Right Stick Left", Kind::StickDirection, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_RIGHTX, -1},
    {"Right Stick Right", Kind::StickDirection, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_RIGHTX, 1},
    {"None", Kind::None, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_INVALID, 0},
};
constexpr int Sources = static_cast<int>(sizeof(g_sources) / sizeof(g_sources[0]));
static_assert(Sources <= 64, "a source is a bit of a 64-bit mask");
constexpr int NoneSource = Sources - 1;
constexpr int FirstStickSource = 20; // "Left Stick Up"
static_assert(FirstStickSource + 8 == NoneSource, "the stick directions come just before None");

struct TargetInfo
{
    const char* name;
    const char* label;
};
const TargetInfo g_targets[TargetCount] = {
    {"cross", "Cross"}, {"circle", "Circle"}, {"square", "Square"}, {"triangle", "Triangle"}, {"l1", "L1"}, {"r1", "R1"},
    {"l2", "L2"}, {"r2", "R2"}, {"l3", "L3"}, {"r3", "R3"}, {"start", "Start"}, {"select", "Select"},
    {"dpad_up", "D-pad up"}, {"dpad_down", "D-pad down"}, {"dpad_left", "D-pad left"}, {"dpad_right", "D-pad right"},
    {"left_stick_up", "Left stick up"}, {"left_stick_down", "Left stick down"}, {"left_stick_left", "Left stick left"},
    {"left_stick_right", "Left stick right"}, {"right_stick_up", "Right stick up"}, {"right_stick_down", "Right stick down"},
    {"right_stick_left", "Right stick left"}, {"right_stick_right", "Right stick right"},
};

// Whether a control is down now, whatever the menus ignore
bool RawHeld(SDL_Gamepad* gamepad, const Source& s)
{
    switch (s.kind)
    {
    case Kind::Button: return SDL_GetGamepadButton(gamepad, s.button);
    case Kind::Trigger:
    case Kind::StickDirection: return s.sign * static_cast<int>(SDL_GetGamepadAxis(gamepad, s.axis)) > PressedAxis;
    case Kind::None: return false;
    }
    return false;
}

// How far a control is pushed, 0 to 1: a stick direction or trigger by its axis, a button all or nothing
float Analog(SDL_Gamepad* gamepad, const Source& s, bool usable)
{
    switch (s.kind)
    {
    case Kind::Button: return usable && SDL_GetGamepadButton(gamepad, s.button) ? 1.0f : 0.0f;
    case Kind::Trigger:
    case Kind::StickDirection:
        return usable ? std::clamp(static_cast<float>(s.sign * static_cast<int>(SDL_GetGamepadAxis(gamepad, s.axis))) / 32767.0f, 0.0f, 1.0f)
                      : 0.0f;
    case Kind::None: return 0.0f;
    }
    return 0.0f;
}

// Whether a control counts now: not one the menus ignore until it's let go, and the Back button only as Select
bool Usable(const Source& s, int index, uint64_t ignored, bool backIsSelect)
{
    return !(ignored & (uint64_t{1} << index)) && (s.button != SDL_GAMEPAD_BUTTON_BACK || backIsSelect);
}

// Whether axes 4 and 5 are triggers: they rest at their minimum (an Xbox pad's on DirectInput). An axis that rests in the middle,
// a throttle or a rudder, taken for a trigger would hold L2 or R2 down for good
bool TriggerAxes(SDL_Joystick* joystick)
{
    Sint16 left = 0, right = 0;
    return SDL_GetNumJoystickAxes(joystick) >= 6 && SDL_GetJoystickAxisInitialState(joystick, 4, &left) &&
           SDL_GetJoystickAxisInitialState(joystick, 5, &right) && left <= -30000 && right <= -30000;
}

std::string Trimmed(std::string text)
{
    text.erase(0, text.find_first_not_of(" \t\r"));
    text.erase(text.find_last_not_of(" \t\r") + 1);
    return text;
}
}

int SourceCount() { return Sources; }

const Source& SourceAt(int source) { return g_sources[std::clamp(source, 0, Sources - 1)]; }

int SourceNamed(const std::string& name)
{
    for (int i = 0; i < Sources; i++)
    {
        if (name == g_sources[i].name)
        {
            return i;
        }
    }
    return -1;
}

const char* TargetName(int target) { return g_targets[target].name; }

const char* TargetLabel(int target) { return g_targets[target].label; }

int TargetNamed(const std::string& name)
{
    for (int t = 0; t < TargetCount; t++)
    {
        if (name == g_targets[t].name)
        {
            return t;
        }
    }
    return -1;
}

bool IsStickTarget(int target) { return target >= LeftStickUp; }

Family FamilyOf(SDL_Gamepad* gamepad)
{
    if (gamepad == nullptr)
    {
        return Family::Generic;
    }
    switch (SDL_GetGamepadType(gamepad))
    {
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5: return Family::PlayStation;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return Family::Nintendo;
    default: return Family::Generic;
    }
}

std::string SourceLabel(int source, Family family)
{
    // The twelve with a name of their own in each family's, in the order of g_sources
    static const char* const Names[3][12] = {
        {"A / Cross", "B / Circle", "X / Square", "Y / Triangle", "LB / L1", "RB / R1", "LT / L2", "RT / R2", "L3", "R3",
         "Menu / Start", "View / Select"},
        {"Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2", "L3", "R3", "Options", "Share"},
        // SDL names a Nintendo pad's buttons by where they are, so its bottom one is B
        {"B", "A", "Y", "X", "L", "R", "ZL", "ZR", "L stick", "R stick", "Plus", "Minus"},
    };
    static const char* const Others[] = {"D-pad up", "D-pad down", "D-pad left", "D-pad right", "Right paddle 1", "Left paddle 1",
                                         "Right paddle 2", "Left paddle 2", "Left stick up", "Left stick down", "Left stick left",
                                         "Left stick right", "Right stick up", "Right stick down", "Right stick left",
                                         "Right stick right", "None"};
    source = std::clamp(source, 0, Sources - 1);
    return source < 12 ? Names[static_cast<int>(family)][source] : Others[source - 12];
}

int DefaultSource(int target) { return target < LeftStickUp ? target : target + 4; }

void Bindings::Reset()
{
    for (int t = 0; t < TargetCount; t++)
    {
        source[static_cast<size_t>(t)] = DefaultSource(t);
    }
}

bool Bindings::IsDefault() const
{
    for (int t = 0; t < TargetCount; t++)
    {
        if (source[static_cast<size_t>(t)] != DefaultSource(t))
        {
            return false;
        }
    }
    return true;
}

bool Bindings::SticksAreDefault() const
{
    for (int t = LeftStickUp; t < TargetCount; t++)
    {
        if (source[static_cast<size_t>(t)] != DefaultSource(t))
        {
            return false;
        }
    }
    return true;
}

int Bind(Bindings& bindings, int target, int source)
{
    source = std::clamp(source, 0, Sources - 1);
    const int old = bindings.source[static_cast<size_t>(target)];
    int swapped = -1;
    if (source != NoneSource)
    {
        for (int t = 0; t < TargetCount; t++)
        {
            if (t != target && bindings.source[static_cast<size_t>(t)] == source)
            {
                bindings.source[static_cast<size_t>(t)] = old;
                swapped = t;
            }
        }
    }
    bindings.source[static_cast<size_t>(target)] = source;
    return swapped;
}

void Write(const Bindings& bindings, std::ostream& out)
{
    for (int t = 0; t < TargetCount; t++)
    {
        out << "pad_" << g_targets[t].name << " = " << g_sources[bindings.source[static_cast<size_t>(t)]].name << "\n";
    }
}

bool ParseLine(Bindings& bindings, const std::string& name, std::string value, std::string* problem)
{
    if (name.rfind("pad_", 0) != 0)
    {
        return false;
    }
    value = Trimmed(value);
    const int target = TargetNamed(name.substr(4));
    if (target < 0)
    {
        *problem = "no PS2 control \"" + name.substr(4) + "\" (" + name + ")";
        return true;
    }
    const int source = SourceNamed(value);
    if (source < 0)
    {
        *problem = "no gamepad control \"" + value + "\" (" + name + ")";
        return true;
    }
    bindings.source[static_cast<size_t>(target)] = source;
    return true;
}

Reading Read(SDL_Gamepad* gamepad, const Bindings& bindings, uint64_t ignored, bool backIsSelect)
{
    Reading reading;
    for (int t = 0; t < DpadRight + 1; t++)
    {
        const int index = bindings.source[static_cast<size_t>(t)];
        const Source& s = g_sources[index];
        if (Usable(s, index, ignored, backIsSelect) && RawHeld(gamepad, s))
        {
            reading.held |= 1u << t;
        }
    }
    const SDL_GamepadAxis axes[4] = {SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY};
    if (bindings.SticksAreDefault())
    {
        for (int a = 0; a < 4; a++)
        {
            reading.sticks[a] = SDL_GetGamepadAxis(gamepad, axes[a]);
        }
        return reading;
    }
    // A stick direction put elsewhere: each direction is how far its control is pushed, the two of an axis against each other
    auto push = [&](int target) {
        const int index = bindings.source[static_cast<size_t>(target)];
        return Analog(gamepad, g_sources[index], Usable(g_sources[index], index, ignored, backIsSelect));
    };
    for (int stick = 0; stick < 2; stick++)
    {
        const int first = stick == 0 ? LeftStickUp : RightStickUp; // up, down, left, right
        const float x = push(first + 3) - push(first + 2);
        const float y = push(first + 1) - push(first);
        const int at = stick == 0 ? 2 : 0;
        reading.sticks[at] = static_cast<int16_t>(std::lround(std::clamp(x, -1.0f, 1.0f) * 32767.0f));
        reading.sticks[at + 1] = static_cast<int16_t>(std::lround(std::clamp(y, -1.0f, 1.0f) * 32767.0f));
    }
    return reading;
}

uint64_t HeldNow(SDL_Gamepad* gamepad)
{
    uint64_t held = 0;
    for (int i = 0; i < Sources; i++)
    {
        if (RawHeld(gamepad, g_sources[i]))
        {
            held |= uint64_t{1} << i;
        }
    }
    return held;
}

uint64_t ForgetReleased(SDL_Gamepad* gamepad, uint64_t ignored)
{
    return ignored & (gamepad != nullptr ? HeldNow(gamepad) : 0);
}

std::string GenericMapping(const std::string& guid, const std::string& name, int buttons, int axes, int hats, bool triggerAxes)
{
    if (buttons < 4 || (axes < 2 && hats < 1))
    {
        return "";
    }
    std::string safe = name;
    std::replace(safe.begin(), safe.end(), ',', ' ');
    std::string map = guid + "," + safe;
    auto add = [&](const char* control, const std::string& from) { map += std::string(",") + control + ":" + from; };
    auto button = [](int n) { return "b" + std::to_string(n); };
    auto axis = [](int n) { return "a" + std::to_string(n); };
    // The first four buttons are the face buttons, bottom, right, left, top (the order of an Xbox pad on DirectInput)
    add("a", button(0));
    add("b", button(1));
    add("x", button(2));
    add("y", button(3));
    if (buttons >= 12 && !(triggerAxes && axes >= 6))
    {
        // The twelve buttons of a PlayStation-style USB pad: the triggers are buttons too
        add("leftshoulder", button(4));
        add("rightshoulder", button(5));
        add("lefttrigger", button(6));
        add("righttrigger", button(7));
        add("back", button(8));
        add("start", button(9));
        add("leftstick", button(10));
        add("rightstick", button(11));
    }
    else
    {
        if (buttons >= 6)
        {
            add("leftshoulder", button(4));
            add("rightshoulder", button(5));
        }
        if (buttons >= 8)
        {
            add("back", button(6));
            add("start", button(7));
        }
        if (buttons >= 10)
        {
            add("leftstick", button(8));
            add("rightstick", button(9));
        }
    }
    if (hats >= 1)
    {
        add("dpup", "h0.1");
        add("dpright", "h0.2");
        add("dpdown", "h0.4");
        add("dpleft", "h0.8");
    }
    if (axes >= 2)
    {
        add("leftx", axis(0));
        add("lefty", axis(1));
    }
    if (axes >= 4)
    {
        add("rightx", axis(2));
        add("righty", axis(3));
    }
    if (triggerAxes && axes >= 6)
    {
        add("lefttrigger", axis(4));
        add("righttrigger", axis(5));
    }
    return map;
}

bool PrepareJoystick(SDL_JoystickID joystick, const std::string& database, std::string* why)
{
    if (!database.empty())
    {
        SDL_AddGamepadMappingsFromFile(database.c_str()); // (a file that isn't there is not an error: it is optional)
    }
    if (SDL_IsGamepad(joystick))
    {
        return true;
    }
    SDL_Joystick* opened = SDL_OpenJoystick(joystick);
    if (opened == nullptr)
    {
        *why = std::string("can't open it: ") + SDL_GetError();
        return false;
    }
    const std::string mapping = GenericMapping(
        [&] {
            char text[64];
            SDL_GUIDToString(SDL_GetJoystickGUID(opened), text, sizeof(text));
            return std::string(text);
        }(),
        SDL_GetJoystickName(opened) != nullptr ? SDL_GetJoystickName(opened) : "Joystick", SDL_GetNumJoystickButtons(opened),
        SDL_GetNumJoystickAxes(opened), SDL_GetNumJoystickHats(opened), TriggerAxes(opened));
    SDL_CloseJoystick(opened);
    if (mapping.empty())
    {
        *why = "it has too few buttons and axes to play with";
        return false;
    }
    if (SDL_AddGamepadMapping(mapping.c_str()) < 0)
    {
        *why = std::string("its mapping was refused: ") + SDL_GetError();
        return false;
    }
    if (!SDL_IsGamepad(joystick))
    {
        *why = "SDL still doesn't take it for a gamepad";
        return false;
    }
    return true;
}

std::string ControllerKey(SDL_Gamepad* gamepad)
{
    const Uint16 vendor = SDL_GetGamepadVendor(gamepad), product = SDL_GetGamepadProduct(gamepad);
    if (vendor != 0 || product != 0)
    {
        char key[16];
        std::snprintf(key, sizeof(key), "%04x_%04x", vendor, product);
        return key;
    }
    std::string key = "name_";
    const char* name = SDL_GetGamepadName(gamepad);
    for (const char* p = name != nullptr ? name : ""; *p != 0; p++)
    {
        key += std::isalnum(static_cast<unsigned char>(*p)) ? static_cast<char>(std::tolower(static_cast<unsigned char>(*p))) : '_';
    }
    return key;
}
}
