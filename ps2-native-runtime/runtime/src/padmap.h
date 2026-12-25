// Which of a gamepad's controls does what: the PS2 controller's 24 controls (its buttons, the D-pad and each direction of its two
// sticks, the targets) each put on one of the gamepad's controls (the sources: its buttons, triggers, paddles and each direction
// of its sticks). Read from SDL's gamepad (so a Steam Deck's, a Switch Pro Controller's and a DualSense's are all the same
// here), kept per controller (input.cpp writes them in the settings folder) and rebound in the PC menus' Controls tab.
// A joystick SDL has no gamepad mapping for is given a generic one (PrepareJoystick), which the same rebinding then corrects.
//
// Nothing here knows the game or the menus, so tests/pad_map_test.cpp runs it against SDL's virtual joysticks.
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <iosfwd>
#include <string>

namespace Ps2::PadMap
{
// The PS2's controls a gamepad's can be put on, in the order bindings.txt lists them
enum Target : int
{
    Cross, Circle, Square, Triangle, L1, R1, L2, R2, L3, R3, Start, Select,
    DpadUp, DpadDown, DpadLeft, DpadRight,
    LeftStickUp, LeftStickDown, LeftStickLeft, LeftStickRight,
    RightStickUp, RightStickDown, RightStickLeft, RightStickRight,
    TargetCount
};

// A gamepad control (a source) is a button, a trigger (its axis past half), one direction of a stick (its axis past half; the
// whole push when it is put on a stick direction) or nothing (the target is left unpressed)
enum class Kind { Button, Trigger, StickDirection, None };
struct Source
{
    const char* name; // bindings.txt's, as the pad_ lines say them
    Kind kind;
    SDL_GamepadButton button;
    SDL_GamepadAxis axis;
    int sign; // a stick direction's: -1 up or left (SDL's axes run down and right), 1 down or right
};
int SourceCount();
const Source& SourceAt(int source);
// By its name in bindings.txt (-1: none by that name)
int SourceNamed(const std::string& name);

// The PS2's controls, by their names after "pad_" in bindings.txt ("cross", "dpad_up", "left_stick_up") and as the menus show them
const char* TargetName(int target);
const char* TargetLabel(int target);
int TargetNamed(const std::string& name);
bool IsStickTarget(int target);

// How a gamepad's controls are called: by the family of the connected pad (Generic: none connected, or an Xbox-style pad)
enum class Family { Generic, PlayStation, Nintendo };
Family FamilyOf(SDL_Gamepad* gamepad);
std::string SourceLabel(int source, Family family);

// Where each target's control is. A fresh one is every control on its own place on a DualShock
struct Bindings
{
    std::array<int, TargetCount> source;
    Bindings() { Reset(); }
    void Reset();
    bool IsDefault() const;
    // Whether every direction of the sticks is on its own stick's (the sticks are then passed through as SDL gives them)
    bool SticksAreDefault() const;
};
int DefaultSource(int target);

// A control put on a target. One already on another target changes places with it (never two PS2 controls on one gamepad
// control: the conflict check), except None, which any number can hold. Returns the target it swapped with, or -1
int Bind(Bindings& bindings, int target, int source);

// The pad_ lines of bindings.txt: written, and one read (true when the name was a pad_ line, whatever its value; `problem`
// is set when the line was one but meant nothing)
void Write(const Bindings& bindings, std::ostream& out);
bool ParseLine(Bindings& bindings, const std::string& name, std::string value, std::string* problem);

// What the gamepad's controls are doing now, as the PS2's. `held` has bit `1 << Target` for each button and D-pad direction
// held; `sticks` are the right stick's x and y and then the left's, as SDL's axes give them (-32768 to 32767, y down). The Back
// button counts only when `backIsSelect`. A control in `ignored` (a bit for each source) counts once it has been let go: what
// was held as the PC menus closed
struct Reading
{
    uint32_t held = 0;
    int16_t sticks[4] = {0, 0, 0, 0};
};
Reading Read(SDL_Gamepad* gamepad, const Bindings& bindings, uint64_t ignored, bool backIsSelect);
// The controls held now (for `ignored`), and `ignored` with the controls let go taken out
uint64_t HeldNow(SDL_Gamepad* gamepad);
uint64_t ForgetReleased(SDL_Gamepad* gamepad, uint64_t ignored);

// A joystick SDL has no gamepad mapping for: a generic one added from its counts of buttons, axes and hats (the first four buttons
// the face buttons, the first axes the sticks, a hat the D-pad), so it plays at once and the Controls tab corrects what is
// wrong with it. SDL_GAMECONTROLLERCONFIG and `database` (a gamecontrollerdb.txt, "" none) are read first and win. True when the
// joystick is a gamepad now; `why` says what was wrong when it isn't
bool PrepareJoystick(SDL_JoystickID joystick, const std::string& database, std::string* why);
// The mapping line for a joystick with these counts ("" when there are too few controls to play with); `triggerAxes`: its axes 4
// and 5 are triggers (else a pad with twelve buttons has them as buttons 6 and 7)
std::string GenericMapping(const std::string& guid, const std::string& name, int buttons, int axes, int hats, bool triggerAxes);

// What names a controller's own bindings: its vendor and product ("054c_0ce6"), or its name when it has neither
std::string ControllerKey(SDL_Gamepad* gamepad);
}
