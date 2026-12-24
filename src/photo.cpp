// Photo mode (photo.h)
#include "photo.h"

#include "comfort.h"
#include "comfort_world.h"
#include "controls.h"
#include "hud.h"
#include "mod_settings.h"
#include "modern_camera.h"
#include "native_settings.h"
#include "original.h"
#include "photo_camera.h"

#include "ps2/iop.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <string>

namespace Photo
{
namespace
{
using Clock = std::chrono::steady_clock;

// --- the numbers ----------------------------------------------------------------------------------------------------------------
// The camera's speed for each choice of the speed row, in the room's units a second (a character is about 170 units tall, so
// Normal crosses a room in a few seconds)
const char* const Speeds[] = {"Slow", "Normal", "Fast", nullptr};
constexpr float UnitsASecond[] = {150.0f, 400.0f, 1000.0f};
constexpr int NormalSpeed = 1;
// How fast a stick pushed all the way turns the view (degrees a second), and how far a pixel of mouse motion turns it
constexpr float StickTurn = 110.0f;
constexpr float MouseTurn = 0.12f;
// A stick pushed less than this far counts as at rest (a gamepad's stick is seldom exactly in the middle)
constexpr float StickRest = 0.2f;
// The zoom: degrees of field of view a second while its button is held, and for each line the wheel turns
constexpr float ZoomASecond = 30.0f;
constexpr float ZoomALine = 2.0f;
// The longest frame the camera is moved for (a frame that took longer, a hitch, must not throw the camera across the room)
constexpr float LongestFrame = 0.1f;
// How many frames photo mode waits for the pause menu to close after its button was chosen, before it gives up
constexpr int StartWaitFrames = 120;
// A picture: the frames everything drawn over it stays hidden before the picture is asked for (so the hint lines are out of the
// frame the runtime saves), and after it. The screenshot key's own numbers (src/comfort_screenshot.cpp)
constexpr int HideFrames = 8, ShowFrames = 4;
// How long "Picture saved" stays up in place of the hint lines
constexpr double NoticeSeconds = 2.0;

// The PS2 pad's buttons as ps2_read_pad gives them (ps2/runtime.h: select is bit 0 and square bit 15)
constexpr uint32_t Select = 1u << 0, Start = 1u << 3, Up = 1u << 4, Down = 1u << 6;
constexpr uint32_t L1 = 1u << 10, R1 = 1u << 11, Triangle = 1u << 12, Circle = 1u << 13, Cross = 1u << 14;

// --- the state ------------------------------------------------------------------------------------------------------------------
int g_speedRow = -1;
std::atomic<bool> g_active{false};
std::atomic<bool> g_hidesText{false};

bool g_asked = false;      // the button was chosen: photo mode starts once the pause menu has closed
int g_askedFrames = 0;     // frames waited since

Camera g_camera;
Vec3 g_home;               // the eye as photo mode started: the camera stays within reach of it
uint32_t g_heldBefore = 0; // the buttons held at the last frame, to tell a new press from one still held
Clock::time_point g_lastFrame;
bool g_hidden = false;     // the player has hidden everything drawn over the picture
bool g_hiddenBefore = false; // (the extras were already hidden as photo mode started: the recording key)

std::string g_shotPath;    // the picture being taken (empty: none)
int g_shotFrames = 0;      // frames since it was asked for
Clock::time_point g_noticeUntil;

// --- what decides whether photo mode is offered --------------------------------------------------------------------------------
// In a scenario's pause menu, in single play, and not in a scenario played as the untouched game
int Offered()
{
    return ps2_settings_in_play() != 0 && Comfort::SinglePlay() && !Mods::Original() ? 1 : 0;
}
bool OfferedRow() { return Offered() != 0; }

// The button: remembered here, and the pause menu asked to close as its own Back does. Frame starts photo mode once it has
void Ask()
{
    if (Offered() == 0)
    {
        return;
    }
    g_asked = true;
    g_askedFrames = 0;
    NativeSettings::AskLeave();
}

// --- starting and leaving -------------------------------------------------------------------------------------------------------
float SpeedNow()
{
    const int choice = g_speedRow >= 0 ? ModSettings::Choice(g_speedRow) : NormalSpeed;
    return UnitsASecond[std::clamp(choice, 0, 2)];
}

// The game's own camera now, as the free camera's start
Camera GameCamera()
{
    const Comfort::Layout& game = Comfort::Game();
    const Comfort::Vec eye = Comfort::ReadVec(game.cameraEye), look = Comfort::ReadVec(game.cameraTarget);
    return FromPose({eye.x, eye.y, eye.z}, {look.x, look.y, look.z}, Comfort::F32(game.cameraFov));
}

void HoldCamera()
{
    const Vec3 look = LookPoint(g_camera);
    const float eye[3] = {g_camera.eye.x, g_camera.eye.y, g_camera.eye.z};
    const float point[3] = {look.x, look.y, look.z};
    ModernCamera::Hold(eye, point, g_camera.fov);
}

void Begin()
{
    g_asked = false;
    g_camera = GameCamera();
    g_home = g_camera.eye;
    g_hidden = false;
    g_hiddenBefore = Hud::Hidden();
    g_shotPath.clear();
    g_lastFrame = Clock::now();
    // The game gets a still pad from here on; what is held now (the key that chose the button) is not a new press
    ps2_capture_pad(1);
    g_heldBefore = static_cast<uint32_t>(ps2_read_pad());
    g_active = true; // (from here the world is stopped and the controls are photo mode's)
    HoldCamera();
    Ps2::Log("photo: on (eye %.0f %.0f %.0f, field of view %.0f)", g_camera.eye.x, g_camera.eye.y, g_camera.eye.z, g_camera.fov);
}

void End()
{
    g_active = false;
    g_hidesText = false;
    g_shotPath.clear();
    ModernCamera::Release(); // the game's camera again (or the player's own view)
    ps2_capture_pad(0);
    Hud::SetHidden(g_hiddenBefore);
    Ps2::Log("photo: off");
}

// --- one frame of photo mode ----------------------------------------------------------------------------------------------------
// A stick's push with its rest taken out
float Push(float axis) { return std::fabs(axis) < StickRest ? 0.0f : axis; }

// What the player asks of the camera this frame, from the sticks (the gamepad's, or the keys bound to their directions), the
// mouse, the wheel and the buttons held. `dt` is the frame's length in seconds
Input ReadInput(uint32_t held, float dt)
{
    Input input;
    float leftX = 0, leftY = 0, rightX = 0, rightY = 0;
    ps2_read_sticks(&leftX, &leftY, &rightX, &rightY);
    input.forward = -Push(leftY); // (a stick pushed up reads negative)
    input.right = Push(leftX);
    input.turn = Push(rightX) * StickTurn * dt;
    input.tilt = Push(rightY) * StickTurn * dt; // (pushed down looks down, as the game's own camera stick does)
    float mouseX = 0, mouseY = 0;
    if (ps2_take_mouse_motion(&mouseX, &mouseY) != 0)
    {
        input.turn += mouseX * MouseTurn;
        input.tilt += mouseY * MouseTurn;
    }
    input.rise = ((held & R1) != 0 ? 1.0f : 0.0f) - ((held & L1) != 0 ? 1.0f : 0.0f);
    // Zooming in narrows the field of view
    input.zoom = (((held & Down) != 0 ? 1.0f : 0.0f) - ((held & Up) != 0 ? 1.0f : 0.0f)) * ZoomASecond * dt;
    float lines = 0;
    if (ps2_take_mouse_wheel(&lines) != 0)
    {
        input.zoom -= lines * ZoomALine;
    }
    return input;
}

// The picture in hand moved on a frame: hidden first, asked of the runtime, then shown again with its notice
void StepShot()
{
    g_shotFrames++;
    if (g_shotFrames == HideFrames)
    {
        ps2_screenshot(g_shotPath.c_str());
        Ps2::Log("photo: picture %s.png", g_shotPath.c_str());
    }
    if (g_shotFrames >= HideFrames + ShowFrames)
    {
        g_shotPath.clear();
        g_noticeUntil = Clock::now() + std::chrono::milliseconds(static_cast<int>(NoticeSeconds * 1000));
    }
}

// --- the lines saying which key does what ---------------------------------------------------------------------------------------
// What the player presses for a control now ("W/A/S/D", "Right stick", "Return"), in the style of the device used last
std::string KeyFor(const char* control)
{
    char name[48];
    return ps2_control_name(control, ps2_prompt_style(), name, sizeof(name)) > 0 ? std::string(name) : std::string("-");
}

// Two short lines in a box at the picture's bottom, in the game's font: the camera's controls, then what the buttons do. Run by
// the HUD's frame (src/hud.h), which leaves everything out while hidden, so the lines are never in a picture taken
void Draw(Ps2Cpu* c)
{
    if (!g_active)
    {
        return;
    }
    constexpr int Size = 0x10, Letter = Size / 2; // (a letter is half the font's size wide)
    constexpr int Left = 16, Top = 392, LineHeight = 20, Pad = 8;
    std::string first, second;
    if (Clock::now() < g_noticeUntil)
    {
        first = "Picture saved to Pictures/OpenOutbreak";
    }
    else
    {
        first = KeyFor("left") + " Move   " + KeyFor("right") + " or mouse Look   " + KeyFor("r1") + " Up   " + KeyFor("l1") + " Down";
        second = KeyFor("circle") + " Take picture   " + KeyFor("triangle") + " Hide text   " + KeyFor("cross") + " Leave";
    }
    const int letters = static_cast<int>(std::max(first.size(), second.size()));
    const int bottom = Top + (second.empty() ? 1 : 2) * LineHeight + Pad;
    Hud::Box(c, Left - Pad, Top - Pad / 2, Left + letters * Letter + Pad, bottom, Hud::Rgb(8, 14, 32, 0x50));
    Hud::Text(c, Left, Top, Hud::Rgb(230, 230, 230), first, Size);
    if (!second.empty())
    {
        Hud::Text(c, Left, Top + LineHeight, Hud::Rgb(230, 230, 230), second, Size);
    }
}
}

void AddSettings()
{
    g_speedRow = ModSettings::Add({"Comfort", "Photo mode", "Photo mode camera speed", "How fast the free camera flies", Speeds,
                                   NormalSpeed, nullptr, nullptr, OfferedRow});
    Hud::Add(Draw);
}

void AddActions(std::vector<Ps2GameAction>& actions)
{
    // (in the speed row's group, so the two sit under one "Photo mode" heading at the end of the Comfort tab)
    actions.push_back({"Comfort", "Photo mode", "Start photo mode", nullptr, Ask,
                       "Stops the game and frees the camera to take pictures", Offered});
}

bool Active() { return g_active.load(); }

bool HidesText() { return g_hidesText.load(); }

void Frame(Ps2Cpu*)
{
    if (!g_active)
    {
        if (!g_asked)
        {
            return;
        }
        // Asked for: wait for the pause menu to close and play to be back, then start. Not in a scenario that is the untouched
        // game or in network play (the button is not offered there; this is the backstop)
        if (Mods::Original() || !Comfort::SinglePlay() || ++g_askedFrames > StartWaitFrames)
        {
            g_asked = false;
            Ps2::Log("photo: not started (the game did not go back to play)");
            return;
        }
        if (!NativeSettings::Open() && BiohazardControls::InPlay())
        {
            Begin();
        }
        return;
    }
    // Play went away under it (a scene, a screen, the scenario's end), or the gate came on: photo mode is over
    if (Mods::Original() || !BiohazardControls::InPhotoMode())
    {
        End();
        return;
    }

    const Clock::time_point now = Clock::now();
    const float dt = std::min(std::chrono::duration<float>(now - g_lastFrame).count(), LongestFrame);
    g_lastFrame = now;

    // The buttons: held ones move and zoom, new presses take the picture, hide the text and leave
    const uint32_t held = static_cast<uint32_t>(ps2_read_pad());
    const uint32_t pressed = held & ~g_heldBefore;
    g_heldBefore = held;
    if ((pressed & (Cross | Start | Select)) != 0)
    {
        End();
        return;
    }
    if ((pressed & Triangle) != 0)
    {
        g_hidden = !g_hidden;
    }
    if ((pressed & Circle) != 0 && g_shotPath.empty())
    {
        g_shotPath = Comfort::NewPicturePath();
        g_shotFrames = 0;
    }

    Step(g_camera, ReadInput(held, dt), SpeedNow() * dt, g_home);
    HoldCamera();

    if (!g_shotPath.empty())
    {
        StepShot();
    }
    // Everything drawn over the picture is out while the player has hidden it or a picture is being taken
    const bool hide = g_hidden || !g_shotPath.empty();
    g_hidesText = hide;
    Hud::SetHidden(hide || g_hiddenBefore);
}
}
