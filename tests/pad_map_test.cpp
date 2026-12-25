// The gamepad's controls and what the PS2's are put on (ps2-native-runtime/runtime/src/padmap.h), against SDL's virtual joysticks:
// no gamepad and no window are needed. A failed check prints its line and the run fails.
#include "padmap.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <sstream>

using namespace Ps2::PadMap;

namespace
{
int g_failures = 0;

#define CHECK(condition)                                                                                                       \
    do                                                                                                                         \
    {                                                                                                                          \
        if (!(condition))                                                                                                      \
        {                                                                                                                      \
            std::printf("%s:%d: %s\n", __FILE__, __LINE__, #condition);                                                        \
            g_failures++;                                                                                                      \
        }                                                                                                                      \
    } while (0)

bool Has(const Reading& r, int target) { return (r.held & (1u << target)) != 0; }

// A joystick SDL has no gamepad mapping for: 12 buttons, 6 axes, a hat (the shape of a cheap USB pad)
struct VirtualPad
{
    SDL_JoystickID id = 0;
    SDL_Joystick* joystick = nullptr;
    SDL_Gamepad* gamepad = nullptr;

    explicit VirtualPad(int buttons = 12, int axes = 4, int hats = 1, Uint16 vendor = 0x1234, Uint16 product = 0x5678)
    {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
        desc.vendor_id = vendor;
        desc.product_id = product;
        desc.naxes = static_cast<Uint16>(axes);
        desc.nbuttons = static_cast<Uint16>(buttons);
        desc.nhats = static_cast<Uint16>(hats);
        desc.name = "Test pad, generic";
        id = SDL_AttachVirtualJoystick(&desc);
        joystick = SDL_OpenJoystick(id);
    }
    bool Open(std::string* why)
    {
        if (!PrepareJoystick(id, "", why))
        {
            return false;
        }
        gamepad = SDL_OpenGamepad(id);
        return gamepad != nullptr;
    }
    void Button(int n, bool down)
    {
        SDL_SetJoystickVirtualButton(joystick, n, down);
        SDL_UpdateGamepads();
    }
    void Axis(int n, int value)
    {
        SDL_SetJoystickVirtualAxis(joystick, n, static_cast<Sint16>(value));
        SDL_UpdateGamepads();
    }
    void Hat(int value)
    {
        SDL_SetJoystickVirtualHat(joystick, 0, static_cast<Uint8>(value));
        SDL_UpdateGamepads();
    }
    ~VirtualPad()
    {
        if (gamepad != nullptr)
        {
            SDL_CloseGamepad(gamepad);
        }
        SDL_CloseJoystick(joystick);
        SDL_DetachVirtualJoystick(id);
    }
};

void Names()
{
    for (int i = 0; i < SourceCount(); i++)
    {
        CHECK(SourceNamed(SourceAt(i).name) == i); // (no two the same)
        CHECK(!SourceLabel(i, Family::Generic).empty() && !SourceLabel(i, Family::PlayStation).empty() &&
              !SourceLabel(i, Family::Nintendo).empty());
    }
    for (int t = 0; t < TargetCount; t++)
    {
        CHECK(TargetNamed(TargetName(t)) == t);
    }
    // The first twelve sources are where bindings.txt files have always put them
    CHECK(SourceNamed("South") == 0 && SourceNamed("Left Trigger") == 6 && SourceNamed("Back") == 11);
    CHECK(SourceLabel(0, Family::Nintendo) == "B");  // a Nintendo pad's bottom button
    CHECK(SourceLabel(0, Family::PlayStation) == "Cross");
    CHECK(SourceLabel(0, Family::Generic) == "A / Cross");
}

void Defaults()
{
    Bindings b;
    CHECK(b.IsDefault() && b.SticksAreDefault());
    for (int t = 0; t < 12; t++)
    {
        CHECK(b.source[static_cast<size_t>(t)] == t);
    }
    CHECK(SourceAt(b.source[DpadLeft]).button == SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    CHECK(SourceAt(b.source[LeftStickUp]).axis == SDL_GAMEPAD_AXIS_LEFTY && SourceAt(b.source[LeftStickUp]).sign == -1);
    CHECK(SourceAt(b.source[RightStickRight]).axis == SDL_GAMEPAD_AXIS_RIGHTX && SourceAt(b.source[RightStickRight]).sign == 1);
}

void Rebinding()
{
    Bindings b;
    // Cross onto East: Circle (which had it) is given Cross's, so no control is on two
    CHECK(Bind(b, Cross, SourceNamed("East")) == Circle);
    CHECK(b.source[Cross] == SourceNamed("East") && b.source[Circle] == SourceNamed("South"));
    CHECK(!b.IsDefault());
    // A control that is already there: nothing swaps
    CHECK(Bind(b, Cross, SourceNamed("East")) == -1);
    // Paddles and the D-pad are controls like the others
    CHECK(Bind(b, Square, SourceNamed("Right Paddle 1")) == -1);
    CHECK(SourceAt(b.source[Square]).button == SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1);
    // None is held by any number
    CHECK(Bind(b, L1, SourceNamed("None")) == -1 && Bind(b, R1, SourceNamed("None")) == -1);
    CHECK(b.source[L1] == b.source[R1]);
    // Every source on a target at most once afterwards (the swaps keep it a permutation, None apart)
    for (int s = 0; s < SourceCount() - 1; s++)
    {
        Bind(b, s % TargetCount, s);
    }
    int count[64] = {};
    for (int t = 0; t < TargetCount; t++)
    {
        count[b.source[static_cast<size_t>(t)]]++;
    }
    for (int s = 0; s < SourceCount() - 1; s++)
    {
        CHECK(count[s] <= 1);
    }
    b.Reset();
    CHECK(b.IsDefault());
}

void Files()
{
    Bindings b;
    Bind(b, Cross, SourceNamed("North"));
    Bind(b, LeftStickUp, SourceNamed("Dpad Up"));
    Bind(b, DpadLeft, SourceNamed("Left Paddle 2"));
    std::ostringstream out;
    Write(b, out);
    Bindings back;
    std::istringstream in(out.str());
    std::string line;
    while (std::getline(in, line))
    {
        std::string problem;
        const size_t eq = line.find('=');
        CHECK(ParseLine(back, line.substr(0, line.find(' ')), line.substr(eq + 1), &problem));
        CHECK(problem.empty());
    }
    CHECK(back.source == b.source);
    // An older file has only the twelve: the rest stay as they were
    Bindings old;
    std::string problem;
    CHECK(ParseLine(old, "pad_cross", " East \r", &problem) && problem.empty());
    CHECK(old.source[Cross] == SourceNamed("East") && old.source[DpadUp] == DefaultSource(DpadUp));
    // What isn't a pad_ line is not said to be one; a pad_ line of nothing known is, with its problem
    CHECK(!ParseLine(old, "move_forward", "W", &problem));
    CHECK(ParseLine(old, "pad_cross", "Banana", &problem) && !problem.empty());
    problem.clear();
    CHECK(ParseLine(old, "pad_banana", "South", &problem) && !problem.empty());
}

void GenericJoystick()
{
    CHECK(GenericMapping("00", "x", 2, 4, 1, false).empty());   // too few buttons to play with
    CHECK(GenericMapping("00", "x", 8, 0, 0, false).empty());   // nothing to move with
    CHECK(GenericMapping("00", "a,b", 8, 4, 1, false).find("a b,") != std::string::npos); // (a comma in the name would end it)

    VirtualPad pad;
    CHECK(pad.id != 0 && pad.joystick != nullptr);
    CHECK(!SDL_IsGamepad(pad.id)); // the case: SDL has no mapping for it
    std::string why;
    CHECK(pad.Open(&why));
    if (pad.gamepad == nullptr)
    {
        std::printf("generic joystick not opened: %s\n", why.c_str());
        return;
    }
    CHECK(ControllerKey(pad.gamepad) == "1234_5678");

    Bindings b;
    CHECK(Read(pad.gamepad, b, 0, false).held == 0);
    // Its first button is the bottom face button: Cross
    pad.Button(0, true);
    CHECK(Has(Read(pad.gamepad, b, 0, false), Cross));
    pad.Button(0, false);
    CHECK(!Has(Read(pad.gamepad, b, 0, false), Cross));
    // Rebound: Cross is on the right face button (button 1), which is no longer Circle
    Bind(b, Cross, SourceNamed("East"));
    pad.Button(1, true);
    Reading r = Read(pad.gamepad, b, 0, false);
    CHECK(Has(r, Cross) && !Has(r, Circle));
    pad.Button(1, false);
    // A pad of twelve buttons and four axes has its triggers as buttons 6 and 7; its hat is the D-pad
    b.Reset();
    pad.Button(6, true);
    CHECK(Has(Read(pad.gamepad, b, 0, false), L2));
    pad.Button(6, false);
    pad.Hat(SDL_HAT_UP);
    CHECK(Has(Read(pad.gamepad, b, 0, false), DpadUp));
    pad.Hat(SDL_HAT_CENTERED);
}

void TriggerAxes()
{
    // Axes 4 and 5 resting in the middle are not triggers (they would hold L2 and R2 down for good); resting at their minimum they are
    CHECK(GenericMapping("00", "x", 12, 6, 1, true).find("lefttrigger:a4") != std::string::npos);
    CHECK(GenericMapping("00", "x", 12, 6, 1, false).find("lefttrigger:a4") == std::string::npos);
    CHECK(GenericMapping("00", "x", 12, 6, 1, false).find("lefttrigger:b6") != std::string::npos);
    VirtualPad pad(12, 6, 1);
    std::string why;
    CHECK(pad.Open(&why));
    if (pad.gamepad == nullptr)
    {
        return;
    }
    Bindings b;
    CHECK(Read(pad.gamepad, b, 0, false).held == 0); // (the resting axes did not press L2 and R2)
    pad.Button(6, true);
    CHECK(Has(Read(pad.gamepad, b, 0, false), L2));
}

void Sticks()
{
    VirtualPad pad;
    std::string why;
    CHECK(pad.Open(&why));
    if (pad.gamepad == nullptr)
    {
        return;
    }
    Bindings b;
    // Passed through as SDL gives them: the left stick is axes 0 and 1, the right 2 and 3
    pad.Axis(0, 20000);
    pad.Axis(1, -30000);
    pad.Axis(2, -12345);
    Reading r = Read(pad.gamepad, b, 0, false);
    CHECK(r.sticks[2] == 20000 && r.sticks[3] == -30000 && r.sticks[0] == -12345 && r.sticks[1] == 0);
    // The left stick's right direction past half also counts as that stick direction for a button
    Bind(b, Cross, SourceNamed("Left Stick Right"));
    CHECK(Has(Read(pad.gamepad, b, 0, false), Cross));
    b.Reset();

    // Stick directions put elsewhere: the left stick's up on the D-pad's up button, its right on the right trigger (a half push)
    Bind(b, LeftStickUp, SourceNamed("Dpad Up"));
    Bind(b, LeftStickRight, SourceNamed("Right Shoulder"));
    CHECK(!b.SticksAreDefault());
    pad.Axis(0, 0);
    pad.Axis(1, 0);
    pad.Axis(2, 0);
    r = Read(pad.gamepad, b, 0, false);
    CHECK(r.sticks[2] == 0 && r.sticks[3] == 0);
    pad.Hat(SDL_HAT_UP); // the D-pad's up now pushes the left stick fully up (SDL's y is negative up); the D-pad's own up is gone
    r = Read(pad.gamepad, b, 0, false);
    CHECK(r.sticks[3] == -32767);
    CHECK(!Has(r, DpadUp)); // (the D-pad's up button is on the left stick's up now, which is at rest)
    pad.Hat(SDL_HAT_CENTERED);
    pad.Button(5, true); // the right shoulder
    r = Read(pad.gamepad, b, 0, false);
    CHECK(r.sticks[2] == 32767);
    pad.Button(5, false);
    // A stick's own push on another stick: the left stick's left on the right stick's left
    b.Reset();
    Bind(b, RightStickLeft, SourceNamed("Left Stick Left"));
    pad.Axis(0, -16384);
    r = Read(pad.gamepad, b, 0, false);
    CHECK(r.sticks[0] < -16000 && r.sticks[0] > -16500);
    pad.Axis(0, 0);
}

void IgnoredAndBack()
{
    VirtualPad pad;
    std::string why;
    CHECK(pad.Open(&why));
    if (pad.gamepad == nullptr)
    {
        return;
    }
    Bindings b;
    pad.Button(0, true);
    uint64_t ignored = HeldNow(pad.gamepad);
    CHECK(ignored == (uint64_t{1} << SourceNamed("South")));
    // Held as the menus closed: not counted until it's let go
    CHECK(!Has(Read(pad.gamepad, b, ignored, false), Cross));
    ignored = ForgetReleased(pad.gamepad, ignored);
    CHECK(ignored != 0);
    pad.Button(0, false);
    ignored = ForgetReleased(pad.gamepad, ignored);
    CHECK(ignored == 0);
    pad.Button(0, true);
    CHECK(Has(Read(pad.gamepad, b, ignored, false), Cross));
    pad.Button(0, false);
    // Back (button 8 of the twelve) is Select only when it's set to be
    pad.Button(8, true);
    CHECK(!Has(Read(pad.gamepad, b, 0, false), Select));
    CHECK(Has(Read(pad.gamepad, b, 0, true), Select));
    pad.Button(8, false);
}

void Keys()
{
    VirtualPad named(12, 4, 1, 0, 0);
    std::string why;
    CHECK(named.Open(&why));
    if (named.gamepad != nullptr)
    {
        CHECK(ControllerKey(named.gamepad) == "name_test_pad__generic");
    }
}
}

int main()
{
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (!SDL_Init(SDL_INIT_GAMEPAD))
    {
        std::printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    Names();
    Defaults();
    Rebinding();
    Files();
    GenericJoystick();
    TriggerAxes();
    Sticks();
    IgnoredAndBack();
    Keys();
    SDL_Quit();
    if (g_failures != 0)
    {
        std::printf("%d checks failed\n", g_failures);
        return 1;
    }
    std::printf("pad_map: all checks passed\n");
    return 0;
}
