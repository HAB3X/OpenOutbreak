// The window and the picture's way to it. The GS draws on the GPU (the hardware layer's renderer, hw/hw/hwgs.h) at a multiple of
// the PS2's resolution, on the render thread; at each vblank the render thread copies the shown picture into one of three slots
// for the window, and the main thread draws the newest one over the window when it can. The drawing is a presenter's
// (presenter.h): OpenGL's for the OpenGL renderer and the software GS, Metal's for the Metal renderer. Snapshots read the
// picture back. The software GS (the PS2's own rules at its resolution) is still there: --gs software or $PS2_GS=software, and
// whenever there's no GPU renderer or no render thread.
//
// The PC menus' display settings are kept here and in graphics.txt: the window's size or fullscreen, the GPU's internal
// resolution, the textures' filtering and upscale, anti-aliasing (FXAA on the picture shown, or supersampling: the internal
// resolution 2 or 4 times higher, up to 8 times the PS2's), the CRT filter and v-sync (the presenter's, from the Twinsanity
// port's graphics/display.cpp and ui/crtfilter.cpp). The menus' overlay is drawn over the picture (ui/menus.h).
//
// Widescreen, for a game that has it (Ps2GameInfo::widescreen): the picture shown 16:9, the game's 3D drawn wider by the game
// itself (ps2_widescreen) and its 2D squeezed into the middle 4:3 by the GS (hw/gs/gs.h's SetWidescreen). Each copy handed to
// the window says which it was drawn for, so a picture is shown at the shape it was drawn at whenever the setting changes.
#include "runtime.h"

#include "adaptive_vsync.h"
#include "presenter.h"
#include "ps2/runtime.h"

#include "../../hw/gs/gs.h"
#include "../../hw/hw/hwgs.h"
#include "../../hw/native.h"
#include "../../hw/png.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <map>
#include <vector>
#include <mutex>

namespace NativeGraphics
{
Hardware& GetHardware() { return Ps2::Hw(); }
}

namespace Native
{
std::string SettingsFolder() { return Ps2::g_options.settingsDir; }
}

namespace Ps2
{
extern const Ps2GameInfo* g_game;

namespace
{
SDL_Window* g_window = nullptr;
// The window's drawing (null: no window and no GPU renderer)
std::unique_ptr<Presenter> g_presenter;
// The picture the presenter has in use: none, a slot's copy, or the software GS's pixels
enum class InUse
{
    None,
    Slot,
    Pixels,
};
InUse g_inUse = InUse::None;

// The display settings (graphics.txt): the window's size in points, fullscreen, the textures' filtering (0 the game's, 1
// bilinear, 2 trilinear), anti-aliasing (0 off, 1 FXAA, 2 and 3 supersampling 2x and 4x, 4 SMAA), the CRT filter, v-sync (0 off, 1 on,
// 2 adaptive: in step with the screen, a late picture shown at once)
int g_windowWidth = 0, g_windowHeight = 0;
bool g_fullscreen = false;
int g_filtering = 0;
int g_antiAliasing = 0;
constexpr int AntiAliasingSmaa = 4;
bool g_crt = false;
// The picture's shape, for a game that has widescreen: 0 the TV's 4:3, 1 16:9, 2 21:9, 3 32:9, 4 the window's own shape; and
// the picture's width over 4:3's (the factor, 1 for 4:3), both read from the game's side (ps2_widescreen, ps2_widescreen_factor)
std::atomic<int> g_aspect{0};
std::atomic<float> g_factor{1.0f};
// Where the game's HUD in play stands in a wide picture: 0 together in the middle 4:3, 1 at the picture's edges
std::atomic<int> g_hudPlacement{0};
// Internal resolution matched to the picture's size in the window (Auto), else the multiple of the PS2's chosen
bool g_autoScale = false;
// (set from the game's side by its own screens, read here; the mode the presenter has been given is g_vsyncGiven)
std::atomic<int> g_vsync{1};
int g_vsyncGiven = 1;
// Adaptive v-sync made by the presenter (OpenGL's swap interval -1), else by this file from the pictures' times
bool g_nativeAdaptive = false;
AdaptiveVsync g_adaptive;
bool g_shownInStep = true;
// In-between frames (interpolate_shaders.h): wanted; when the picture in use came (seconds, the steady clock's) and the time a picture
// takes (smoothed); when the window last showed a frame; the display's refresh rate (read again every half second), and whether
// the presenter has been told they are on
std::atomic<bool> g_inBetween{false};
double g_pictureTime = 0.0;
double g_pictureGap = 1.0 / 30.0;
double g_lastPresent = 0.0;
double g_forcedPhase = -1.0;
std::atomic<int64_t> g_testWindowSize{0};
double g_refreshRate = 60.0;
double g_refreshRead = -1.0;
bool g_inBetweenOn = false;
double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
// Fullscreen exclusive (the display's mode set for the window) rather than borderless; the picture's scaling (presenter.h's
// PictureScaling) and look: brightness and gamma as the menus' choices (0-10: 50-150%, 0.6-1.6), the colour filter, Reduce
// Flashing
bool g_exclusive = false;
int g_scaling = 0;
// How the picture fills the window: 0 fit, 1 fill, 2 stretch (runtime.h's DisplaySetting::Fit)
std::atomic<int> g_fit{0};
int g_brightness = 5;
int g_gamma = 4;
int g_colourFilter = 0;
bool g_reduceFlashing = false;
constexpr int DefaultBrightness = 5;
constexpr int DefaultGamma = 4;
// Reduce Flashing's most a pixel brightens a frame shown: from black to white in about a third of a second at 30 frames
constexpr float FlashStep = 0.1f;
// The window's sizes the menus offer
constexpr int WindowSizes[][2] = {{960, 720}, {1280, 960}, {1600, 1200}, {1920, 1440}, {1280, 720}, {1920, 1080}};

// The three copies of the shown picture the render thread hands over: the one the window draws (busy), the newest one made
// (ready) and one to make the next into. A copy's fences: the render thread's after its copy (the window waits for it), the
// window's after drawing it (the render thread waits for it before it copies into it again)
struct Slot
{
    NativeGraphics::ShownTexture shown = {};
    void* drawn = nullptr;
    // The picture's width over 4:3's it was drawn for
    float factor = 1.0f;
};
std::mutex g_slotLock;
Slot g_slots[3];
int g_ready = -1;
// The copy the window drew last (kept for drawing again under the PC menus while the game is paused: the render thread
// copies into the third)
int g_shown = -1;
// The shape (the factor) the picture the presenter has in use was drawn for
float g_inUseFactor = 1.0f;

// The renderer and scale a game has unless its player chooses others: its own (Ps2GameInfo::gsRenderer, gsScale), else the
// runtime's (OpenGL at 3x)
std::string DefaultRenderer()
{
    if (g_game == nullptr || g_game->gsRenderer == nullptr)
    {
        return "hardware";
    }
    const std::string renderer = g_game->gsRenderer;
    if (renderer != "hardware" && renderer != "metal" && renderer != "vulkan" && renderer != "software")
    {
        Fatal("Ps2GameInfo::gsRenderer is \"%s\": hardware, metal, vulkan or software", renderer.c_str());
    }
    return renderer;
}

int DefaultScale() { return g_game != nullptr && g_game->gsScale > 0 ? std::clamp(g_game->gsScale, 1, 8) : 3; }

// Widescreen: whether the game has it, and on until the player chooses (the game's own default)
bool WidescreenOffered() { return g_game != nullptr && g_game->widescreen != 0; }
bool DefaultWidescreen() { return g_game != nullptr && g_game->widescreen == PS2_WIDESCREEN_ON; }
// The window's size by default: the TV's shape, or 16:9
constexpr int DefaultWindowWidth = 1280;
int DefaultWindowHeight() { return DefaultWidescreen() ? 720 : 960; }

// graphics.txt's renderer and scale as read (the options may say otherwise for this run: those are written back)
std::string g_fileRenderer;
int g_fileScale = 0;
int g_fileUpscale = 0;
// graphics.txt's form: 2 since a game can have defaults of its own (a file without it is older)
constexpr int GraphicsVersion = 2;

void WriteGraphicsSettings()
{
    std::error_code ec;
    std::filesystem::create_directories(g_options.settingsDir, ec);
    std::ofstream out(g_options.settingsDir + "/graphics.txt");
    out << "# The picture (the PC menus' Display tab changes these). renderer: metal (the GPU draws the PS2's graphics through\n"
           "# Metal), vulkan (through Vulkan: a build with it only; it is not the default, and OpenGL draws where there is no\n"
           "# Vulkan, the card stops answering or the Vulkan device can't start), hardware (the same through OpenGL) or software (the PS2's own rules, at its resolution; slower). This game's\n"
           "# own: " << DefaultRenderer() << ". --gs, $PS2_GS override it\n"
           "renderer = " << g_fileRenderer << "\n"
           "# The GPU's resolution, 1-8 times the PS2's, or 0: Auto, matched to the picture's size in the window (this game's own: "
        << DefaultScale() << "; --scale, $PS2_GS_SCALE)\n"
           "scale = " << (g_autoScale ? 0 : g_fileScale) << "\n"
           "# The game's textures made smoother on the GPU: 0 (off), 2 or 4 times their size (--texture-upscale, "
           "$PS2_TEXTURE_UPSCALE)\n"
           "texture_upscale = " << g_fileUpscale << "\n"
           "# The textures' filtering: 0 the game's own, 1 bilinear, 2 trilinear (and anisotropic)\n"
           "filtering = " << g_filtering << "\n"
           "# Anti-aliasing: 0 off, 1 FXAA, 2 or 3 supersampling (the GPU's resolution 2 or 4 times higher, up to 8x), 4 SMAA\n"
           "anti_aliasing = " << g_antiAliasing << "\n"
           "# The CRT filter (scanlines): 0 off, 1 on\n"
           "crt = " << (g_crt ? 1 : 0) << "\n"
           "# V-sync: 0 off, 1 on, 2 adaptive (in step with the screen; a picture that comes late is shown at once)\n"
           "vsync = " << g_vsync.load() << "\n";
    if (WidescreenOffered())
    {
        out << "# The picture's shape: 0 the TV's 4:3, 1 16:9, 2 21:9, 3 32:9, 4 the window's own (the view wider, the menus and text\n"
               "# keeping their shape; this game's own: " << (DefaultWidescreen() ? 1 : 0) << ")\n"
               "widescreen = " << g_aspect << "\n"
               "# The game's HUD in play in a wide picture: 0 together in the middle 4:3, 1 at the picture's edges\n"
               "hud_placement = " << g_hudPlacement << "\n";
    }
    out << "# The picture's scaling into the window: 0 smooth, 1 sharp (whole pixels, their edges smoothed), 2 pixelated\n"
           "scaling = " << g_scaling << "\n"
           "# The picture's fit when its shape and the window's differ: 0 fit (all of it, bars at the sides), 1 fill (the window\n"
           "# full, the edges cropped), 2 stretch (the window full, the shape changed)\n"
           "fit = " << g_fit.load() << "\n"
           "# In-between frames: 0 off, 1 on (a display much faster than the game's pictures shows frames between them: 120 or 144 Hz)\n"
           "in_between = " << (g_inBetween.load() ? 1 : 0) << "\n"
           "# Brightness in percent (50-150) and gamma (0.6-1.6, 1 the game's own)\n"
           "brightness = " << 50 + g_brightness * 10 << "\n"
           "gamma = " << (6 + g_gamma) / 10 << "." << (6 + g_gamma) % 10 << "\n"
           "# A colour filter for colour blindness: 0 off, 1 protanopia, 2 deuteranopia, 3 tritanopia\n"
           "colour_filter = " << g_colourFilter << "\n"
           "# Reduce Flashing: 0 off, 1 sudden bright flashes fade in over a third of a second\n"
           "reduce_flashing = " << (g_reduceFlashing ? 1 : 0) << "\n"
           "# The window: its size in points, fullscreen (0 or 1; Cmd+F or Alt+Enter switch) and how: 0 borderless over the\n"
           "# desktop, 1 exclusive (the display's own mode)\n"
           "window = " << g_windowWidth << "x" << g_windowHeight << "\n"
           "fullscreen = " << (g_fullscreen ? 1 : 0) << "\n"
           "exclusive_fullscreen = " << (g_exclusive ? 1 : 0) << "\n"
           "# This file's form\n"
           "version = " << GraphicsVersion << "\n";
}

// A file from before games had defaults of their own wrote the runtime's renderer and scale whatever the player chose (the
// menus have no renderer, and 3x was the default): those are taken as not chosen, so the game's own apply (logged)
void ForgetOldDefaults(std::map<std::string, std::string>& file)
{
    auto version = file.find("version");
    if (file.empty() || (version != file.end() && atoi(version->second.c_str()) >= GraphicsVersion))
    {
        return;
    }
    for (const auto& [key, old] : {std::pair<const char*, const char*>{"renderer", "hardware"}, {"scale", "3"}})
    {
        auto found = file.find(key);
        if (found != file.end() && found->second == old)
        {
            file.erase(found);
            Log("graphics: graphics.txt's %s = %s was the old default: the game's own now", key, old);
        }
    }
}

// The settings folder's graphics.txt (written with the defaults the first time): name = value lines
std::map<std::string, std::string> ReadGraphicsSettings()
{
    std::map<std::string, std::string> values;
    std::string path = g_options.settingsDir + "/graphics.txt";
    std::ifstream in(path);
    if (!in)
    {
        WriteGraphicsSettings();
        return values;
    }
    std::string line;
    while (std::getline(in, line))
    {
        size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos)
        {
            continue;
        }
        auto trim = [](std::string text) {
            text.erase(0, text.find_first_not_of(" \t\r"));
            text.erase(text.find_last_not_of(" \t\r") + 1);
            return text;
        };
        values[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return values;
}

// The option's value, or $NAME's, or graphics.txt's, or the default
std::string Setting(const char* name, const std::map<std::string, std::string>& file, const char* key, const char* otherwise)
{
    const char* value = getenv(name);
    if (value != nullptr && *value != 0)
    {
        return value;
    }
    auto found = file.find(key);
    return found != file.end() ? found->second : otherwise;
}

// The GPU's resolution with supersampling's
int EffectiveScale() { return std::min(8, g_options.gsScale * (g_antiAliasing == 2 ? 2 : g_antiAliasing == 3 ? 4 : 1)); }

// The picture's place in a window of these pixels: its shape (4:3, or the factor times 4:3's width), by the fit: letterboxed (all of
// it, bars where the shapes differ), filling the window (the picture's edges beyond it, cropped) or stretched to the window's shape
SDL_FRect PictureRect(int width, int height, float factor)
{
    const float shapeWidth = 640.0f * factor;
    if (g_fit == 2)
    {
        return {0, 0, static_cast<float>(width), static_cast<float>(height)};
    }
    const float across = width / shapeWidth, down = height / 480.0f;
    float scale = g_fit == 1 ? std::max(across, down) : std::min(across, down);
    return {(width - shapeWidth * scale) / 2, (height - 480 * scale) / 2, shapeWidth * scale, 480 * scale};
}

// The internal resolution Auto asks for: the picture's lines in the window over the PS2's 448 lines, rounded up
int AutoScale()
{
    int width = 0, height = 0;
    if (g_window == nullptr || g_options.headless)
    {
        return std::clamp(g_options.gsScale, 1, 8);
    }
    SDL_GetWindowSizeInPixels(g_window, &width, &height);
    const SDL_FRect place = PictureRect(width, height, g_factor);
    return std::clamp(static_cast<int>(std::ceil(place.h / 448.0f)), 1, 8);
}

// A new picture came: the time it takes between pictures, smoothed
void NotePictureCame()
{
    const double now = Now();
    const double gap = now - g_pictureTime;
    if (gap > 0.004 && gap < 0.25)
    {
        g_pictureGap = g_pictureGap * 0.7 + gap * 0.3;
    }
    g_pictureTime = now;
}

// The display's refresh rate (Hz), read again every half second
double RefreshRate()
{
    const double now = Now();
    if (g_window != nullptr && (g_refreshRead < 0.0 || now - g_refreshRead > 0.5))
    {
        const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(g_window));
        g_refreshRate = mode != nullptr && mode->refresh_rate > 1.0f ? mode->refresh_rate : 60.0;
        g_refreshRead = now;
    }
    return g_refreshRate;
}

// In-between frames shown: switched on, the GPU's pictures in a window, and a display that shows at least 1.8 frames of each picture
bool InBetweenActive()
{
    if (g_inBetween && g_forcedPhase >= 0.0 && g_window != nullptr && g_options.gs != 0)
    {
        return true;
    }
    if (!g_inBetween || g_window == nullptr || g_options.headless || g_options.gs == 0)
    {
        return false;
    }
    return RefreshRate() * g_pictureGap >= 1.8;
}

// The presenter told when in-between frames start and stop being shown
void ApplyInBetween()
{
    const bool active = InBetweenActive();
    if (active != g_inBetweenOn && g_presenter != nullptr)
    {
        g_inBetweenOn = active;
        g_presenter->SetInBetween(active);
    }
}

// The picture to draw made the presenter's: the newest copy (it becomes the shown one), else the shown one again when asked to
// redraw, else the pixels given, else the pixels drawn last when asked to redraw. False when there's nothing (new) to draw; the
// slot drawn (-1: none)
bool TakePicture(const Gs::DisplayImage* image, bool redraw, int* slot)
{
    *slot = -1;
    {
        std::lock_guard<std::mutex> lock(g_slotLock);
        if (g_ready >= 0)
        {
            g_shown = g_ready;
            g_ready = -1;
            *slot = g_shown;
            NotePictureCame();
        }
        else if (redraw && g_shown >= 0 && (image == nullptr || image->width == 0))
        {
            *slot = g_shown;
        }
    }
    if (*slot >= 0)
    {
        g_presenter->UseShown(g_slots[*slot].shown);
        g_inUse = InUse::Slot;
        g_inUseFactor = g_slots[*slot].factor;
        return true;
    }
    if (image != nullptr && image->width != 0)
    {
        {
            // A picture of the GS's memory now: the copies are older
            std::lock_guard<std::mutex> lock(g_slotLock);
            g_shown = -1;
        }
        g_presenter->UsePixels(*image);
        g_inUse = InUse::Pixels;
        g_inUseFactor = g_factor;
        return true;
    }
    return redraw && g_inUse == InUse::Pixels;
}

// A frame of a window of these pixels: the picture's place, its filter (the CRT filter, else FXAA, else none) and its lines
WindowFrame FrameOf(int width, int height, float pixelScale)
{
    WindowFrame frame = {};
    frame.width = width;
    frame.height = height;
    frame.pixelScale = pixelScale;
    frame.place = PictureRect(width, height, g_inUseFactor);
    frame.filter = g_crt                              ? PictureFilter::Crt
                   : g_antiAliasing == 1               ? PictureFilter::Fxaa
                   : g_antiAliasing == AntiAliasingSmaa ? PictureFilter::Smaa
                                                       : PictureFilter::Plain;
    frame.scaling = static_cast<PictureScaling>(g_scaling);
    frame.look.brightness = 0.5f + 0.1f * static_cast<float>(g_brightness);
    frame.look.power = 1.0f / (0.6f + 0.1f * static_cast<float>(g_gamma));
    frame.look.colourFilter = g_colourFilter;
    frame.look.flashStep = g_reduceFlashing ? FlashStep : 1.0f;
    // The PS2's lines: the picture's pixels less the GPU's scale (the software GS's are the PS2's own)
    u32 pictureWidth = 0, pictureHeight = 0;
    g_presenter->PictureSize(&pictureWidth, &pictureHeight);
    float scale = g_inUse == InUse::Pixels ? 1.0f : static_cast<float>(NativeGraphics::HardwareScale());
    frame.pictureLines[0] = static_cast<float>(pictureWidth) / scale;
    frame.pictureLines[1] = static_cast<float>(pictureHeight) / scale;
    // In-between frames: how far along between the picture before and this one (a picture is shown a picture's time late)
    frame.phase = g_inBetweenOn ? static_cast<float>(g_forcedPhase >= 0.0 ? g_forcedPhase : std::clamp((Now() - g_pictureTime) / g_pictureGap, 0.0, 1.0))
                                : -1.0f;
    return frame;
}

void ApplyShapeToGs();
void ApplyRenderer();

// The picture's shape for an aspect choice: its width over 4:3's, and the 2D's squeeze (its reciprocal, as the GS takes it: a
// numerator over a denominator)
struct Shape
{
    float factor;
    u32 squeezeNumerator, squeezeDenominator;
};

constexpr int AspectCount = 5;
constexpr int AspectWindow = 4;

Shape ShapeOf(int aspect)
{
    switch (aspect)
    {
    case 1: return {4.0f / 3.0f, 3, 4};
    case 2: return {7.0f / 4.0f, 4, 7};
    case 3: return {8.0f / 3.0f, 3, 8};
    case AspectWindow:
    {
        // The window's own shape (the picture's place in it at its pixels), kept between 4:3 and 4 times as wide
        int width = 0, height = 0;
        if (g_window != nullptr)
        {
            SDL_GetWindowSizeInPixels(g_window, &width, &height);
        }
        const float shape = width > 0 && height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 16.0f / 9.0f;
        const float factor = std::clamp(shape * 3.0f / 4.0f, 1.0f, 4.0f);
        return {factor, 1024, static_cast<u32>(std::lround(1024.0 * factor))};
    }
    default: return {1.0f, 1, 1};
    }
}

// What follows the window's size: the picture's shape when it is the window's own, and Auto's internal resolution, each only
// after the size has stayed as it is for a moment (a window being dragged changes it every frame)
void FollowWindow()
{
    if (g_window == nullptr || (g_aspect != AspectWindow && !g_autoScale))
    {
        return;
    }
    int width = 0, height = 0;
    SDL_GetWindowSizeInPixels(g_window, &width, &height);
    static int lastWidth = 0, lastHeight = 0, steady = 0;
    steady = (width == lastWidth && height == lastHeight) ? steady + 1 : 0;
    lastWidth = width;
    lastHeight = height;
    if (steady != 15)
    {
        return;
    }
    if (g_aspect == AspectWindow)
    {
        const Shape shape = ShapeOf(AspectWindow);
        if (std::fabs(shape.factor - g_factor) > 0.002f)
        {
            ApplyShapeToGs();
        }
    }
    if (g_autoScale && AutoScale() != g_options.gsScale)
    {
        g_options.gsScale = AutoScale();
        ApplyRenderer();
    }
}

// V-sync's mode given to the presenter. Adaptive is the presenter's own where it has one, else it starts in step with the screen
// and AdaptivePicture turns it off for a picture that comes late
void ApplyVsync()
{
    g_vsyncGiven = g_vsync;
    g_adaptive.Reset();
    g_nativeAdaptive = false;
    g_shownInStep = true;
    if (g_presenter == nullptr)
    {
        return;
    }
    if (g_vsync == 2)
    {
        g_nativeAdaptive = g_presenter->SetNativeAdaptiveVsync();
    }
    if (!g_nativeAdaptive)
    {
        g_presenter->SetVsync(g_vsync != 0);
    }
}

// Adaptive v-sync made here: this picture shown at once when it came late, else in step with the screen
void AdaptivePicture()
{
    if (g_vsyncGiven != 2 || g_nativeAdaptive || g_window == nullptr)
    {
        return;
    }
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(g_window));
    const double refresh = mode != nullptr && mode->refresh_rate > 1.0f ? 1.0 / mode->refresh_rate : 1.0 / 60.0;
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const bool inStep = !g_adaptive.Late(now, refresh);
    if (inStep != g_shownInStep)
    {
        g_presenter->SetVsync(inStep);
        g_shownInStep = inStep;
    }
}

// The kind of fullscreen the window was last given: true exclusive, false borderless
bool g_appliedExclusive = false;

// Fullscreen's kind for the window: exclusive at its display's own mode, else borderless over the desktop
void ApplyFullscreenMode()
{
    g_appliedExclusive = g_exclusive;
    const SDL_DisplayMode* mode = g_exclusive ? SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(g_window)) : nullptr;
    if (g_exclusive && mode == nullptr)
    {
        Log("display: no display mode for exclusive fullscreen (%s): borderless", SDL_GetError());
    }
    if (!SDL_SetWindowFullscreenMode(g_window, mode))
    {
        Log("display: fullscreen's mode not set: %s", SDL_GetError());
    }
}

// The window's mode, size and place made as the settings say. Only the main thread may do this: macOS stops the game
// with a failed assertion when another thread resizes a window (the game's own Options screens ask from the game's thread)
void ApplyWindowNow()
{
    // The kind of fullscreen is changed only while the window is not fullscreen. On macOS, SDL asked to change it under a
    // window that is fullscreen takes the window out of its fullscreen space in the middle of the move, and AppKit stops the
    // game ("NSWindowStyleMaskFullScreen cleared on a window outside of a full screen transition"). So a window that is
    // leaving fullscreen, or changing its kind, first leaves it and waits until it has.
    const bool inFullscreen = (SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN) != 0;
    if (inFullscreen && (!g_fullscreen || g_exclusive != g_appliedExclusive))
    {
        SDL_SetWindowFullscreen(g_window, false);
        SDL_SyncWindow(g_window);
    }
    ApplyFullscreenMode();
    if (!g_fullscreen)
    {
        SDL_SetWindowFullscreen(g_window, false);
        SDL_SetWindowSize(g_window, g_windowWidth, g_windowHeight);
        SDL_SetWindowPosition(g_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    else
    {
        SDL_SetWindowFullscreen(g_window, true);
    }
}

// One window change at a time. macOS takes about a second to enter or leave fullscreen, and SDL runs the main thread's
// queued calls while it waits: a second change asked for meanwhile (another press of the arrow key) ran inside the first,
// cleared the fullscreen flag in the middle of its animation, and AppKit stopped the game with an exception. A change
// asked for during one waits and is made after it; any number of them make one more round, which reads the latest settings.
void ApplyWindowOnMainThread()
{
    static bool applying = false;
    static bool again = false;
    if (g_window == nullptr || g_options.headless)
    {
        return;
    }
    if (applying)
    {
        again = true;
        return;
    }
    applying = true;
    do
    {
        again = false;
        ApplyWindowNow();
    } while (again);
    applying = false;
}

// From any thread: on the main thread at once, from another thread when the main thread next handles events (the caller
// needs no answer and the main thread may be waiting on it, so nothing here waits)
void ApplyWindow()
{
    if (SDL_IsMainThread())
    {
        ApplyWindowOnMainThread();
        return;
    }
    if (!SDL_RunOnMainThread([](void*) { ApplyWindowOnMainThread(); }, nullptr, false))
    {
        Log("display: the window's change could not be handed to the main thread: %s", SDL_GetError());
    }
}

// The GS told the shape (on its side, in its place among its work: from the game's side), and the game's own HUD placement
void ApplyShapeToGs()
{
    const Shape shape = ShapeOf(g_aspect);
    g_factor = shape.factor;
    const bool on = g_aspect != 0;
    const bool edges = g_hudPlacement != 0;
    KernelOnGameSide([=] {
        RenderCall([=] {
            Hw().gs->SetWidescreen(on, shape.squeezeNumerator, shape.squeezeDenominator);
            Hw().gs->SetHudAtEdges(edges);
        });
    });
}

// The GS told the shape from this thread (before the game runs: the render thread's start)
void SetShapeOnGs()
{
    const Shape shape = ShapeOf(g_aspect);
    g_factor = shape.factor;
    Hw().gs->SetWidescreen(g_aspect != 0, shape.squeezeNumerator, shape.squeezeDenominator);
    Hw().gs->SetHudAtEdges(g_hudPlacement != 0);
}

// Widescreen set on the GS's side, and the window made the picture's shape (its width kept)
void ApplyWidescreen()
{
    ApplyShapeToGs();
    if (!g_fullscreen && g_aspect != AspectWindow)
    {
        DisplayGet(DisplaySetting::WindowSize);
        g_windowHeight = static_cast<int>(std::lround(g_windowWidth * 3.0f / (4.0f * g_factor)));
        ApplyWindow();
    }
}

// The GS's settings changed on the GS's side (in their place among its work: from the game's side)
void ApplyRenderer()
{
    int scale = EffectiveScale();
    int filtering = g_filtering;
    int upscale = g_options.textureUpscale == 4 ? 2 : g_options.textureUpscale == 2 ? 1 : 0;
    KernelOnGameSide([=] {
        RenderCall([=] {
            NativeGraphics::HardwareSetScale(static_cast<u32>(scale));
            NativeGraphics::HardwareSetFiltering(filtering);
            NativeGraphics::HardwareSetUpscale(upscale);
        });
    });
}

// The window made for the presenter and its drawing opened (headless without --ui: no window); false when the presenter
// can't draw it
bool OpenWindow(bool hiddenWindow)
{
    if (g_options.headless && !hiddenWindow)
    {
        return g_presenter->Open(nullptr, g_vsync != 0);
    }
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | g_presenter->PrepareWindow() | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (hiddenWindow)
    {
        flags |= SDL_WINDOW_HIDDEN;
    }
    else if (g_fullscreen)
    {
        flags |= SDL_WINDOW_FULLSCREEN;
    }
    // The hidden window's size: 1280 x 960 points unless $PS2_HIDDEN_WINDOW says WIDTHxHEIGHT (pictures of the window at another shape)
    int hiddenWidth = 1280, hiddenHeight = 960;
    if (const char* size = getenv("PS2_HIDDEN_WINDOW"); hiddenWindow && size != nullptr && sscanf(size, "%dx%d", &hiddenWidth, &hiddenHeight) != 2)
    {
        hiddenWidth = 1280;
        hiddenHeight = 960;
    }
    g_window = SDL_CreateWindow(WindowTitle().c_str(), hiddenWindow ? hiddenWidth : g_windowWidth, hiddenWindow ? hiddenHeight : g_windowHeight,
                                flags);
    if (g_window != nullptr && !hiddenWindow)
    {
        SDL_DisableScreenSaver(); // a game played with a controller alone gives the system no key presses: the display must not go to sleep under it
    }
    if (g_window != nullptr && !hiddenWindow && g_exclusive)
    {
        ApplyFullscreenMode();
    }
    return g_window != nullptr && g_presenter->Open(g_window, g_vsync != 0);
}
}

void DisplayReadSettings()
{
    // The renderer: the GPU unless asked for the software GS
    g_fileRenderer = DefaultRenderer();
    g_fileScale = DefaultScale();
    g_aspect = DefaultWidescreen() ? 1 : 0;
    g_windowWidth = DefaultWindowWidth;
    g_windowHeight = DefaultWindowHeight();
    // Vulkan keeps its pipeline cache and its note about a lost graphics card in the settings folder
    NativeGraphics::VulkanSetSettingsFolder(g_options.settingsDir);
    std::map<std::string, std::string> file = ReadGraphicsSettings();
    const bool old = !file.empty() && file.find("version") == file.end();
    ForgetOldDefaults(file);
    const std::string scaleText = std::to_string(DefaultScale());
    // Vulkan came from the settings (graphics.txt or the game's own), not from --gs or $PS2_GS
    const bool rendererFromSettings = g_options.gs < 0 && std::getenv("PS2_GS") == nullptr;
    if (g_options.gs < 0)
    {
        const std::string renderer = Setting("PS2_GS", file, "renderer", DefaultRenderer().c_str());
        g_options.gs = renderer == "software" ? 0 : renderer == "metal" ? 2 : renderer == "vulkan" ? 3 : 1;
    }
    if (g_options.gsScale < 0)
    {
        g_options.gsScale = atoi(Setting("PS2_GS_SCALE", file, "scale", scaleText.c_str()).c_str());
    }
    // Scale 0 in the file is Auto; this run's --scale or $PS2_GS_SCALE (set above before the file's) is a number
    g_autoScale = g_options.gsScale == 0;
    g_options.gsScale = g_autoScale ? DefaultScale() : std::clamp(g_options.gsScale, 1, 8);
    if (g_options.textureUpscale < 0)
    {
        g_options.textureUpscale = atoi(Setting("PS2_TEXTURE_UPSCALE", file, "texture_upscale", "0").c_str());
    }
    g_options.textureUpscale = g_options.textureUpscale >= 4 ? 4 : g_options.textureUpscale >= 2 ? 2 : 0;
    const std::string fileRenderer = Setting("", file, "renderer", DefaultRenderer().c_str());
    g_fileRenderer = fileRenderer == "software" || fileRenderer == "metal" || fileRenderer == "vulkan" ? fileRenderer : "hardware";
    const int fileScale = atoi(Setting("", file, "scale", scaleText.c_str()).c_str());
    g_fileScale = fileScale == 0 ? DefaultScale() : std::clamp(fileScale, 1, 8);
    g_fileUpscale = atoi(Setting("", file, "texture_upscale", "0").c_str());
    g_filtering = std::clamp(atoi(Setting("", file, "filtering", "0").c_str()), 0, 2);
    g_antiAliasing = std::clamp(atoi(Setting("", file, "anti_aliasing", "0").c_str()), 0, AntiAliasingSmaa);
    g_crt = atoi(Setting("", file, "crt", "0").c_str()) != 0;
    g_vsync = std::clamp(atoi(Setting("", file, "vsync", "1").c_str()), 0, 2);
    g_aspect = WidescreenOffered() ? std::clamp(atoi(Setting("", file, "widescreen", DefaultWidescreen() ? "1" : "0").c_str()), 0, AspectCount - 1) : 0;
    g_hudPlacement = std::clamp(atoi(Setting("", file, "hud_placement", "0").c_str()), 0, 1);
    g_fullscreen = atoi(Setting("", file, "fullscreen", "0").c_str()) != 0;
    g_exclusive = atoi(Setting("", file, "exclusive_fullscreen", "0").c_str()) != 0;
    g_scaling = std::clamp(atoi(Setting("", file, "scaling", "0").c_str()), 0, 2);
    g_fit = std::clamp(atoi(Setting("", file, "fit", "0").c_str()), 0, 2);
    g_inBetween = atoi(Setting("", file, "in_between", "0").c_str()) != 0;
    g_brightness = std::clamp((atoi(Setting("", file, "brightness", "100").c_str()) - 50 + 5) / 10, 0, 10);
    g_gamma = std::clamp(static_cast<int>(std::lround(atof(Setting("", file, "gamma", "1.0").c_str()) * 10)) - 6, 0, 10);
    g_colourFilter = std::clamp(atoi(Setting("", file, "colour_filter", "0").c_str()), 0, 3);
    g_reduceFlashing = atoi(Setting("", file, "reduce_flashing", "0").c_str()) != 0;
    const std::string defaultWindow = std::to_string(DefaultWindowWidth) + "x" + std::to_string(DefaultWindowHeight());
    if (sscanf(Setting("", file, "window", defaultWindow.c_str()).c_str(), "%dx%d", &g_windowWidth, &g_windowHeight) != 2 ||
        g_windowWidth < 320 || g_windowHeight < 240)
    {
        g_windowWidth = DefaultWindowWidth;
        g_windowHeight = DefaultWindowHeight();
    }
    // A file from before the game had widescreen: a window of the TV's shape made widescreen's when that's on by default
    const bool widescreenAdded = WidescreenOffered() && !file.empty() && file.find("widescreen") == file.end();
    if (widescreenAdded && g_aspect == 1 && g_windowHeight == g_windowWidth * 3 / 4)
    {
        g_windowHeight = g_windowWidth * 9 / 16;
    }
    // The last run's Vulkan lost the graphics card: when Vulkan comes from the settings, this start draws with OpenGL and the settings
    // say so (Vulkan is then chosen again in the Display tab); the note is taken away. Named with --gs vulkan or $PS2_GS, it is tried
    // again and the note stays
    bool lostLastTime = false;
    std::string lostWhat;
    if (NativeGraphics::VulkanLostLastTime(g_options.settingsDir, &lostWhat))
    {
        if (rendererFromSettings && g_options.gs == 3)
        {
            Log("graphics: Vulkan lost the graphics card last time (%s): OpenGL draws; choose Vulkan again in the Display tab to try it", lostWhat.c_str());
            g_options.gs = 1;
            g_fileRenderer = "hardware";
            NativeGraphics::VulkanForgetLost(g_options.settingsDir);
            lostLastTime = true;
        }
        else if (g_options.gs == 3)
        {
            Log("graphics: Vulkan lost the graphics card last time (%s): tried again as asked", lostWhat.c_str());
        }
    }
    // Settings added since the file was written are written in with their defaults
    if (old || widescreenAdded || lostLastTime ||
        (!file.empty() && (file.find("vsync") == file.end() || file.find("reduce_flashing") == file.end())))
    {
        WriteGraphicsSettings();
    }
}

SDL_Window* DisplayOpen()
{
    DisplayReadSettings();

    // Headless, the menus' scripted pictures (--ui) are drawn in a hidden window's context, and --control's mouse and keys are
    // the hidden window's events (the window's own path: its picture's place, the mouse over it)
    bool hiddenWindow = g_options.headless && (!g_options.ui.empty() || !g_options.controlPath.empty());
    if (g_options.headless && g_options.gs == 0 && !hiddenWindow)
    {
        return nullptr;
    }
    if (g_options.headless)
    {
        // Only a hidden window for the GPU's context: no icon in the Dock, no menu bar
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    }
    if (!SDL_Init(SDL_INIT_VIDEO | (g_options.headless ? 0 : SDL_INIT_GAMEPAD)))
    {
        Log("SDL_Init: %s (running headless, the software GS drawing)", SDL_GetError());
        g_options.headless = true;
        g_options.gs = 0;
        return nullptr;
    }
    // Vulkan (docs/vulkan.md): its renderer and its own presenter draw the window. A headless run with no hidden window has no
    // window to show (a replay reads its pictures back), so a presenter that shows nothing stands in. Where there is no Vulkan
    // here (the probe says why), or its window can't be made, OpenGL draws
    if (g_options.gs == 3)
    {
        std::string summary;
        if (!NativeGraphics::VulkanProbe(&summary))
        {
            Log("graphics: no Vulkan (%s): OpenGL draws", summary.c_str());
            g_options.gs = 1;
        }
        else if (g_options.headless && !hiddenWindow)
        {
            Log("graphics: Vulkan draws this headless run (%s)", summary.c_str());
            g_presenter = MakeNullPresenter(NativeGraphics::GpuApi::Vulkan);
            g_presenter->Open(nullptr, false);
        }
        else
        {
            g_presenter = MakeVulkanPresenter();
            if (g_presenter == nullptr || !OpenWindow(hiddenWindow))
            {
                Log("graphics: the Vulkan window couldn't be made (%s): OpenGL draws", summary.c_str());
                g_options.gs = 1;
                // (the presenter first: it gives its surface back before the window goes)
                g_presenter.reset();
                if (g_window != nullptr)
                {
                    SDL_DestroyWindow(g_window);
                    g_window = nullptr;
                }
            }
        }
    }
    // Metal's presenter for the Metal renderer, OpenGL's for the rest; OpenGL's in Metal's place when there's no Apple GPU or
    // Metal's can't draw the window
    if (g_options.gs == 2)
    {
        g_presenter = MakeMetalPresenter();
        if (g_presenter == nullptr || !OpenWindow(hiddenWindow))
        {
            Log("graphics: no Metal presenter: OpenGL draws");
            g_options.gs = 1;
            g_presenter.reset();
            if (g_window != nullptr)
            {
                SDL_DestroyWindow(g_window);
                g_window = nullptr;
            }
        }
    }
    if (g_presenter == nullptr)
    {
        g_presenter = MakeGlPresenter();
        if (!OpenWindow(hiddenWindow))
        {
            Log("graphics: no window: %s", SDL_GetError());
            Fatal("no window to draw in");
        }
    }
    if (g_options.gs != 0 && !g_presenter->OpenRenderer())
    {
        g_options.gs = 0;
    }
    // (adaptive v-sync, if that is the saved choice, set now the presenter is open)
    ApplyVsync();
    return g_window;
}

void DisplayRenderThreadStart()
{
    SetShapeOnGs();
    if (g_autoScale)
    {
        g_options.gsScale = AutoScale();
    }
    if (g_presenter == nullptr)
    {
        return;
    }
    g_presenter->RenderThreadStart();
    if (g_options.gs == 0)
    {
        return;
    }
    // The presenter's own interface's renderer (Metal's for --gs metal, else OpenGL's)
    // (Vulkan's, in a replay, with whichever presenter the run has)
    const NativeGraphics::GpuApi api = g_options.gs == 3 ? NativeGraphics::GpuApi::Vulkan : g_presenter->RendererApi();
    const char* apiName = api == NativeGraphics::GpuApi::Metal ? "Metal" : api == NativeGraphics::GpuApi::Vulkan ? "Vulkan" : "OpenGL";
    if (!NativeGraphics::StartHardwareRenderer(static_cast<u32>(EffectiveScale()), api))
    {
        Log("graphics: no %s renderer: the software GS draws", apiName);
        g_options.gs = 0;
        return;
    }
    NativeGraphics::HardwareSetUpscale(g_options.textureUpscale == 4 ? 2 : g_options.textureUpscale == 2 ? 1 : 0);
    NativeGraphics::HardwareSetFiltering(g_filtering);
    Log("graphics: the GS draws on the GPU (%s) at %dx the PS2's resolution%s", apiName, g_options.gsScale,
        g_options.textureUpscale != 0 ? (", textures upscaled " + std::to_string(g_options.textureUpscale) + "x").c_str() : "");
}

void DisplayNoRenderThread()
{
    SetShapeOnGs();
    if (g_options.gs != 0)
    {
        Log("graphics: the hardware renderer needs the render thread: the software GS draws");
        g_options.gs = 0;
    }
}

bool DisplayOnGpu() { return NativeGraphics::HardwareRendererActive(); }

int DisplayCopyShown()
{
    // A slot neither the window's shown one nor the newest one
    int slot = 0;
    void* drawn = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_slotLock);
        while (slot == g_shown || slot == g_ready)
        {
            slot++;
        }
        drawn = g_slots[slot].drawn;
        g_slots[slot].drawn = nullptr;
    }
    NativeGraphics::ShownTexture shown = {};
    if (!NativeGraphics::HardwareCopyDisplay(static_cast<u32>(slot), drawn, &shown))
    {
        // (the copy's fence wasn't waited for: kept for the next copy into it)
        std::lock_guard<std::mutex> lock(g_slotLock);
        g_slots[slot].drawn = drawn;
        return -1;
    }
    std::lock_guard<std::mutex> lock(g_slotLock);
    g_slots[slot].shown = shown;
    g_slots[slot].factor = Hw().gs->widescreen() ? g_factor.load() : 1.0f;
    g_ready = slot;
    return slot;
}

void DisplayDropShown()
{
    std::lock_guard<std::mutex> lock(g_slotLock);
    g_ready = -1;
}

bool DisplayReadShown(Gs::DisplayImage& image)
{
    if (NativeGraphics::HardwareRendererActive() && NativeGraphics::HardwareReadDisplay(image))
    {
        return true;
    }
    Hw().gs->ReadDisplay(image);
    return false;
}

void DisplayPresent(const Gs::DisplayImage* image, bool redraw, SDL_FRect* pictureRect)
{
    if (g_window == nullptr || g_options.headless)
    {
        // A headless run's hidden window (--ui, --control's events) has the picture over all of it
        if (g_window != nullptr && pictureRect != nullptr)
        {
            int width = 0, height = 0;
            SDL_GetWindowSize(g_window, &width, &height);
            *pictureRect = {0, 0, static_cast<float>(width), static_cast<float>(height)};
        }
        return;
    }
    if (g_vsyncGiven != g_vsync)
    {
        ApplyVsync();
    }
    ApplyInBetween();
    int slot = -1;
    bool picture = TakePicture(image, redraw, &slot);
    if (!picture && !redraw)
    {
        return;
    }
    AdaptivePicture();
    // The TV's 4:3 in the window, letterboxed; the picture scaled smoothly (the TV's picture has no pixels of its own)
    int width = 0, height = 0, points = 0, pointsHigh = 0;
    SDL_GetWindowSizeInPixels(g_window, &width, &height);
    SDL_GetWindowSize(g_window, &points, &pointsHigh);
    float density = points > 0 ? static_cast<float>(width) / static_cast<float>(points) : 1.0f;
    FollowWindow();
    void* drawn = g_presenter->Present(FrameOf(width, height, density), picture);
    g_lastPresent = Now();
    if (slot >= 0 && drawn != nullptr)
    {
        void* old = nullptr;
        {
            std::lock_guard<std::mutex> lock(g_slotLock);
            old = g_slots[slot].drawn;
            g_slots[slot].drawn = drawn;
        }
        if (old != nullptr)
        {
            g_presenter->DropFence(old);
        }
    }
    // The mouse's place over the picture goes by the window's points, over the game's 2D: widescreen's is in the middle 4:3
    SDL_FRect dst = PictureRect(width, height, g_inUseFactor);
    if (g_inUseFactor > 1.0f)
    {
        const float middle = dst.w / g_inUseFactor;
        dst = {dst.x + (dst.w - middle) / 2, dst.y, middle, dst.h};
    }
    *pictureRect = {dst.x / density, dst.y / density, dst.w / density, dst.h / density};
}

bool DisplayShot(const std::string& path, const Gs::DisplayImage* image)
{
    if (g_window == nullptr)
    {
        return false;
    }
    const int64_t testSize = g_testWindowSize.exchange(0);
    if (testSize != 0)
    {
        SDL_SetWindowSize(g_window, static_cast<int>(testSize >> 32), static_cast<int>(testSize & 0xFFFFFFFF));
    }
    // The window's own size (headless, its hidden one's points: a 1280 x 960 window as on a screen of one pixel a point)
    int width = 0, height = 0;
    if (g_options.headless)
    {
        SDL_GetWindowSize(g_window, &width, &height);
    }
    else
    {
        SDL_GetWindowSizeInPixels(g_window, &width, &height);
    }
    int points = 0, pointsHigh = 0;
    SDL_GetWindowSize(g_window, &points, &pointsHigh);
    float density = points > 0 && !g_options.headless ? static_cast<float>(width) / static_cast<float>(points) : 1.0f;
    ApplyInBetween();
    int slot = -1;
    bool picture = TakePicture(image, true, &slot);
    std::vector<u32> pixels;
    if (!g_presenter->Capture(FrameOf(width, height, density), picture, pixels))
    {
        return false;
    }
    for (u32& pixel : pixels)
    {
        pixel |= 0xFF000000u;
    }
    if (!WritePng(path, pixels.data(), static_cast<u32>(width), static_cast<u32>(height)))
    {
        return false;
    }
    Log("saved %s (%dx%d, the window with the PC menus)", path.c_str(), width, height);
    return true;
}

bool DisplayVulkanOffered() { return NativeGraphics::VulkanBuilt(); }

int DisplayGet(DisplaySetting setting)
{
    switch (setting)
    {
    case DisplaySetting::Fullscreen: return g_fullscreen ? 1 : 0;
    case DisplaySetting::WindowSize:
    {
        if (g_window != nullptr && !g_options.headless && !g_fullscreen)
        {
            SDL_GetWindowSize(g_window, &g_windowWidth, &g_windowHeight);
        }
        for (int i = 0; i < static_cast<int>(std::size(WindowSizes)); i++)
        {
            if (WindowSizes[i][0] == g_windowWidth && WindowSizes[i][1] == g_windowHeight)
            {
                return i;
            }
        }
        return -1;
    }
    case DisplaySetting::Scale: return g_options.gsScale;
    case DisplaySetting::TextureUpscale: return g_options.textureUpscale == 4 ? 2 : g_options.textureUpscale == 2 ? 1 : 0;
    case DisplaySetting::Filtering: return g_filtering;
    case DisplaySetting::AntiAliasing: return g_antiAliasing;
    case DisplaySetting::Crt: return g_crt ? 1 : 0;
    case DisplaySetting::VSync: return g_vsync;
    case DisplaySetting::Widescreen: return g_aspect;
    case DisplaySetting::HudPlacement: return g_hudPlacement;
    case DisplaySetting::AutoScale: return g_autoScale ? 1 : 0;
    case DisplaySetting::OnGpu: return g_options.gs != 0 ? 1 : 0;
    case DisplaySetting::WidescreenOffered: return WidescreenOffered() ? 1 : 0;
    case DisplaySetting::ExclusiveFullscreen: return g_exclusive ? 1 : 0;
    case DisplaySetting::Scaling: return g_scaling;
    case DisplaySetting::Fit: return g_fit;
    case DisplaySetting::InBetween: return g_inBetween ? 1 : 0;
    case DisplaySetting::Brightness: return g_brightness;
    case DisplaySetting::Gamma: return g_gamma;
    case DisplaySetting::ColourFilter: return g_colourFilter;
    case DisplaySetting::ReduceFlashing: return g_reduceFlashing ? 1 : 0;
    case DisplaySetting::Renderer: return g_fileRenderer == "metal" ? 1 : g_fileRenderer == "software" ? 2 : g_fileRenderer == "vulkan" ? 3 : 0;
    }
    return 0;
}

int DisplayDefault(DisplaySetting setting)
{
    switch (setting)
    {
    case DisplaySetting::Scale: return DefaultScale();
    case DisplaySetting::VSync: return 1;
    case DisplaySetting::Widescreen: return DefaultWidescreen() ? 1 : 0;
    case DisplaySetting::HudPlacement:
    case DisplaySetting::AutoScale: return 0;
    case DisplaySetting::Brightness: return DefaultBrightness;
    case DisplaySetting::Gamma: return DefaultGamma;
    case DisplaySetting::ExclusiveFullscreen:
    case DisplaySetting::Scaling:
    case DisplaySetting::Fit:
    case DisplaySetting::InBetween:
    case DisplaySetting::ColourFilter:
    case DisplaySetting::ReduceFlashing:
    case DisplaySetting::Renderer:
    case DisplaySetting::Fullscreen:
    case DisplaySetting::WindowSize:
    case DisplaySetting::TextureUpscale:
    case DisplaySetting::Filtering:
    case DisplaySetting::AntiAliasing:
    case DisplaySetting::Crt:
    case DisplaySetting::OnGpu:
    case DisplaySetting::WidescreenOffered: return 0;
    }
    return 0;
}

void DisplaySet(DisplaySetting setting, int value)
{
    switch (setting)
    {
    case DisplaySetting::Fullscreen:
        g_fullscreen = value != 0;
        ApplyWindow();
        break;
    case DisplaySetting::WindowSize:
        if (value >= 0 && value < static_cast<int>(std::size(WindowSizes)))
        {
            g_windowWidth = WindowSizes[value][0];
            g_windowHeight = WindowSizes[value][1];
            g_fullscreen = false;
            ApplyWindow();
        }
        break;
    case DisplaySetting::Scale:
        g_options.gsScale = std::clamp(value, 1, 8);
        g_fileScale = g_options.gsScale;
        ApplyRenderer();
        break;
    case DisplaySetting::TextureUpscale:
        g_options.textureUpscale = value == 2 ? 4 : value == 1 ? 2 : 0;
        g_fileUpscale = g_options.textureUpscale;
        ApplyRenderer();
        break;
    case DisplaySetting::Filtering:
        g_filtering = std::clamp(value, 0, 2);
        ApplyRenderer();
        break;
    case DisplaySetting::AntiAliasing:
        g_antiAliasing = std::clamp(value, 0, AntiAliasingSmaa);
        ApplyRenderer();
        break;
    case DisplaySetting::Crt: g_crt = value != 0; break;
    case DisplaySetting::VSync:
        g_vsync = std::clamp(value, 0, 2);
        break;
    case DisplaySetting::Widescreen:
        if (!WidescreenOffered() || g_aspect == std::clamp(value, 0, AspectCount - 1))
        {
            return;
        }
        g_aspect = std::clamp(value, 0, AspectCount - 1);
        ApplyWidescreen();
        break;
    case DisplaySetting::HudPlacement:
        g_hudPlacement = std::clamp(value, 0, 1);
        ApplyShapeToGs();
        break;
    case DisplaySetting::AutoScale:
        g_autoScale = value != 0;
        if (g_autoScale)
        {
            g_options.gsScale = AutoScale();
        }
        else
        {
            g_options.gsScale = g_fileScale;
        }
        ApplyRenderer();
        break;
    case DisplaySetting::ExclusiveFullscreen:
        g_exclusive = value != 0;
        ApplyWindow();
        break;
    case DisplaySetting::Scaling: g_scaling = std::clamp(value, 0, 2); break;
    case DisplaySetting::Fit: g_fit = std::clamp(value, 0, 2); break;
    case DisplaySetting::InBetween: g_inBetween = value != 0; break;
    case DisplaySetting::Brightness: g_brightness = std::clamp(value, 0, 10); break;
    case DisplaySetting::Gamma: g_gamma = std::clamp(value, 0, 10); break;
    case DisplaySetting::ColourFilter: g_colourFilter = std::clamp(value, 0, 3); break;
    case DisplaySetting::ReduceFlashing: g_reduceFlashing = value != 0; break;
    case DisplaySetting::Renderer:
        g_fileRenderer = value == 1 ? "metal" : value == 2 ? "software" : value == 3 ? "vulkan" : "hardware";
        // (choosing Vulkan again after the graphics card was lost: the note goes)
        if (value == 3)
        {
            NativeGraphics::VulkanForgetLost(g_options.settingsDir);
        }
        break;
    case DisplaySetting::OnGpu:
    case DisplaySetting::WidescreenOffered: return;
    }
    WriteGraphicsSettings();
}

std::string DisplayWindowSizeText(int choice)
{
    int w = g_windowWidth, h = g_windowHeight;
    if (choice >= 0 && choice < static_cast<int>(std::size(WindowSizes)))
    {
        w = WindowSizes[choice][0];
        h = WindowSizes[choice][1];
    }
    return std::to_string(w) + " \u00d7 " + std::to_string(h);
}

int DisplayWindowSizeCount() { return static_cast<int>(std::size(WindowSizes)); }

void DisplayWindowPoints(int* width, int* height)
{
    DisplayGet(DisplaySetting::WindowSize);
    *width = g_windowWidth;
    *height = g_windowHeight;
}

void DisplaySetWindowPoints(int width, int height)
{
    g_windowWidth = width;
    g_windowHeight = height;
    ApplyWindow();
    WriteGraphicsSettings();
}

int DisplayAntiAliasingChoice(int value)
{
    static constexpr int ChoiceOfValue[5] = {0, 1, 3, 4, 2};
    return ChoiceOfValue[std::clamp(value, 0, 4)];
}

int DisplayAntiAliasingValue(int choice)
{
    static constexpr int ValueOfChoice[5] = {0, 1, 4, 2, 3};
    return ValueOfChoice[std::clamp(choice, 0, 4)];
}

bool DisplayInBetweenWanted() { return InBetweenActive(); }

void DisplayForcePhase(double phase) { g_forcedPhase = phase; }

void DisplayTestWindowSize(int width, int height)
{
    // (made by the window's thread at its next picture of the window: SDL's windows are that thread's)
    g_testWindowSize = (static_cast<int64_t>(width) << 32) | static_cast<uint32_t>(height);
}

bool DisplayInBetweenDue() { return InBetweenActive() && Now() - g_lastPresent >= 0.8 / RefreshRate(); }

void DisplayClose()
{
    g_presenter.reset();
    if (g_window != nullptr)
    {
        SDL_DestroyWindow(g_window);
        g_window = nullptr;
    }
    // No SDL_Quit: the program ends straight after (ExitNow), and the render thread (it never ends) still holds its OpenGL
    // context. SDL_Quit unloads the OpenGL library under it, and with Mesa's llvmpipe on Linux the driver's own threads,
    // still waiting inside the unloaded library, crashed (SIGSEGV at a code address in libgallium) before the program ended
}
}

extern "C" int ps2_widescreen(void) { return Ps2::g_aspect != 0 ? 1 : 0; }
extern "C" float ps2_widescreen_factor(void) { return Ps2::g_factor; }

// Sharp shadows (hwgs.h): the renderer told on its own thread, in step with the game's frames, when the choice changes
extern "C" void ps2_set_sharp_shadows(int on)
{
    static std::atomic<int> last{0};
    const int wanted = on != 0 ? 1 : 0;
    if (last.exchange(wanted) == wanted)
    {
        return;
    }

    Ps2::Log("graphics: sharp shadows %s", wanted != 0 ? "on" : "off");
    Ps2::RenderCall([=] { NativeGraphics::HardwareSetSharpShadows(wanted != 0); });
}

// The 2D that follows (this picture's) is the HUD in play, or not: the GS told in step with the picture's data (the game's own
// thread, between its frames' draw and kick)
extern "C" void ps2_set_hud_zone(int on)
{
    // (every picture: the GS forgets the last piece of the picture before)
    static std::atomic<int> last{-1};
    if (last.exchange(on != 0 ? 1 : 0) != (on != 0 ? 1 : 0) && Ps2::g_hudPlacement != 0)
    {
        Ps2::Log("graphics: the HUD in play is %s", on != 0 ? "up" : "gone");
    }
    Ps2::RenderCall([=] { Ps2::Hw().gs->SetHudZone(on != 0); });
}
