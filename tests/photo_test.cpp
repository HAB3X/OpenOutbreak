// Photo mode (src/photo.h) driven frame by frame without a game: its button is offered only in a single-play scenario's pause menu
// and never under the Original gate; chosen, it closes the pause menu and starts once play is back; the camera is held and moved by
// the sticks, the mouse and the buttons; a picture is taken with everything over it hidden; the text can be hidden; leaving hands
// the camera and the pad back. Prints one line and returns nonzero on a failure.
#include "photo.h"

#include "comfort.h"
#include "comfort_world.h"
#include "controls.h"
#include "hud.h"
#include "mod_settings.h"
#include "modern_camera.h"
#include "native_settings.h"
#include "original.h"

#include "ps2/iop.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

// --- the game's side, stood in for ---------------------------------------------------------------------------------------------
u8* ps2_mem = nullptr;

// The game's own camera: at (0, 100, 0) looking along +z, 50 degrees
static const Comfort::Layout g_game = {.cameraEye = 0x10, .cameraTarget = 0x20, .cameraFov = 0x30};
static bool g_single = true;
namespace Comfort
{
const Layout& Game() { return g_game; }
bool SinglePlay() { return g_single; }
Vec ReadVec(uint32_t address) { return address == 0x10 ? Vec{0, 100, 0} : Vec{0, 100, 300}; }
float F32(uint32_t) { return 50.0f; }
std::string NewPicturePath() { return "/pictures/test-1"; }
}

// The pause settings: up or not, and whether they were asked to close
static bool g_settingsOpen = false, g_leaveAsked = false;
namespace NativeSettings
{
bool Open() { return g_settingsOpen; }
void AskLeave() { g_leaveAsked = true; }
}

// The controls' mode: play is under photo mode unless a scene took over
static bool g_playUp = true;
namespace BiohazardControls
{
bool InPlay() { return g_playUp && !Photo::Active(); }
bool InPhotoMode() { return g_playUp && Photo::Active(); }
}

// The camera held, and the HUD
static bool g_held = false;
static float g_eye[3], g_look[3], g_fov = 0;
namespace ModernCamera
{
void Hold(const float (&eye)[3], const float (&look)[3], float fov)
{
    g_held = true;
    for (int i = 0; i < 3; i++)
    {
        g_eye[i] = eye[i];
        g_look[i] = look[i];
    }
    g_fov = fov;
}
void Release() { g_held = false; }
}
static bool g_hudHidden = false;
static std::vector<Hud::Draw> g_draws;
static std::vector<std::string> g_texts;
namespace Hud
{
void Add(Draw draw, Place) { g_draws.push_back(draw); }
void SetHidden(bool hidden) { g_hudHidden = hidden; }
bool Hidden() { return g_hudHidden; }
void Box(Ps2Cpu*, int, int, int, int, uint32_t) {}
void Text(Ps2Cpu*, int, int, uint32_t, const std::string& text, int) { g_texts.push_back(text); }
}
namespace Ps2
{
void Log(const char*, ...) {}
}

// The runtime: the pad, the sticks, the mouse, the picture
static int g_inPlaySettings = 1, g_captured = 0;
static uint32_t g_pad = 0;
static float g_leftX = 0, g_leftY = 0, g_rightX = 0, g_rightY = 0, g_mouseX = 0, g_wheel = 0;
static std::vector<std::string> g_pictures;
static bool g_pictureWhileShown = false;
extern "C"
{
int ps2_settings_in_play(void) { return g_inPlaySettings; }
void ps2_capture_pad(int on) { g_captured = on; }
int ps2_read_pad(void) { return static_cast<int>(g_pad); }
void ps2_read_sticks(float* leftX, float* leftY, float* rightX, float* rightY)
{
    *leftX = g_leftX;
    *leftY = g_leftY;
    *rightX = g_rightX;
    *rightY = g_rightY;
}
int ps2_take_mouse_motion(float* dx, float* dy)
{
    *dx = g_mouseX;
    *dy = 0;
    const bool moved = g_mouseX != 0;
    g_mouseX = 0;
    return moved ? 1 : 0;
}
int ps2_take_mouse_wheel(float* lines)
{
    *lines = g_wheel;
    const bool turned = g_wheel != 0;
    g_wheel = 0;
    return turned ? 1 : 0;
}
void ps2_screenshot(const char* path)
{
    g_pictures.push_back(path);
    g_pictureWhileShown = g_pictureWhileShown || !g_hudHidden;
}
int ps2_prompt_style(void) { return 0; }
int ps2_control_name(const char* control, int, char* out, int size)
{
    return std::snprintf(out, static_cast<size_t>(size), "[%s]", control);
}
}

constexpr uint32_t Start = 1u << 3, Up = 1u << 4, R1 = 1u << 11, Triangle = 1u << 12, Circle = 1u << 13, Cross = 1u << 14;

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition);   \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

// One frame of the game: photo mode's, then the HUD's draws unless hidden (as src/hud.cpp does)
static void Frame()
{
    Ps2Cpu cpu = {};
    Photo::Frame(&cpu);
    g_texts.clear();
    if (!g_hudHidden)
    {
        for (Hud::Draw draw : g_draws)
        {
            draw(&cpu);
        }
    }
}

int main()
{
    Photo::AddSettings();
    std::vector<Ps2GameAction> actions;
    Photo::AddActions(actions);
    CHECK(actions.size() == 1 && actions[0].visible != nullptr && actions[0].description != nullptr);
    const Ps2GameAction& button = actions[0];
    const std::vector<Ps2GameSetting> settings = ModSettings::Settings(nullptr, 0);
    const size_t speed = static_cast<size_t>(ModSettings::Find("Comfort", "Photo mode camera speed"));

    // Where the button is offered: a single-play scenario's pause menu only, and never in a scenario played as the untouched game
    CHECK(button.visible() != 0 && settings[speed].visible() != 0);
    g_inPlaySettings = 0; // the main menu's options
    CHECK(button.visible() == 0 && settings[speed].visible() == 0);
    g_inPlaySettings = 1;
    g_single = false; // network play
    CHECK(button.visible() == 0);
    g_single = true;
    Mods::SetOriginal(true);
    CHECK(button.visible() == 0 && settings[speed].visible() == 0);
    // (chosen all the same: nothing starts)
    button.run();
    Frame();
    CHECK(!Photo::Active() && !g_leaveAsked);
    Mods::SetOriginal(false);

    // Chosen in the pause menu: the menu is asked to close; nothing starts while it is still up
    g_settingsOpen = true;
    g_playUp = false; // (the pause is no play)
    button.run();
    CHECK(g_leaveAsked);
    Frame();
    CHECK(!Photo::Active() && !g_held && g_captured == 0);

    // The menu closed and play is back: photo mode starts from the game's own camera, the pad held still for the game
    g_settingsOpen = false;
    g_playUp = true;
    g_pad = Circle; // (the key that chose the button is still down: it must not take a picture)
    Frame();
    CHECK(Photo::Active() && g_held && g_captured == 1);
    CHECK(std::fabs(g_eye[0]) < 0.01f && std::fabs(g_eye[1] - 100) < 0.01f && std::fabs(g_fov - 50) < 0.01f);
    CHECK(g_look[2] > g_eye[2]); // (it looks along +z as the game's camera did)
    Frame();
    CHECK(g_pictures.empty());
    g_pad = 0;
    Frame();
    // The lines saying which key does what are up, with the player's own keys in them
    CHECK(g_texts.size() == 2 && g_texts[0].find("[left] Move") != std::string::npos &&
          g_texts[1].find("[circle] Take picture") != std::string::npos && g_texts[1].find("[cross] Leave") != std::string::npos);

    // The left stick pushed up flies it forward (+z here); R1 raises it; the mouse turns it; the wheel and the d-pad zoom
    g_leftY = -1;
    Frame();
    CHECK(g_eye[2] > 0.0f && std::fabs(g_eye[0]) < 0.01f);
    g_leftY = 0;
    const float heightBefore = g_eye[1];
    g_pad = R1;
    Frame();
    CHECK(g_eye[1] > heightBefore);
    g_pad = 0;
    g_mouseX = 200; // to the right: the view swings toward -x (the camera's right when it faces +z)
    Frame();
    CHECK(g_look[0] - g_eye[0] < -1.0f);
    g_wheel = 5; // away from the player: zoom in
    Frame();
    CHECK(g_fov < 50.0f);
    const float fovBefore = g_fov;
    g_pad = Up;
    Frame();
    CHECK(g_fov < fovBefore);
    g_pad = 0;
    // A stick barely off its middle does nothing
    const float zBefore = g_eye[2];
    g_leftY = -0.1f;
    Frame();
    CHECK(g_eye[2] == zBefore);
    g_leftY = 0;

    // A picture: everything drawn over it is hidden first, the runtime is asked once, then the lines come back with a notice
    g_pad = Circle;
    Frame();
    g_pad = 0;
    CHECK(g_hudHidden && Photo::HidesText() && g_pictures.empty());
    for (int frame = 0; frame < 20; frame++)
    {
        Frame();
    }
    CHECK(g_pictures.size() == 1 && g_pictures[0] == "/pictures/test-1" && !g_pictureWhileShown);
    CHECK(!g_hudHidden && !Photo::HidesText());
    CHECK(g_texts.size() == 1 && g_texts[0].find("Picture saved") != std::string::npos);

    // Hide: the text is out until it is pressed again
    g_pad = Triangle;
    Frame();
    g_pad = 0;
    Frame();
    CHECK(g_hudHidden && Photo::HidesText() && g_texts.empty());
    g_pad = Triangle;
    Frame();
    g_pad = 0;
    CHECK(!g_hudHidden && !Photo::HidesText());

    // Leave: the camera and the pad are handed back
    g_pad = Cross;
    Frame();
    g_pad = 0;
    CHECK(!Photo::Active() && !g_held && g_captured == 0 && !g_hudHidden);
    Frame();
    CHECK(g_texts.empty());

    // Started again, then play goes away under it (a scene): it ends by itself
    button.run();
    Frame();
    CHECK(Photo::Active());
    g_playUp = false;
    Frame();
    CHECK(!Photo::Active() && !g_held && g_captured == 0);
    g_playUp = true;

    // Chosen, but the game never goes back to play: it gives up and does not start minutes later
    g_settingsOpen = true;
    button.run();
    for (int frame = 0; frame < 200; frame++)
    {
        Frame();
    }
    g_settingsOpen = false;
    Frame();
    CHECK(!Photo::Active());

    // START leaves too
    button.run();
    Frame();
    CHECK(Photo::Active());
    Frame();
    g_pad = Start;
    Frame();
    CHECK(!Photo::Active());

    std::printf("photo mode: %s\n", g_failures == 0 ? "passed" : "FAILED");
    return g_failures == 0 ? 0 : 1;
}
