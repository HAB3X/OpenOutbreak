// A key that saves the game's picture to the Pictures folder (item 59): as it is shown, or without what the options add to it (the
// counters, boxes and lists drawn with src/hud.h; the game's own HUD is part of its picture and stays). The files are
// ~/Pictures/OpenOutbreak/<game>-<date>-<time>.png (in RecompLauncher's data folder, screenshots/, when it started the game).
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "hud.h"
#include "mod_settings.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <string>

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const Choices[] = {"Off", "As shown", "Without overlays", nullptr};
constexpr const char* ControlName = "screenshot";
constexpr int HideFrames = 8, ShowFrames = 4; // game frames the extras stay hidden before the picture is asked for, and after it
constexpr double NoticeSeconds = 2.0;

using Clock = std::chrono::steady_clock;
std::string g_path;           // what is to be saved: set while a shot is in hand
int g_frames = 0;             // frames since the key
bool g_hiding = false;
bool g_wasHidden = false;    // the extras were hidden already (recording mode)
Clock::time_point g_noticeUntil;
std::string g_notice;

std::string Folder()
{
    if (const char* data = std::getenv("RECOMPLAUNCHER_DATA"); data != nullptr && *data != '\0')
    {
        return std::string(ps2_settings_root()) + "screenshots";
    }
    const char* home = std::getenv("HOME");
    if (home == nullptr)
    {
        home = std::getenv("USERPROFILE");
    }
    return std::string(home != nullptr ? home : ".") + "/Pictures/OpenOutbreak";
}

std::string Stamp()
{
    const std::time_t now = std::time(nullptr);
    char text[32];
    std::strftime(text, sizeof(text), "%Y%m%d-%H%M%S", std::localtime(&now));
    return text;
}

void Draw(Ps2Cpu* c)
{
    if (Clock::now() < g_noticeUntil)
    {
        const int width = static_cast<int>(g_notice.size()) * 10 + 16;
        Hud::Box(c, 6, 410, 6 + width, 434, Hud::Rgb(8, 14, 32, 0x50));
        Hud::Text(c, 14, 414, Hud::Rgb(110, 235, 130), g_notice);
    }
}
}

std::string NewPicturePath()
{
    const std::string folder = Folder();
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error)
    {
        std::fprintf(stderr, "[comfort] pictures: %s cannot be made (%s)\n", folder.c_str(), error.message().c_str());
    }
    const std::string base = folder + "/" + Game().characters->name + "-" + Stamp();
    // A second picture within the same second must not replace the first
    std::string path = base;
    for (int n = 2; std::filesystem::exists(path + ".png", error); n++)
    {
        path = base + "-" + std::to_string(n);
    }
    return path;
}

void ScreenshotAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Controls", "Screenshot key",
                              "P saves a picture to Pictures",
                              Choices, 0, nullptr, nullptr, AdvancedShown});
    Hud::Add(Draw, Hud::Place::Screen);
}

void ScreenshotControls(std::vector<Ps2GameControl>& controls, int playMode)
{
    controls.push_back({ControlName, "Screenshot (Comfort)", "port", "P", playMode});
}

void ScreenshotFrame()
{
    const int choice = g_row >= 0 ? ModSettings::Choice(g_row) : 0;
    if (ps2_take_control_presses(ControlName) > 0 && choice != 0 && g_path.empty())
    {
        g_path = NewPicturePath();
        g_frames = 0;
        g_hiding = choice == 2;
        g_wasHidden = Hud::Hidden();
        Hud::SetHidden(g_hiding || g_wasHidden);
    }
    if (g_path.empty())
    {
        return;
    }
    g_frames++;
    if (g_frames == (g_hiding ? HideFrames : 1))
    {
        ps2_screenshot(g_path.c_str());
    }
    if (g_frames >= (g_hiding ? HideFrames + ShowFrames : 2))
    {
        Hud::SetHidden(g_wasHidden);
        g_notice = "Screenshot saved";
        g_noticeUntil = Clock::now() + std::chrono::milliseconds(static_cast<int>(NoticeSeconds * 1000));
        g_path.clear();
    }
}
}
