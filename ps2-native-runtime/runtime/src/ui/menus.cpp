// The PC menus' logic (menus.h): the screens (the pause menu, Options and Extras with their tabs, the boxes asking to quit and to
// keep a display change), their rows and what each does, the settings kept in options.txt, and the input: the keyboard (arrows
// or W A S D, Return or Space, Escape, Q and E or Tab for the tabs, Delete to clear a key), the mouse (hover, click, the wheel,
// a slider dragged, a right click to go back) and a gamepad (the D-pad or the left stick, the bottom button to choose, the right
// one to go back, the shoulders for the tabs). The view is menuview.cpp. From the Crash Twinsanity native port's
// ui/settings.cpp and ui/options.cpp (same author), its game's own menus and settings left out: a game's come through
// ps2/runtime.h
#include "look.h"
#include "menusinternal.h"
#include "overlayinternal.h"

#include "../padmap.h"
#include "../runtime.h"
#include "ps2/runtime.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>

namespace Ps2
{
extern const Ps2GameInfo* g_game;
}

namespace Ps2::Ui
{
namespace
{
using Clock = std::chrono::steady_clock;

// ------------------------------------------------------------------------------------------------------------- the settings
// The runtime's own (options.txt): the master volume (0-10), muted and paused in the background, the prompts' style
// (0 automatic, 1 the keyboard, 2 PlayStation, 3 Xbox, 4 Nintendo Switch), what a gamepad's Back button is (0 the PC menus, 1
// Select); and the game's own settings' choices by their tab and name
int g_masterVolume = 10;
bool g_muteInBackground = true;
// The playback device chosen by its name ("" the system's default; options.txt's audio_device)
std::string g_audioDevice;
bool g_pauseInBackground = true;
int g_promptChoice = 0;
std::atomic<bool> g_backIsSelect{false};
// The input's options (InputOptions): Hold to toggle, the mouse's speed as an index into MouseSpeeds, its acceleration and
// Compensate game deadzone
std::atomic<bool> g_holdToToggle{false}, g_mouseAcceleration{false}, g_compensateDeadzone{false};
const int MouseSpeeds[] = {25, 50, 75, 100, 125, 150, 200, 300};
constexpr int MouseSpeedDefault = 3;
std::atomic<int> g_mouseSpeed{MouseSpeedDefault};
std::map<std::string, std::string> g_savedGame;

// The game asked for the Options (ps2_open_settings); the game paused because the window isn't in front (a game with its own
// pause menu: no menu of the runtime's is up for it)
std::atomic<bool> g_settingsAsked{false};
// Where the settings are shown from: the launcher (no game running), the main menu's settings, or the pause settings in play
SettingsContext g_context = SettingsContext::Launcher;
bool g_backgroundPaused = false;

// The game keeps its own pause menu (Ps2GameInfo::ownPause)
bool OwnPause() { return g_game != nullptr && g_game->ownPause != 0; }

std::string OptionsPath() { return g_options.settingsDir + "/options.txt"; }

std::string GameKey(const Ps2GameSetting& setting) { return std::string(setting.tab) + ": " + setting.name; }

int ChoiceCount(const Ps2GameSetting& setting)
{
    int n = 0;
    while (setting.choices != nullptr && setting.choices[n] != nullptr)
    {
        n++;
    }
    return n;
}

void SaveOptions()
{
    std::error_code ec;
    std::filesystem::create_directories(g_options.settingsDir, ec);
    std::ofstream out(OptionsPath());
    out << "# The PC menus' settings (Escape opens them). master_volume: 0-10; mute_in_background, pause_in_background: 0 or 1;\n"
           "# prompts: automatic, keyboard, playstation, xbox or switch; pad_back: menu (a gamepad's Back button opens the PC\n"
           "# menus) or select (it's the PS2's Select); hold_to_toggle, mouse_acceleration, compensate_deadzone: 0 or 1;\n"
           "# mouse_speed: 25, 50, 75, 100, 125, 150, 200 or 300 (%). The game's own settings follow, by their tab and name\n";
    static const char* const Prompts[] = {"automatic", "keyboard", "playstation", "xbox", "switch"};
    out << "master_volume = " << g_masterVolume << "\n";
    out << "audio_device = " << g_audioDevice << "\n";
    out << "mute_in_background = " << (g_muteInBackground ? 1 : 0) << "\n";
    out << "pause_in_background = " << (g_pauseInBackground ? 1 : 0) << "\n";
    out << "prompts = " << Prompts[std::clamp(g_promptChoice, 0, 4)] << "\n";
    out << "pad_back = " << (g_backIsSelect ? "select" : "menu") << "\n";
    out << "hold_to_toggle = " << (g_holdToToggle ? 1 : 0) << "\n";
    out << "mouse_speed = " << MouseSpeeds[g_mouseSpeed] << "\n";
    out << "mouse_acceleration = " << (g_mouseAcceleration ? 1 : 0) << "\n";
    out << "compensate_deadzone = " << (g_compensateDeadzone ? 1 : 0) << "\n";
    for (const auto& [key, value] : g_savedGame)
    {
        out << key << " = " << value << "\n";
    }
}

void ReadOptions()
{
    std::ifstream in(OptionsPath());
    if (!in)
    {
        SaveOptions();
        return;
    }
    auto trim = [](std::string text) {
        text.erase(0, text.find_first_not_of(" \t\r"));
        text.erase(text.find_last_not_of(" \t\r") + 1);
        return text;
    };
    std::string line;
    while (std::getline(in, line))
    {
        // A game's setting's tab may hold '=' no more than its name does: the last one splits
        size_t eq = line.rfind('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos)
        {
            continue;
        }
        std::string name = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        if (name == "master_volume")
        {
            g_masterVolume = std::clamp(atoi(value.c_str()), 0, 10);
        }
        else if (name == "audio_device")
        {
            g_audioDevice = value;
        }
        else if (name == "mute_in_background")
        {
            g_muteInBackground = atoi(value.c_str()) != 0;
        }
        else if (name == "pause_in_background")
        {
            g_pauseInBackground = atoi(value.c_str()) != 0;
        }
        else if (name == "prompts")
        {
            static const char* const Prompts[] = {"automatic", "keyboard", "playstation", "xbox", "switch"};
            for (int i = 0; i < 5; i++)
            {
                if (value == Prompts[i])
                {
                    g_promptChoice = i;
                }
            }
        }
        else if (name == "pad_back")
        {
            g_backIsSelect = value == "select";
        }
        else if (name == "hold_to_toggle")
        {
            g_holdToToggle = atoi(value.c_str()) != 0;
        }
        else if (name == "mouse_speed")
        {
            int percent = atoi(value.c_str());
            for (int i = 0; i < static_cast<int>(std::size(MouseSpeeds)); i++)
            {
                if (MouseSpeeds[i] == percent)
                {
                    g_mouseSpeed = i;
                }
            }
        }
        else if (name == "mouse_acceleration")
        {
            g_mouseAcceleration = atoi(value.c_str()) != 0;
        }
        else if (name == "compensate_deadzone")
        {
            g_compensateDeadzone = atoi(value.c_str()) != 0;
        }
        else if (name.find(": ") != std::string::npos)
        {
            g_savedGame[name] = value;
        }
    }
}

// The sound's gain: the master volume (a square law: the ear's), none while muted in the background
bool g_focused = true;
void ApplyVolume()
{
    float level = static_cast<float>(g_masterVolume) / 10.0f;
    SoundSetGain(!g_focused && g_muteInBackground && !g_options.headless ? 0.0f : level * level);
}

// The game's settings' choices made in the menus but not yet set on the game's side (shown meanwhile), by the setting's index
std::mutex g_pendingLock;
std::map<int, int> g_pending;

// The game's settings' saved choices (options.txt) are set on the game's side at its first vertical blank (MenusGameVblank)
std::atomic<bool> g_savedGameApplied{false};

// A saved choice's index among the setting's choices; -1 when none is saved (or the saved text is no longer a choice)
int SavedGameChoice(const Ps2GameSetting& setting)
{
    if (setting.unsaved != 0)
    {
        return -1;
    }
    auto found = g_savedGame.find(GameKey(setting));
    for (int c = 0; found != g_savedGame.end() && c < ChoiceCount(setting); c++)
    {
        if (found->second == setting.choices[c])
        {
            return c;
        }
    }
    return -1;
}

int GameChoice(int index)
{
    {
        std::lock_guard<std::mutex> lock(g_pendingLock);
        auto found = g_pending.find(index);
        if (found != g_pending.end())
        {
            return found->second;
        }
    }
    const Ps2GameSetting& setting = g_game->settings[index];
    // Until the game has set its saved choices (and always for a launcher's --menu-json, where the game never runs), the
    // saved choice is the one in force: the game's own value is still its default
    if (const int saved = g_savedGameApplied ? -1 : SavedGameChoice(setting); saved >= 0)
    {
        return saved;
    }
    return setting.get != nullptr ? setting.get() : 0;
}

void SetGameChoice(int index, int choice)
{
    const Ps2GameSetting& setting = g_game->settings[index];
    {
        std::lock_guard<std::mutex> lock(g_pendingLock);
        g_pending[index] = choice;
    }
    int count = ChoiceCount(setting);
    if (choice >= 0 && choice < count && setting.unsaved == 0)
    {
        g_savedGame[GameKey(setting)] = setting.choices[choice];
        SaveOptions();
    }
    KernelOnGameSide([index, choice] {
        const Ps2GameSetting& s = g_game->settings[index];
        if (s.set != nullptr)
        {
            s.set(choice);
        }
        std::lock_guard<std::mutex> lock(g_pendingLock);
        auto found = g_pending.find(index);
        if (found != g_pending.end() && found->second == choice)
        {
            g_pending.erase(found);
        }
    });
}

// --------------------------------------------------------------------------------------------------------------- the rows
Row Choice(const std::string& label, const std::string& description, std::function<int()> get, std::function<void(int)> set,
           std::vector<std::string> texts)
{
    Row row;
    row.kind = RowChoice;
    row.label = label;
    row.description = description;
    row.get = std::move(get);
    row.set = std::move(set);
    row.minimum = 0;
    row.maximum = static_cast<int>(texts.size()) - 1;
    row.valueText = [texts](int value) {
        return value >= 0 && value < static_cast<int>(texts.size()) ? texts[static_cast<size_t>(value)] : std::string();
    };
    return row;
}

Row Toggle(const std::string& label, const std::string& description, bool* value, std::function<void()> changed = nullptr)
{
    return Choice(
        label, description, [value] { return *value ? 1 : 0; },
        [value, changed](int v) {
            *value = v != 0;
            if (changed)
            {
                changed();
            }
            SaveOptions();
        },
        {"Off", "On"});
}

Row DisplayChoice(const std::string& label, const std::string& description, DisplaySetting setting, std::vector<std::string> texts)
{
    Row row = Choice(
        label, description, [setting] { return DisplayGet(setting); }, [setting](int v) { DisplaySet(setting, v); },
        std::move(texts));
    row.initial = DisplayDefault(setting);
    return row;
}

// The Renderer row: the renderers this machine and this build have, each by the number DisplaySetting::Renderer gives it (0 OpenGL,
// 1 Metal, 2 software, 3 Vulkan). Metal needs an Apple GPU; Vulkan needs a build with it, is not the default and is never offered on a
// Mac (it stays on Metal)
Row RendererRow()
{
    struct Option
    {
        const char* text;
        int value;
    };
    std::vector<Option> options = {{"OpenGL", 0}};
#if defined(__APPLE__) && defined(__aarch64__)
    options.push_back({"Metal", 1});
    const char* description =
        "How the graphics are drawn: OpenGL or Metal on the graphics card, or software (slow). Applies at the next start";
#else
    const bool vulkan = DisplayVulkanOffered();
    if (vulkan)
    {
        options.push_back({"Vulkan", 3});
    }
    const char* description = vulkan ? "How the graphics are drawn: OpenGL or Vulkan on the graphics card, or software (slow). OpenGL is the "
                                       "default; if Vulkan can't start, OpenGL draws. Applies at the next start"
                                     : "How the graphics are drawn: OpenGL on the graphics card, or software (slow). Applies at the next start";
#endif
    options.push_back({"Software", 2});
    std::vector<std::string> texts;
    for (const Option& option : options)
    {
        texts.push_back(option.text);
    }
    // (a setting this build doesn't offer shows as the first, OpenGL, which draws instead)
    auto indexOf = [options](int value) {
        for (size_t i = 0; i < options.size(); i++)
        {
            if (options[i].value == value)
            {
                return static_cast<int>(i);
            }
        }
        return 0;
    };
    Row row = Choice(
        "Renderer", description, [indexOf] { return indexOf(DisplayGet(DisplaySetting::Renderer)); },
        [options](int index) { DisplaySet(DisplaySetting::Renderer, options[static_cast<size_t>(std::clamp(index, 0, static_cast<int>(options.size()) - 1))].value); },
        texts);
    row.initial = indexOf(DisplayDefault(DisplaySetting::Renderer));
    return row;
}

Row Action(const std::string& label, const std::string& description, std::function<void()> activate)
{
    Row row;
    row.kind = RowAction;
    row.label = label;
    row.description = description;
    row.activate = std::move(activate);
    return row;
}

Row Heading(const std::string& label)
{
    Row row;
    row.kind = RowHeading;
    row.label = label;
    return row;
}

bool Shown(const Row& row) { return !row.shown || row.shown(); }

bool Selectable(const Row& row) { return row.kind != RowHeader && row.kind != RowHeading && Shown(row); }

bool Enabled(const Row& row) { return !row.enabled || row.enabled(); }

bool SameName(const char* a, const std::string& b)
{
    std::string x = a != nullptr ? a : "";
    if (x.size() != b.size())
    {
        return false;
    }
    for (size_t i = 0; i < x.size(); i++)
    {
        if (std::tolower(static_cast<unsigned char>(x[i])) != std::tolower(static_cast<unsigned char>(b[i])))
        {
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------------------------------------------------- the state
std::atomic<bool> g_open{false};
// The menus are the live tab over the running game (Ps2GameInfo::liveTab: F8), the game not paused
bool g_live = false;
Screen g_screen = Screen::None;
std::vector<Page> g_pages;
int g_page = 0;
int g_row = 0;
int g_column = 0;
int g_scroll = 0;
unsigned g_pageChanges = 0;
bool g_capturing = false;
int g_flashRows[2] = {-1, -1};
Clock::time_point g_flashStart;
bool g_quitting = false;
// The pause menu: its items (Resume, Options, Extras, the game's pause actions, Quit) and what each does
std::vector<PauseItem> g_pauseItems;
std::vector<std::function<void()>> g_pauseDo;
int g_pauseSelected = 0;
bool g_confirmingQuit = false;
int g_boxChoice = 0;
// A display change waiting to be kept (the countdown: the display mode and the window's size)
bool g_keeping = false;
int g_keepFullscreen = 0;
int g_keepWidth = 0;
int g_keepHeight = 0;
Clock::time_point g_keepStart;
constexpr float KeepSeconds = 15.0f;

// Input since the last frame
enum UiAction : u32
{
    UiUp,
    UiDown,
    UiLeft,
    UiRight,
    UiConfirm,
    UiBack,
    UiTabPrevious,
    UiTabNext,
    UiClear,
};
u32 g_actions = 0;
int g_capturedKey = -1;
// The mouse (reference pixels)
f32 g_mouseX = -1.0f;
f32 g_mouseY = -1.0f;
bool g_mouseMoved = false;
bool g_mouseDown = false;
bool g_mouseClicked = false;
bool g_mouseRightClicked = false;
int g_wheel = 0;
bool g_dragging = false;
// The stick's and a held D-pad's repeat (400 ms, then every 80 ms)
Clock::time_point g_repeatAt;
int g_heldDirection = -1;
// The hit regions the view recorded last frame
std::vector<HitRegion> g_regions;
// The game's prompt as drawn: it fades in as it's shown and out as it's taken down (the Crash Twinsanity port's letterbox
// text fades in), from wherever it was when it changed
struct PromptFade
{
    std::string text;
    bool shown = false;
    f32 from = 0.0f;
    Clock::time_point changed;
};
PromptFade g_promptFade;
constexpr float PromptFadeInSeconds = 0.25f;
constexpr float PromptFadeOutSeconds = 0.5f;

// The script (--ui): its keys, the next one's time (the steady clock's), the pictures' count, the cursor it put somewhere
std::vector<std::string> g_script;
size_t g_scriptNext = 0;
size_t g_scriptStarted = 0;
Clock::time_point g_scriptAt;
int g_shots = 0;
std::string g_shotDue;
bool g_scriptedCursor = false;
// A picture of the window asked for by --control's window (the control thread's), taken by the presenter as a script's shot
std::mutex g_controlShotLock;
std::string g_controlShot;
// The game's crosshair (ps2_set_crosshair: the game's side)
std::mutex g_crosshairLock;
Ps2Crosshair g_crosshair = {};

void Act(UiAction action) { g_actions |= 1u << action; }

bool Took(UiAction action) { return (g_actions & (1u << action)) != 0; }

std::vector<Row>& Rows() { return g_pages[static_cast<size_t>(g_page)].rows; }

std::vector<int> VisibleIndexes()
{
    std::vector<int> indexes;
    if (g_pages.empty())
    {
        return indexes;
    }
    std::vector<Row>& rows = Rows();
    for (int i = 0; i < static_cast<int>(rows.size()); i++)
    {
        if (Shown(rows[static_cast<size_t>(i)]))
        {
            indexes.push_back(i);
        }
    }
    return indexes;
}

void MoveRow(int by)
{
    std::vector<int> visible = VisibleIndexes();
    if (visible.empty())
    {
        return;
    }
    int at = 0;
    for (int i = 0; i < static_cast<int>(visible.size()); i++)
    {
        if (visible[static_cast<size_t>(i)] == g_row)
        {
            at = i;
        }
    }
    // Wrapping round at the ends
    for (int tries = 0; tries < static_cast<int>(visible.size()); tries++)
    {
        at = (at + by + static_cast<int>(visible.size())) % static_cast<int>(visible.size());
        if (Selectable(Rows()[static_cast<size_t>(visible[static_cast<size_t>(at)])]))
        {
            g_row = visible[static_cast<size_t>(at)];
            return;
        }
    }
}

void SelectPage(int page)
{
    if (page != g_page)
    {
        g_pageChanges++;
    }
    g_page = page;
    g_row = 0;
    g_scroll = 0;
    g_column = 0;
    g_capturing = false;
    if (!Rows().empty() && !Selectable(Rows()[0]))
    {
        MoveRow(1);
    }
}

// ------------------------------------------------------------------------------------------------------------- the pages
void Close();
void OpenPause();

void ResetPage(const std::string& title)
{
    if (title == "Gameplay")
    {
        g_pauseInBackground = true;
    }
    else if (title == "Display")
    {
        for (DisplaySetting setting : {DisplaySetting::Scale, DisplaySetting::TextureUpscale, DisplaySetting::Filtering,
                                       DisplaySetting::AntiAliasing, DisplaySetting::Crt, DisplaySetting::VSync,
                                       DisplaySetting::Widescreen, DisplaySetting::HudPlacement, DisplaySetting::AutoScale, DisplaySetting::ExclusiveFullscreen,
                                       DisplaySetting::Scaling, DisplaySetting::Fit, DisplaySetting::InBetween,
                                       DisplaySetting::Brightness, DisplaySetting::Gamma, DisplaySetting::ColourFilter,
                                       DisplaySetting::ReduceFlashing})
        {
            DisplaySet(setting, DisplayDefault(setting));
        }
    }
    else if (title == "Sound")
    {
        g_masterVolume = 10;
        g_muteInBackground = true;
        ApplyVolume();
    }
    SaveOptions();
}

// A tab put back as it was at first: the runtime's own values, then the game's settings on it, each to the choice it starts with
void ResetGameSettings(const char* tab)
{
    if (g_game == nullptr)
    {
        return;
    }
    for (int i = 0; i < g_game->settingCount; i++)
    {
        if (SameName(g_game->settings[i].tab, tab))
        {
            SetGameChoice(i, g_game->settings[i].initial);
        }
    }
}

// The game's settings and actions on a tab, added to a page (its actions' groups under headings)
// `onlyGroup`: only the settings and actions of that group (NULL: all); `headings`: the group's heading put in as well
void AddGameRows(Page& page, const std::string& tab, const char* onlyGroup = nullptr, bool headings = true)
{
    if (g_game == nullptr)
    {
        return;
    }
    const char* settingGroup = nullptr;
    for (int i = 0; i < g_game->settingCount; i++)
    {
        const Ps2GameSetting& setting = g_game->settings[i];
        if (!SameName(setting.tab, tab) || (onlyGroup != nullptr && (setting.group == nullptr || std::string(onlyGroup) != setting.group)))
        {
            continue;
        }
        if (headings && setting.group != nullptr && (settingGroup == nullptr || std::string(settingGroup) != setting.group))
        {
            // (a heading is on the page while any setting under it is: the tab's settings from here to the next heading)
            std::vector<int> under;
            for (int j = i; j < g_game->settingCount; j++)
            {
                const Ps2GameSetting& next = g_game->settings[j];
                if (!SameName(next.tab, tab))
                {
                    continue;
                }
                if (next.group != nullptr && std::string(next.group) != setting.group)
                {
                    break;
                }
                under.push_back(j);
            }
            Row heading = Heading(setting.group);
            heading.shown = [under] {
                return std::any_of(under.begin(), under.end(), [](int j) {
                    const Ps2GameSetting& s = g_game->settings[j];
                    return s.visible == nullptr || s.visible() != 0;
                });
            };
            page.rows.push_back(heading);
        }
        settingGroup = setting.group;
        std::vector<std::string> texts;
        for (int c = 0; c < ChoiceCount(setting); c++)
        {
            texts.push_back(setting.choices[c]);
        }
        Row row = Choice(
            setting.name, setting.description != nullptr ? setting.description : "", [i] { return GameChoice(i); },
            [i](int v) { SetGameChoice(i, v); }, texts);
        // (the choices' texts are read as they are drawn: a game's own text that changes, such as a result line, shows at once)
        row.valueText = [i](int v) {
            const Ps2GameSetting& now = g_game->settings[i];
            return v >= 0 && v < ChoiceCount(now) && now.choices[v] != nullptr ? std::string(now.choices[v]) : std::string();
        };
        row.initial = setting.initial;
        if (setting.visible != nullptr)
        {
            row.shown = [i] { return g_game->settings[i].visible() != 0; };
        }
        page.rows.push_back(row);
    }
    // (an action in the group of the tab's last setting goes under that setting's heading: one heading for a feature's rows and its button)
    const char* group = settingGroup;
    for (int i = 0; i < g_game->actionCount; i++)
    {
        const Ps2GameAction& action = g_game->actions[i];
        if (!SameName(action.tab, tab) || (onlyGroup != nullptr && (action.group == nullptr || std::string(onlyGroup) != action.group)))
        {
            continue;
        }
        if (headings && action.group != nullptr && (group == nullptr || std::string(group) != action.group))
        {
            page.rows.push_back(Heading(action.group));
        }
        group = action.group;
        // (the Saves and Help tabs' actions only change files: the screen stays up and shows what they did)
        const bool stays = SameName(action.tab, "Saves") || SameName(action.tab, "Help");
        Row row = Action(action.name, action.description != nullptr ? action.description : "", [i, stays] {
            // The menus closed, then the action done on the game's side before it goes on
            void (*run)(void) = g_game->actions[i].run;
            if (run != nullptr)
            {
                KernelOnGameSide(run);
            }
            if (!stays)
            {
                Close();
            }
        });
        if (action.available != nullptr)
        {
            int (*available)(void) = action.available;
            row.enabled = [available] { return available() != 0; };
        }
        if (action.visible != nullptr)
        {
            int (*visible)(void) = action.visible;
            row.shown = [visible] { return visible() != 0; };
        }
        page.rows.push_back(row);
    }
}

// The game's tabs (its settings' and actions' in their order), less those named
std::vector<std::string> GameTabs(const std::vector<std::string>& except)
{
    std::vector<std::string> tabs;
    auto add = [&](const char* tab) {
        if (tab == nullptr)
        {
            return;
        }
        for (const std::string& name : except)
        {
            if (SameName(tab, name))
            {
                return;
            }
        }
        for (const std::string& name : tabs)
        {
            if (SameName(tab, name))
            {
                return;
            }
        }
        tabs.push_back(tab);
    };
    if (g_game != nullptr)
    {
        for (int i = 0; i < g_game->settingCount; i++)
        {
            add(g_game->settings[i].tab);
        }
        for (int i = 0; i < g_game->actionCount; i++)
        {
            add(g_game->actions[i].tab);
        }
    }
    return tabs;
}

std::string Times(int n) { return std::to_string(n) + "×"; }

// The Anti-aliasing row: the menus list SMAA next to FXAA (display.cpp's DisplayAntiAliasingChoice and Value have the order)
Row AntiAliasingRow()
{
    Row row = Choice(
        "Anti-aliasing",
        "Smoother edges. SMAA is cleaner than FXAA; supersampling is slower",
        [] { return DisplayAntiAliasingChoice(DisplayGet(DisplaySetting::AntiAliasing)); },
        [](int v) { DisplaySet(DisplaySetting::AntiAliasing, DisplayAntiAliasingValue(v)); },
        {"Off", "FXAA", "SMAA", "Supersampling " + Times(2), "Supersampling " + Times(4)});
    row.initial = DisplayAntiAliasingChoice(DisplayDefault(DisplaySetting::AntiAliasing));
    return row;
}

// The rows a look sets as they are now, and as they are by default (look.h)
LookRows LookRowsNow()
{
    return {DisplayGet(DisplaySetting::AutoScale),      DisplayGet(DisplaySetting::Scale),
            DisplayGet(DisplaySetting::AntiAliasing),   DisplayGet(DisplaySetting::Filtering),
            DisplayGet(DisplaySetting::TextureUpscale)};
}

LookRows LookRowsByDefault()
{
    return {DisplayDefault(DisplaySetting::AutoScale),      DisplayDefault(DisplaySetting::Scale),
            DisplayDefault(DisplaySetting::AntiAliasing),   DisplayDefault(DisplaySetting::Filtering),
            DisplayDefault(DisplaySetting::TextureUpscale)};
}

// The Look row: Original (PS2), Cleaned or Modern, each a preset of the rows under it (look.h). It keeps no value of its own:
// it reads the rows, so a row changed afterwards makes it read Custom, and choosing a look sets the rows again
Row LookRow()
{
    Row row = Choice(
        "Look", "Sets the rows below; change any after",
        [] { return LookOf(LookRowsNow(), LookRowsByDefault()); },
        [](int look) {
            const LookRows rows = LookPreset(look, LookRowsByDefault());
            // (the scale before the switch to it: leaving Auto puts back the scale last set)
            DisplaySet(DisplaySetting::Scale, rows.scale);
            DisplaySet(DisplaySetting::AutoScale, rows.autoScale);
            DisplaySet(DisplaySetting::AntiAliasing, rows.antiAliasing);
            DisplaySet(DisplaySetting::Filtering, rows.filtering);
            DisplaySet(DisplaySetting::TextureUpscale, rows.textureUpscale);
            // (Brightness and Gamma are left as the player set them: a look does not touch how light the picture is)
        },
        {"Original (PS2)", "Cleaned", "Modern"});
    // (Custom is past the last choice: the row shows it and steps from it to a look, but no step lands on it)
    row.valueText = [](int look) {
        static const char* const Names[] = {"Original (PS2)", "Cleaned", "Modern", "Custom"};
        return std::string(look >= LookOriginal && look <= LookCustom ? Names[look] : "");
    };
    row.initial = LookCleaned;
    return row;
}

// A game with the "outbreak" menu theme has its Options as one set of tabs: Controls, Camera, Gameplay (the game's own and its
// cheats), Display, Audio, Language, and Default (a button per tab to put it back as it was at first, and one for everything)
bool OutbreakLayout() { return g_game != nullptr && g_game->menuTheme != nullptr && std::string(g_game->menuTheme) == "outbreak"; }

void ResetTab(const std::string& page)
{
    if (page == "Controls")
    {
        InputResetKeys();
        InputResetPad();
    }
    else
    {
        ResetPage(page == "Audio" ? "Sound" : page);
    }
    ResetGameSettings(page == "Audio" ? "Sound" : page.c_str());
}

void ArrangeOutbreakTabs()
{
    auto indexOf = [](const std::string& title) {
        for (size_t i = 0; i < g_pages.size(); i++)
        {
            if (g_pages[i].title == title)
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    };
    // The reset button every tab had is the Default tab's now
    for (Page& page : g_pages)
    {
        while (!page.rows.empty() && page.rows.back().kind == RowAction && page.rows.back().label == "Reset to defaults")
        {
            page.rows.pop_back();
        }
    }
    // What belongs to one place only: the content packs are chosen in the launcher, before the game starts; the switch that turns
    // the cheats on is in the main menu's settings; the Cheats tab is in the pause settings, once the switch is on
    auto removeGroup = [](Page& page, const char* heading) {
        for (size_t i = 0; i < page.rows.size(); i++)
        {
            if (page.rows[i].kind == RowHeading && page.rows[i].label == heading)
            {
                size_t end = i + 1;
                while (end < page.rows.size() && page.rows[end].kind != RowHeading)
                {
                    end++;
                }
                page.rows.erase(page.rows.begin() + static_cast<long>(i), page.rows.begin() + static_cast<long>(end));
                return;
            }
        }
    };
    bool cheatsOn = false;
    if (const int game = indexOf("Gameplay"); game >= 0)
    {
        Page& page = g_pages[static_cast<size_t>(game)];
        for (const Row& row : page.rows)
        {
            if (row.kind == RowChoice && row.label == "Cheats menu" && row.get)
            {
                cheatsOn = row.get() != 0;
            }
        }
        if (g_context != SettingsContext::Launcher)
        {
            removeGroup(page, "Content packs");
        }
        if (g_context != SettingsContext::Title)
        {
            removeGroup(page, "Cheats menu");
        }
        if (g_context != SettingsContext::Play)
        {
            removeGroup(page, "Scenario"); // quitting the scenario: only in play
        }
    }
    if (const int cheats = indexOf("Cheats"); cheats >= 0 && !(g_context == SettingsContext::Play && cheatsOn))
    {
        g_pages.erase(g_pages.begin() + cheats);
    }
    // The Controls tab in order: mouse and prompts, the keys by what they are for, then the controller (its type and vibration with
    // its buttons)
    if (const int controls = indexOf("Controls"); controls >= 0)
    {
        std::vector<Row>& rows = g_pages[static_cast<size_t>(controls)].rows;
        std::vector<Row> pad;
        for (size_t i = 0; i < rows.size(); i++)
        {
            if (rows[i].kind == RowHeading && rows[i].label == "Controller")
            {
                size_t end = i + 1;
                while (end < rows.size() && rows[end].kind != RowHeading && rows[end].kind != RowHeader)
                {
                    end++;
                }
                pad.assign(rows.begin() + static_cast<long>(i) + 1, rows.begin() + static_cast<long>(end));
                rows.erase(rows.begin() + static_cast<long>(i), rows.begin() + static_cast<long>(end));
                break;
            }
        }
        for (size_t i = rows.size(); i-- > 0;)
        {
            if (rows[i].kind == RowHeading && rows[i].label == "Controller")
            {
                rows.insert(rows.begin() + static_cast<long>(i) + 1, pad.begin(), pad.end());
                break;
            }
        }
        static const std::map<std::string, std::string> Names = {{"Play", "Keys: play"},
                                                                 {"Menus", "Keys: menus"},
                                                                 {"Title, movies and cutscenes", "Keys: title and movies"},
                                                                 {"Pause menu", "Keys: pause menu"},
                                                                 {"Photo mode", "Keys: photo mode"}};
        bool firstPlay = true;
        for (Row& row : rows)
        {
            if (row.kind != RowHeading)
            {
                continue;
            }
            if (row.label == "Play" && !firstPlay)
            {
                row.label = "Keys: camera";
            }
            else if (const auto found = Names.find(row.label); found != Names.end())
            {
                firstPlay = firstPlay && row.label != "Play";
                row.label = found->second;
            }
        }
    }
    for (Page& page : g_pages)
    {
        page.title = page.title == "Sound" ? "Audio" : page.title;
    }
    static const char* const Order[] = {"Controls", "Camera", "Gameplay", "Comfort", "Difficulty", "Cheats", "Saves", "Help", "Display", "Audio", "Language", "Default"};
    // Any other tab of the game's comes after Language and before Default
    auto rank = [](const std::string& title) {
        for (size_t i = 0; i < std::size(Order); i++)
        {
            if (title == Order[i])
            {
                return static_cast<float>(i);
            }
        }
        return 5.5f;
    };
    std::stable_sort(g_pages.begin(), g_pages.end(), [&](const Page& a, const Page& b) { return rank(a.title) < rank(b.title); });
    Page defaults{"Default", {}};
    defaults.rows.push_back(Heading("Put a tab back as it was at first"));
    const std::vector<std::string> titles = [] {
        std::vector<std::string> out;
        for (const Page& page : g_pages)
        {
            out.push_back(page.title);
        }
        return out;
    }();
    for (const std::string& title : titles)
    {
        defaults.rows.push_back(Action("Reset " + title, "Every setting on the " + title + " tab back to how it was at first",
                                       [title] { ResetTab(title); }));
    }
    defaults.rows.push_back(Heading("Everything"));
    defaults.rows.push_back(Action("Reset everything", "Every setting on every tab back to how it was at first", [titles] {
        for (const std::string& title : titles)
        {
            ResetTab(title);
        }
    }));
    g_pages.push_back(defaults);
}

// The Outbreak ports' Display tab, in groups: the window (mode, resolution, aspect ratio, v-sync, frame rate), the quality of the
// picture, the picture's look (the accessibility options) and the television's own settings the game has (its rows)
Page OutbreakDisplay()
{
    Page display{"Display", {}};
    display.rows.push_back(Heading("Window"));
    // One choice for the three ways a window can be: a window, a borderless window over the desktop, the display's own mode
    Row mode = Choice(
        "Window mode", "Windowed, borderless, or fullscreen (Cmd+F or Alt+Enter switches)",
        [] {
            return DisplayGet(DisplaySetting::Fullscreen) == 0 ? 0 : DisplayGet(DisplaySetting::ExclusiveFullscreen) != 0 ? 2 : 1;
        },
        [](int v) {
            if (v == 0)
            {
                DisplaySet(DisplaySetting::Fullscreen, 0);
            }
            else
            {
                DisplaySet(DisplaySetting::ExclusiveFullscreen, v == 2 ? 1 : 0);
                DisplaySet(DisplaySetting::Fullscreen, 1);
            }
        },
        {"Windowed", "Borderless window", "Fullscreen"});
    mode.asksToKeep = true;
    display.rows.push_back(mode);
    Row size = Choice(
        "Window resolution", "The window's size (the picture keeps its shape in it)",
        [] { return DisplayGet(DisplaySetting::WindowSize); }, [](int v) { DisplaySet(DisplaySetting::WindowSize, v); }, {});
    size.maximum = DisplayWindowSizeCount() - 1;
    size.valueText = [](int v) { return DisplayWindowSizeText(v); };
    size.shown = [] { return DisplayGet(DisplaySetting::Fullscreen) == 0; };
    size.asksToKeep = true;
    display.rows.push_back(size);
    Row aspect = DisplayChoice("Aspect ratio",
                               "4:3, or wider with a wider view. Window follows the window's shape",
                               DisplaySetting::Widescreen, {"4:3", "16:9", "21:9", "32:9", "Window"});
    aspect.shown = [] { return DisplayGet(DisplaySetting::WidescreenOffered) != 0; };
    display.rows.push_back(aspect);
    Row hud = DisplayChoice("HUD placement",
                            "Where the game's indicators stand in a wide picture: middle or edges",
                            DisplaySetting::HudPlacement, {"Centred", "Edges"});
    hud.shown = [] { return DisplayGet(DisplaySetting::WidescreenOffered) != 0 && DisplayGet(DisplaySetting::Widescreen) != 0; };
    display.rows.push_back(hud);
    display.rows.push_back(DisplayChoice("V-sync",
                                         "On: no tearing. Adaptive: no tearing unless a picture comes late",
                                         DisplaySetting::VSync, {"Off", "On", "Adaptive"}));
    AddGameRows(display, "Display", "Display", false); // the frame rate
    auto onGpu = [] { return DisplayGet(DisplaySetting::OnGpu) != 0; };
    display.rows.push_back(Heading("Quality"));
    Row look = LookRow();
    look.shown = onGpu; // (the rows it sets are the graphics card's)
    display.rows.push_back(look);
    Row scale = Choice(
        "Render resolution",
        "A multiple of the PS2's resolution: sharper, slower. Auto fits the window",
        [] { return DisplayGet(DisplaySetting::AutoScale) != 0 ? 0 : DisplayGet(DisplaySetting::Scale); },
        [](int v) {
            if (v == 0)
            {
                DisplaySet(DisplaySetting::AutoScale, 1);
                return;
            }
            DisplaySet(DisplaySetting::AutoScale, 0);
            DisplaySet(DisplaySetting::Scale, v);
        },
        {});
    scale.initial = DisplayDefault(DisplaySetting::Scale);
    scale.minimum = 0;
    scale.maximum = 8;
    scale.valueText = [](int v) {
        if (v == 0)
        {
            return "Auto (" + Times(DisplayGet(DisplaySetting::Scale)) + ")";
        }
        return Times(v) + " (" + std::to_string(640 * v) + "x" + std::to_string(448 * v) + ")";
    };
    scale.shown = onGpu;
    display.rows.push_back(scale);
    display.rows.push_back(AntiAliasingRow());
    Row filtering = DisplayChoice("Texture filtering", "How the game's textures are smoothed: as the PS2 did, or more",
                                  DisplaySetting::Filtering, {"Original", "Bilinear", "Trilinear"});
    filtering.shown = onGpu;
    display.rows.push_back(filtering);
    Row upscale = DisplayChoice("Texture upscale", "The game's textures made larger and smoother", DisplaySetting::TextureUpscale,
                                {"Off", Times(2), Times(4)});
    upscale.shown = onGpu;
    display.rows.push_back(upscale);
    AddGameRows(display, "Display", "Quality", false); // the game's own quality rows (its shadows)
    display.rows.push_back(DisplayChoice("Picture scaling",
                                         "Smooth, sharp (crisp pixels, soft edges) or pixelated",
                                         DisplaySetting::Scaling, {"Smooth", "Sharp", "Pixelated"}));
    display.rows.push_back(DisplayChoice("Picture fit",
                                         "Fit: all of it. Fill: edges cropped. Stretch: shape changed",
                                         DisplaySetting::Fit, {"Fit", "Fill", "Stretch"}));
    display.rows.push_back(DisplayChoice("In-between frames",
                                         "Extra frames on a 120 or 144 Hz display; adds one picture of delay",
                                         DisplaySetting::InBetween, {"Off", "On"}));
    display.rows.push_back(DisplayChoice("CRT filter", "Scanlines, as a television showed the picture", DisplaySetting::Crt,
                                         {"Off", "On"}));
    // The renderer is read when the game starts: the choice here is for the next start
    display.rows.push_back(RendererRow());
    display.rows.push_back(Heading("Picture"));
    Row brightness = DisplayChoice("Brightness", "The whole picture lighter or darker", DisplaySetting::Brightness, {});
    brightness.maximum = 10;
    brightness.valueText = [](int v) { return std::to_string(50 + v * 10) + "%"; };
    display.rows.push_back(brightness);
    Row gamma = DisplayChoice("Gamma", "The dark parts lighter (higher) or deeper (lower), the brightest kept", DisplaySetting::Gamma, {});
    gamma.maximum = 10;
    gamma.valueText = [](int v) { return std::to_string((6 + v) / 10) + "." + std::to_string((6 + v) % 10); };
    display.rows.push_back(gamma);
    display.rows.push_back(DisplayChoice("Colour filter", "Colours that are hard to tell apart with colour blindness made distinct",
                                         DisplaySetting::ColourFilter, {"Off", "Protanopia", "Deuteranopia", "Tritanopia"}));
    display.rows.push_back(DisplayChoice("Reduce flashing", "Sudden bright flashes (gunfire, explosions) fade in instead",
                                         DisplaySetting::ReduceFlashing, {"Off", "On"}));
    AddGameRows(display, "Display", "Television"); // the original console's brightness and screen position
    AddGameRows(display, "Display", "Menu");
    AddGameRows(display, "Display", "Performance");
    return display;
}

void BuildOptions()
{
    g_pages.clear();
    Page gameplay{"Gameplay", {}};
    gameplay.rows.push_back(Toggle("Pause in the background",
                                   "The game pauses (this menu opens) when its window isn't the one in front", &g_pauseInBackground));
    AddGameRows(gameplay, "Gameplay");
    gameplay.rows.push_back(Action("Reset to defaults", "The PC settings on this tab as they were at first", nullptr));
    g_pages.push_back(gameplay);

    Page display{"Display", {}};
    Row mode = DisplayChoice("Display mode", "A window, or the whole screen (Cmd+F or Alt+Enter switch)", DisplaySetting::Fullscreen,
                             {"Windowed", "Fullscreen"});
    mode.asksToKeep = true;
    display.rows.push_back(mode);
    Row size = Choice(
        "Window size", "The window's size (the picture keeps the TV's shape in it)",
        [] { return DisplayGet(DisplaySetting::WindowSize); }, [](int v) { DisplaySet(DisplaySetting::WindowSize, v); }, {});
    size.maximum = DisplayWindowSizeCount() - 1;
    size.valueText = [](int v) { return DisplayWindowSizeText(v); };
    size.shown = [] { return DisplayGet(DisplaySetting::Fullscreen) == 0; };
    size.asksToKeep = true;
    display.rows.push_back(size);
    Row exclusive = DisplayChoice("Fullscreen type",
                                  "Borderless: over the desktop, quick to switch away from. Exclusive: the screen given to the game",
                                  DisplaySetting::ExclusiveFullscreen, {"Borderless", "Exclusive"});
    exclusive.shown = [] { return DisplayGet(DisplaySetting::Fullscreen) != 0; };
    exclusive.asksToKeep = true;
    display.rows.push_back(exclusive);
    Row widescreen = DisplayChoice("Widescreen", "The picture's shape: 4:3, or wider (the view wider, the menus and text keeping their shape)",
                                   DisplaySetting::Widescreen, {"4:3", "16:9", "21:9", "32:9", "Window"});
    widescreen.shown = [] { return DisplayGet(DisplaySetting::WidescreenOffered) != 0; };
    display.rows.push_back(widescreen);
    auto onGpu = [] { return DisplayGet(DisplaySetting::OnGpu) != 0; };
    Row scale = Choice(
        "Internal resolution", "A multiple of the PS2's resolution: sharper, and slower, the higher",
        [] { return DisplayGet(DisplaySetting::Scale) - 1; }, [](int v) { DisplaySet(DisplaySetting::Scale, v + 1); }, {});
    scale.maximum = 7;
    scale.valueText = [](int v) { return Times(v + 1) + (v + 1 == DisplayDefault(DisplaySetting::Scale) ? "  ·  default" : ""); };
    scale.shown = onGpu;
    display.rows.push_back(scale);
    Row filtering = DisplayChoice("Texture filtering", "How the game's textures are smoothed: as the PS2 did, or more",
                                  DisplaySetting::Filtering, {"Original", "Bilinear", "Trilinear"});
    filtering.shown = onGpu;
    display.rows.push_back(filtering);
    Row upscale = DisplayChoice("Texture upscale", "The game's textures made larger and smoother",
                                DisplaySetting::TextureUpscale, {"Off", Times(2), Times(4)});
    upscale.shown = onGpu;
    display.rows.push_back(upscale);
    display.rows.push_back(AntiAliasingRow());
    display.rows.push_back(DisplayChoice("CRT filter", "Scanlines, as a television showed the picture", DisplaySetting::Crt,
                                         {"Off", "On"}));
    display.rows.push_back(DisplayChoice("V-sync",
                                         "On: no tearing. Adaptive: no tearing unless a picture comes late",
                                         DisplaySetting::VSync, {"Off", "On", "Adaptive"}));
    display.rows.push_back(DisplayChoice("Picture scaling",
                                         "Smooth, sharp (crisp pixels, soft edges) or pixelated",
                                         DisplaySetting::Scaling, {"Smooth", "Sharp", "Pixelated"}));
    display.rows.push_back(DisplayChoice("Picture fit",
                                         "Fit: all of it. Fill: edges cropped. Stretch: shape changed",
                                         DisplaySetting::Fit, {"Fit", "Fill", "Stretch"}));
    display.rows.push_back(DisplayChoice("In-between frames",
                                         "Extra frames on a 120 or 144 Hz display; adds one picture of delay",
                                         DisplaySetting::InBetween, {"Off", "On"}));
    // The renderer is read when the game starts: the choice here is for the next start
    display.rows.push_back(RendererRow());
    display.rows.push_back(Heading("Accessibility"));
    Row brightness = DisplayChoice("Brightness", "The whole picture lighter or darker", DisplaySetting::Brightness, {});
    brightness.maximum = 10;
    brightness.valueText = [](int v) { return std::to_string(50 + v * 10) + "%"; };
    display.rows.push_back(brightness);
    Row gamma = DisplayChoice("Gamma", "The dark parts lighter (higher) or deeper (lower), the brightest kept", DisplaySetting::Gamma, {});
    gamma.maximum = 10;
    gamma.valueText = [](int v) { return std::to_string((6 + v) / 10) + "." + std::to_string((6 + v) % 10); };
    display.rows.push_back(gamma);
    display.rows.push_back(DisplayChoice("Colour filter", "Colours that are hard to tell apart with colour blindness made distinct",
                                         DisplaySetting::ColourFilter, {"Off", "Protanopia", "Deuteranopia", "Tritanopia"}));
    display.rows.push_back(DisplayChoice("Reduce flashing", "Sudden bright flashes (gunfire, explosions) fade in instead",
                                         DisplaySetting::ReduceFlashing, {"Off", "On"}));
    AddGameRows(display, "Display");
    display.rows.push_back(Action("Reset to defaults", "The PC settings on this tab as they were at first", nullptr));
    if (OutbreakLayout())
    {
        display = OutbreakDisplay();
    }
    g_pages.push_back(display);

    Page sound{"Sound", {}};
    Row volume;
    volume.kind = RowSlider;
    volume.label = "Master volume";
    volume.description = "Everything the game plays, louder or quieter";
    volume.get = [] { return g_masterVolume; };
    volume.set = [](int v) {
        g_masterVolume = v;
        ApplyVolume();
        SaveOptions();
    };
    volume.minimum = 0;
    volume.maximum = 10;
    volume.valueText = [](int v) { return std::to_string(v); }; // (as the other volume rows show their level)
    sound.rows.push_back(volume);
    // The devices present now (the page is built each time the settings open); a saved device that isn't there stays chosen, marked
    std::vector<std::string> devices = {"System default"};
    std::vector<std::string> deviceNames = {""};
    for (const std::string& name : SoundDevices())
    {
        devices.push_back(name);
        deviceNames.push_back(name);
    }
    if (std::find(deviceNames.begin(), deviceNames.end(), g_audioDevice) == deviceNames.end())
    {
        devices.push_back(g_audioDevice + " (not found)");
        deviceNames.push_back(g_audioDevice);
    }
    sound.rows.push_back(Choice(
        "Output device", "Where the sound plays",
        [deviceNames] {
            auto at = std::find(deviceNames.begin(), deviceNames.end(), g_audioDevice);
            return static_cast<int>(at - deviceNames.begin());
        },
        [deviceNames](int v) {
            g_audioDevice = deviceNames[static_cast<size_t>(v)];
            SoundSetDevice(g_audioDevice);
            SaveOptions();
        },
        devices));
    sound.rows.push_back(Toggle("Mute in the background", "No sound while the game's window isn't the one in front",
                                &g_muteInBackground, ApplyVolume));
    AddGameRows(sound, "Sound");
    sound.rows.push_back(Action("Reset to defaults", "The PC settings on this tab as they were at first", nullptr));
    g_pages.push_back(sound);

    Page controls{"Controls", {}};
    controls.rows.push_back(Heading("Keyboard and mouse"));
    controls.rows.push_back(Choice(
        "Button prompts", "The controls the menus show: the device used last, or always one",
        [] { return g_promptChoice; },
        [](int v) {
            g_promptChoice = v;
            SaveOptions();
        },
        {"Automatic", "Keyboard", "PlayStation", "Xbox", "Nintendo Switch"}));
    // A gamepad's Back is Select when the game keeps its own pause menu
    if (!OwnPause())
    {
        controls.rows.push_back(Choice(
            "Controller's Back button", "A gamepad's Back (Select, View, Share) opens this menu, or is the PS2's Select",
            [] { return g_backIsSelect ? 1 : 0; },
            [](int v) {
                g_backIsSelect = v != 0;
                SaveOptions();
            },
            {"PC menu", "Select"}));
    }
    controls.rows.push_back(Choice(
        "Hold to toggle", "A control you hold (run, aim) stays held after one press, until the next",
        [] { return g_holdToToggle ? 1 : 0; },
        [](int v) {
            g_holdToToggle = v != 0;
            SaveOptions();
        },
        {"Off", "On"}));
    controls.rows.push_back(Choice(
        "Mouse speed", "How far the mouse turns and aims for its movement",
        [] { return g_mouseSpeed.load(); },
        [](int v) {
            g_mouseSpeed = v;
            SaveOptions();
        },
        {"25%", "50%", "75%", "100%", "125%", "150%", "200%", "300%"}));
    controls.rows.push_back(Choice(
        "Mouse acceleration", "Faster movements of the mouse turn further than slow ones",
        [] { return g_mouseAcceleration ? 1 : 0; },
        [](int v) {
            g_mouseAcceleration = v != 0;
            SaveOptions();
        },
        {"Off", "On"}));
    if (g_game != nullptr && g_game->stickDeadzone > 0)
    {
        controls.rows.push_back(Choice(
            "Compensate game deadzone", "A gamepad stick's smallest push moves you: the original dead zone skipped",
            [] { return g_compensateDeadzone ? 1 : 0; },
            [](int v) {
                g_compensateDeadzone = v != 0;
                SaveOptions();
            },
            {"Off", "On"}));
    }
    AddGameRows(controls, "Controls");
    Row header;
    header.kind = RowHeader;
    controls.rows.push_back(header);
    std::string group;
    for (int a = 0; a < InputActionCount(); a++)
    {
        // A game's controls under their modes' headings
        if (InputActionGroup(a) != group)
        {
            group = InputActionGroup(a);
            Row heading;
            heading.kind = RowHeading;
            heading.label = group;
            controls.rows.push_back(heading);
        }
        Row row;
        row.kind = RowBinding;
        row.label = InputActionLabel(a);
        row.description = "Enter or click a slot, then press a key or button. Delete clears it";
        row.action = a;
        controls.rows.push_back(row);
    }
    controls.rows.push_back(Action("Reset the keyboard controls", "Every key and mouse button back to the defaults", InputResetKeys));
    Row padHeading;
    padHeading.kind = RowHeading;
    padHeading.label = "Gamepad controls";
    controls.rows.push_back(padHeading);
    const std::string padDescription = InputPadName().empty()
        ? "The gamepad control that does this on the PS2's controller; no gamepad is connected, so this is the set every one starts from. One already on it changes places with this one"
        : "The control of the " + InputPadName() + " that does this (kept for this controller). One already on it changes places with this one";
    for (int b = 0; b < InputPadButtonCount(); b++)
    {
        controls.rows.push_back(Choice(
            InputPadButtonLabel(b), padDescription, [b] { return InputPadBinding(b); }, [b](int v) { InputSetPadBinding(b, v); },
            InputPadSourceLabels()));
    }
    controls.rows.push_back(Action("Reset the controller", "Every PS2 control back on its own place on a DualShock", InputResetPad));
    g_pages.push_back(controls);

    // The game's other tabs
    for (const std::string& tab : GameTabs({"Gameplay", "Display", "Sound", "Controls", "Extras", "Pause"}))
    {
        Page page{tab, {}};
        AddGameRows(page, tab);
        g_pages.push_back(page);
    }

    // With the game's own pause menu there's no pause menu of the runtime's: its Extras and pause actions are a tab here
    if (OwnPause())
    {
        Page extras{"Extras", {}};
        AddGameRows(extras, "Pause");
        AddGameRows(extras, "Extras");
        if (!extras.rows.empty())
        {
            g_pages.push_back(extras);
        }
    }
    if (OutbreakLayout())
    {
        ArrangeOutbreakTabs();
    }
}

void BuildExtras()
{
    g_pages.clear();
    Page extras{"Extras", {}};
    AddGameRows(extras, "Extras");
    g_pages.push_back(extras);
}

bool HasExtras()
{
    if (g_game == nullptr)
    {
        return false;
    }
    for (int i = 0; i < g_game->settingCount; i++)
    {
        if (SameName(g_game->settings[i].tab, "Extras"))
        {
            return true;
        }
    }
    for (int i = 0; i < g_game->actionCount; i++)
    {
        if (SameName(g_game->actions[i].tab, "Extras"))
        {
            return true;
        }
    }
    return false;
}

void OpenPages(Screen screen)
{
    if (screen == Screen::Options)
    {
        BuildOptions();
    }
    else
    {
        BuildExtras();
    }
    g_screen = screen;
    g_page = 0;
    g_pageChanges++;
    g_row = 0;
    g_column = 0;
    g_scroll = 0;
    g_capturing = false;
    g_regions.clear();
    if (!Rows().empty() && !Selectable(Rows()[0]))
    {
        MoveRow(1);
    }
}

// --------------------------------------------------------------------------------------------------------- the pause menu
void BuildPause()
{
    g_pauseItems.clear();
    g_pauseDo.clear();
    g_pauseItems.push_back({"Resume", true});
    g_pauseDo.push_back(Close);
    g_pauseItems.push_back({"Options", true});
    g_pauseDo.push_back([] { OpenPages(Screen::Options); });
    if (HasExtras())
    {
        g_pauseItems.push_back({"Extras", true});
        g_pauseDo.push_back([] { OpenPages(Screen::Extras); });
    }
    // The game's own pause actions ("Quit to title"...)
    if (g_game != nullptr)
    {
        for (int i = 0; i < g_game->actionCount; i++)
        {
            const Ps2GameAction& action = g_game->actions[i];
            if (!SameName(action.tab, "Pause"))
            {
                continue;
            }
            g_pauseItems.push_back({action.name, action.available == nullptr || action.available() != 0});
            g_pauseDo.push_back([i] {
                const Ps2GameAction& a = g_game->actions[i];
                if (a.available != nullptr && a.available() == 0)
                {
                    return;
                }
                if (a.run != nullptr)
                {
                    KernelOnGameSide(a.run);
                }
                Close();
            });
        }
    }
    g_pauseItems.push_back({"Quit", true});
    g_pauseDo.push_back([] {
        g_confirmingQuit = true;
        g_boxChoice = 0;
    });
}

void OpenPause()
{
    bool wasOpen = g_open;
    BuildPause();
    g_screen = Screen::Pause;
    g_regions.clear();
    g_confirmingQuit = false;
    if (!wasOpen)
    {
        g_pauseSelected = 0;
        g_open = true;
        KernelPause(true);
        SoundPause(true);
        Log("PC menus: the game paused");
    }
}

void EndKeeping(bool keep)
{
    if (!keep)
    {
        if (g_keepFullscreen == 0)
        {
            DisplaySetWindowPoints(g_keepWidth, g_keepHeight);
        }
        DisplaySet(DisplaySetting::Fullscreen, g_keepFullscreen);
    }
    g_keeping = false;
}

void Close()
{
    if (g_keeping)
    {
        EndKeeping(false);
    }
    g_screen = Screen::None;
    g_capturing = false;
    g_confirmingQuit = false;
    g_pages.clear();
    if (g_open)
    {
        g_open = false;
        InputIgnoreHeld();
        if (!g_live)
        {
            KernelPause(false);
            SoundPause(false);
            Log("PC menus: the game goes on");
        }
    }
    g_live = false;
}

// Back from Options or Extras: to the pause menu, or to the game when it keeps its own (or from the live tab)
void BackFromPages()
{
    if (OwnPause() || g_live)
    {
        Close();
    }
    else
    {
        OpenPause();
    }
}

// The Options over the game, as the game asked (ps2_open_settings)
void OpenSettings()
{
    if (g_open)
    {
        return;
    }
    OpenPages(Screen::Options);
    g_open = true;
    KernelPause(true);
    SoundPause(true);
    Log("PC menus: the game paused (its options)");
}

// ------------------------------------------------------------------------------------------------------------ the frame's input
void Step(Row& row, int by)
{
    if ((row.kind != RowChoice && row.kind != RowSlider) || !Enabled(row))
    {
        return;
    }
    int value = row.get();
    int next = value + by;
    if (value < row.minimum || value > row.maximum)
    {
        // A value of its own (a window's size of its own): the first or last
        next = by > 0 ? row.minimum : row.maximum;
    }
    else if (row.kind == RowChoice)
    {
        // Choices wrap round
        next = next > row.maximum ? row.minimum : next < row.minimum ? row.maximum : next;
    }
    else
    {
        next = std::clamp(next, row.minimum, row.maximum);
    }
    if (next != value)
    {
        int fullscreen = DisplayGet(DisplaySetting::Fullscreen);
        int width = 0, height = 0;
        DisplayWindowPoints(&width, &height);
        row.set(next);
        if (row.asksToKeep && !g_options.headless)
        {
            g_keeping = true;
            g_keepFullscreen = fullscreen;
            g_keepWidth = width;
            g_keepHeight = height;
            g_keepStart = Clock::now();
        }
    }
}

void Activate(Row& row)
{
    if (!Enabled(row))
    {
        return;
    }
    switch (row.kind)
    {
    case RowChoice:
        Step(row, 1);
        break;
    case RowAction:
        if (row.activate)
        {
            row.activate();
        }
        else
        {
            ResetPage(g_pages[static_cast<size_t>(g_page)].title);
        }
        break;
    case RowBinding:
        if (g_column != ColumnPad)
        {
            g_capturing = true;
            g_capturedKey = -1;
        }
        break;
    default:
        break;
    }
}

void TakeCapture()
{
    if (g_capturedKey == SDL_SCANCODE_ESCAPE)
    {
        g_capturing = false;
        return;
    }
    Row& row = Rows()[static_cast<size_t>(g_row)];
    int swapped = InputBindKey(row.action, g_column, g_capturedKey);
    g_capturing = false;
    g_flashRows[0] = -1;
    g_flashRows[1] = -1;
    if (swapped >= 0)
    {
        g_flashRows[0] = g_row;
        for (int i = 0; i < static_cast<int>(Rows().size()); i++)
        {
            if (Rows()[static_cast<size_t>(i)].kind == RowBinding && Rows()[static_cast<size_t>(i)].action == swapped)
            {
                g_flashRows[1] = i;
            }
        }
        g_flashStart = Clock::now();
    }
}

struct Hit
{
    int row = -1;
    int column = -1;
    int tab = -1;
    // -1 the left arrow, 1 the right arrow, 2 the slider's bar
    int part = 0;
    const HitRegion* region = nullptr;
};

// The mouse against the regions the view recorded (the last one drawn over the others wins)
Hit HitTest()
{
    Hit hit;
    for (const HitRegion& region : g_regions)
    {
        if (!region.Contains(g_mouseX, g_mouseY))
        {
            continue;
        }
        switch (region.kind)
        {
        case HitKind::Tab: hit.tab = region.tab; break;
        case HitKind::Row:
        case HitKind::PauseItem: hit.row = region.row; break;
        case HitKind::Cell:
            hit.row = region.row;
            hit.column = region.column;
            break;
        case HitKind::ArrowLeft:
            hit.row = region.row;
            hit.part = -1;
            break;
        case HitKind::ArrowRight:
            hit.row = region.row;
            hit.part = 1;
            break;
        case HitKind::Slider:
            hit.row = region.row;
            hit.part = 2;
            break;
        default: break;
        }
        hit.region = &region;
    }
    return hit;
}

const HitRegion* SliderRegion(int row)
{
    for (const HitRegion& region : g_regions)
    {
        if (region.kind == HitKind::Slider && region.row == row)
        {
            return &region;
        }
    }
    return nullptr;
}

void ClearMouse()
{
    g_mouseMoved = false;
    g_mouseClicked = false;
    g_mouseRightClicked = false;
    g_wheel = 0;
}

// The stick and a held D-pad step as the keyboard's repeat does
void PollHeldDirections()
{
    SDL_Gamepad* gamepad = InputGamepad();
    if (gamepad == nullptr)
    {
        g_heldDirection = -1;
        return;
    }
    s16 x = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX);
    s16 y = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY);
    constexpr s16 Pushed = 20000;
    bool up = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP);
    bool down = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    bool left = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    bool right = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    int direction = y < -Pushed || up ? UiUp : y > Pushed || down ? UiDown : x < -Pushed || left ? UiLeft : x > Pushed || right ? UiRight : -1;
    Clock::time_point now = Clock::now();
    if (direction < 0)
    {
        g_heldDirection = -1;
        return;
    }
    if (direction != g_heldDirection)
    {
        // The D-pad's first press is its event's; the stick's first push is here
        if (!(up || down || left || right))
        {
            Act(static_cast<UiAction>(direction));
        }
        g_heldDirection = direction;
        g_repeatAt = now + std::chrono::milliseconds(400);
        return;
    }
    if (now >= g_repeatAt)
    {
        Act(static_cast<UiAction>(direction));
        g_repeatAt = now + std::chrono::milliseconds(80);
    }
}

// The box asking to quit: yes, no, its buttons by the arrows and the mouse
void TakeQuitInput()
{
    Hit hit = HitTest();
    if (g_mouseMoved && hit.region != nullptr && (hit.region->kind == HitKind::BoxYes || hit.region->kind == HitKind::BoxNo))
    {
        g_boxChoice = hit.region->kind == HitKind::BoxYes ? 0 : 1;
    }
    bool yes = g_mouseClicked && hit.region != nullptr && hit.region->kind == HitKind::BoxYes;
    bool no = g_mouseClicked && hit.region != nullptr && hit.region->kind == HitKind::BoxNo;
    if (Took(UiLeft) || Took(UiUp))
    {
        g_boxChoice = 0;
    }
    else if (Took(UiRight) || Took(UiDown))
    {
        g_boxChoice = 1;
    }
    if (yes || (Took(UiConfirm) && g_boxChoice == 0))
    {
        g_quitting = true;
        Log("PC menus: quit");
    }
    else if (no || Took(UiBack) || g_mouseRightClicked || (Took(UiConfirm) && g_boxChoice == 1))
    {
        g_confirmingQuit = false;
    }
}

void TakePauseInput()
{
    if (g_confirmingQuit)
    {
        TakeQuitInput();
        return;
    }
    int count = static_cast<int>(g_pauseItems.size());
    Hit hit = HitTest();
    if (g_mouseMoved && hit.region != nullptr && hit.region->kind == HitKind::PauseItem)
    {
        g_pauseSelected = hit.row;
    }
    if (Took(UiUp))
    {
        g_pauseSelected = (g_pauseSelected + count - 1) % count;
    }
    else if (Took(UiDown))
    {
        g_pauseSelected = (g_pauseSelected + 1) % count;
    }
    bool clicked = g_mouseClicked && hit.region != nullptr && hit.region->kind == HitKind::PauseItem;
    if (clicked)
    {
        g_pauseSelected = hit.row;
    }
    if ((Took(UiConfirm) || clicked) && g_pauseItems[static_cast<size_t>(g_pauseSelected)].enabled)
    {
        g_pauseDo[static_cast<size_t>(g_pauseSelected)]();
    }
    else if (Took(UiBack) || g_mouseRightClicked ||
             (g_mouseClicked && hit.region != nullptr && hit.region->kind == HitKind::FooterBack))
    {
        Close();
    }
    else if (g_mouseClicked && hit.region != nullptr && hit.region->kind == HitKind::FooterSelect &&
             g_pauseItems[static_cast<size_t>(g_pauseSelected)].enabled)
    {
        g_pauseDo[static_cast<size_t>(g_pauseSelected)]();
    }
}

void TakePagesInput()
{
    if (g_capturing)
    {
        if (g_capturedKey >= 0)
        {
            TakeCapture();
            g_capturedKey = -1;
        }
        return;
    }
    // The display's countdown: keep (select), go back (back, or the time's up)
    if (g_keeping)
    {
        float waited = std::chrono::duration<float>(Clock::now() - g_keepStart).count();
        Hit hit = HitTest();
        bool yes = g_mouseClicked && hit.region != nullptr && hit.region->kind == HitKind::BoxYes;
        bool no = g_mouseClicked && hit.region != nullptr && hit.region->kind == HitKind::BoxNo;
        if (Took(UiConfirm) || yes)
        {
            EndKeeping(true);
        }
        else if (Took(UiBack) || no || g_mouseRightClicked || waited >= KeepSeconds)
        {
            EndKeeping(false);
        }
        return;
    }
    std::vector<Row>& rows = Rows();
    // The mouse: hovering selects, a click picks (or steps a choice by its arrow, sets a slider, picks a tab), the wheel steps
    // the hovered value or scrolls, a right click goes back
    if (g_mouseMoved || g_mouseClicked || g_wheel != 0 || g_mouseDown || g_mouseRightClicked)
    {
        Hit hit = HitTest();
        if (g_mouseMoved && hit.row >= 0 && Selectable(rows[static_cast<size_t>(hit.row)]))
        {
            g_row = hit.row;
            if (hit.column >= 0)
            {
                g_column = hit.column;
            }
        }
        if (g_mouseClicked)
        {
            if (hit.tab >= 0)
            {
                SelectPage(hit.tab);
                return;
            }
            if (hit.row >= 0 && Selectable(rows[static_cast<size_t>(hit.row)]))
            {
                Row& row = rows[static_cast<size_t>(hit.row)];
                g_row = hit.row;
                if (row.kind == RowChoice && hit.part != 0)
                {
                    Step(row, hit.part);
                }
                else if (row.kind == RowSlider && hit.part == 2)
                {
                    g_dragging = true;
                }
                else if (row.kind == RowBinding)
                {
                    if (hit.column >= 0)
                    {
                        g_column = hit.column;
                        Activate(row);
                    }
                }
                else if (row.kind != RowSlider)
                {
                    Activate(row);
                }
            }
            else if (hit.region != nullptr)
            {
                switch (hit.region->kind)
                {
                case HitKind::FooterSelect: Act(UiConfirm); break;
                case HitKind::FooterBack: Act(UiBack); break;
                case HitKind::FooterTabs: Act(UiTabNext); break;
                case HitKind::FooterClear: Act(UiClear); break;
                default: break;
                }
            }
        }
        if (g_dragging && g_mouseDown && g_row >= 0 && g_row < static_cast<int>(rows.size()))
        {
            Row& row = rows[static_cast<size_t>(g_row)];
            const HitRegion* slider = SliderRegion(g_row);
            if (row.kind == RowSlider && slider != nullptr)
            {
                float fraction = std::clamp((g_mouseX - slider->x) / slider->width, 0.0f, 1.0f);
                int value = row.minimum + static_cast<int>(fraction * static_cast<float>(row.maximum - row.minimum) + 0.5f);
                if (value != row.get())
                {
                    row.set(value);
                }
            }
        }
        if (!g_mouseDown)
        {
            g_dragging = false;
        }
        if (g_wheel != 0)
        {
            if (hit.row >= 0 &&
                (rows[static_cast<size_t>(hit.row)].kind == RowChoice || rows[static_cast<size_t>(hit.row)].kind == RowSlider))
            {
                g_row = hit.row;
                Step(rows[static_cast<size_t>(hit.row)], g_wheel > 0 ? 1 : -1);
            }
            else
            {
                MoveRow(g_wheel > 0 ? -1 : 1);
            }
        }
        if (g_mouseRightClicked)
        {
            Act(UiBack);
        }
    }
    // (the live tab is the only one it shows)
    int pages = static_cast<int>(g_pages.size());
    if (Took(UiTabPrevious) && !g_live)
    {
        SelectPage((g_page + pages - 1) % pages);
    }
    else if (Took(UiTabNext) && !g_live)
    {
        SelectPage((g_page + 1) % pages);
    }
    if (Took(UiUp))
    {
        MoveRow(-1);
    }
    else if (Took(UiDown))
    {
        MoveRow(1);
    }
    if (Rows().empty())
    {
        if (Took(UiBack))
        {
            BackFromPages();
        }
        return;
    }
    Row& row = Rows()[static_cast<size_t>(std::clamp(g_row, 0, static_cast<int>(Rows().size()) - 1))];
    if (row.kind == RowBinding)
    {
        if (Took(UiLeft) && g_column > 0)
        {
            g_column--;
        }
        else if (Took(UiRight) && g_column + 1 < BindingColumns)
        {
            g_column++;
        }
        else if (Took(UiClear) && g_column != ColumnPad)
        {
            InputClearKey(row.action, g_column);
        }
    }
    else if (Took(UiLeft))
    {
        Step(row, -1);
    }
    else if (Took(UiRight))
    {
        Step(row, 1);
    }
    if (Took(UiConfirm))
    {
        Activate(row);
    }
    else if (Took(UiBack))
    {
        BackFromPages();
    }
}

void TakeInput()
{
    if (g_screen == Screen::None)
    {
        g_actions = 0;
        ClearMouse();
        return;
    }
    PollHeldDirections();
    if (g_screen == Screen::Pause)
    {
        TakePauseInput();
    }
    else
    {
        TakePagesInput();
    }
    g_actions = 0;
    ClearMouse();
}

// --------------------------------------------------------------------------------------------------------------- the script
// A key of the script's as the keyboard's would be
void ScriptKey(SDL_Scancode code, SDL_Keymod mod = SDL_KMOD_NONE)
{
    SDL_Event e = {};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = code;
    e.key.mod = mod;
    MenusEvent(e);
}

void ScriptStep(const std::string& token)
{
    static const std::pair<const char*, SDL_Scancode> Keys[] = {
        {"esc", SDL_SCANCODE_ESCAPE}, {"enter", SDL_SCANCODE_RETURN}, {"space", SDL_SCANCODE_SPACE},
        {"back", SDL_SCANCODE_BACKSPACE}, {"delete", SDL_SCANCODE_DELETE}, {"up", SDL_SCANCODE_UP},
        {"down", SDL_SCANCODE_DOWN}, {"left", SDL_SCANCODE_LEFT}, {"right", SDL_SCANCODE_RIGHT},
        {"tab", SDL_SCANCODE_TAB}, {"q", SDL_SCANCODE_Q}, {"e", SDL_SCANCODE_E}, {"k", SDL_SCANCODE_K},
    };
    for (const auto& [name, code] : Keys)
    {
        if (token == name)
        {
            ScriptKey(code);
            return;
        }
    }
    if (token == "settings")
    {
        // A test script asking for the Options as the game's own options screen does (ps2_open_settings)
        g_settingsAsked = true;
    }
    else if (token == "prevtab")
    {
        ScriptKey(SDL_SCANCODE_TAB, SDL_KMOD_LSHIFT);
    }
    else if (token == "shot")
    {
        if (g_options.snapshotDir.empty())
        {
            Log("--ui: shot without --snapshots: no folder for it");
            return;
        }
        char name[64];
        snprintf(name, sizeof(name), "/ui%02d.png", g_shots++);
        g_shotDue = g_options.snapshotDir + name;
    }
    else if (token.rfind("mouse:", 0) == 0 || token.rfind("click:", 0) == 0)
    {
        // mouse:640x360 (reference pixels): the pointer there, clicked with click:
        float x = 0, y = 0;
        if (sscanf(token.c_str() + 6, "%fx%f", &x, &y) == 2)
        {
            g_scriptedCursor = true;
            g_mouseX = x;
            g_mouseY = y;
            g_mouseMoved = true;
            if (token[0] == 'c')
            {
                g_mouseClicked = true;
            }
        }
    }
    else if (token == "wheelup" || token == "wheeldown")
    {
        g_wheel += token == "wheelup" ? 1 : -1;
    }
    else if (token == "pad-back")
    {
        SDL_Event e = {};
        e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        e.gbutton.button = SDL_GAMEPAD_BUTTON_BACK;
        MenusEvent(e);
    }
    else if (token != "wait")
    {
        Log("--ui: no key \"%s\"", token.c_str());
    }
}

void PlayScript(double gameSeconds)
{
    // Each item's keys from its time of the game's (the game stands still while the menus are up: then the clock's), a third
    // of a second apart
    while (g_scriptStarted < g_options.ui.size() && gameSeconds >= g_options.ui[g_scriptStarted].first)
    {
        bool idle = g_scriptNext == g_script.size();
        std::string keys = g_options.ui[g_scriptStarted++].second;
        size_t start = 0;
        while (start <= keys.size())
        {
            size_t comma = keys.find(',', start);
            std::string token = keys.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
            if (!token.empty())
            {
                g_script.push_back(token);
            }
            if (comma == std::string::npos)
            {
                break;
            }
            start = comma + 1;
        }
        if (idle)
        {
            g_scriptAt = Clock::now();
        }
    }
    if (g_scriptNext < g_script.size() && Clock::now() >= g_scriptAt)
    {
        ScriptStep(g_script[g_scriptNext++]);
        g_scriptAt = Clock::now() + std::chrono::milliseconds(333);
    }
}

PromptStyle PadStyleOf(SDL_Gamepad* gamepad)
{
    if (gamepad == nullptr)
    {
        return PromptStyle::PlayStation;
    }
    switch (PadMap::FamilyOf(gamepad))
    {
    case PadMap::Family::PlayStation: return PromptStyle::PlayStation;
    case PadMap::Family::Nintendo: return PromptStyle::Switch;
    case PadMap::Family::Generic: break;
    }
    return PromptStyle::Xbox;
}

PromptStyle CurrentPrompts()
{
    switch (g_promptChoice)
    {
    case 1: return PromptStyle::Keyboard;
    case 2: return PromptStyle::PlayStation;
    case 3: return PromptStyle::Xbox;
    case 4: return PromptStyle::Switch;
    default: return InputLastKeyboard() ? PromptStyle::Keyboard : PadStyleOf(InputGamepad());
    }
}

// The prompts' style as the last frame of the presenter's found it, for the game's side (ps2_prompt_style)
std::atomic<int> g_promptsNow{0};

PromptStyle CurrentPadStyle()
{
    if (g_promptChoice >= 2)
    {
        return CurrentPrompts();
    }
    return InputGamepad() != nullptr ? PadStyleOf(InputGamepad()) : PromptStyle::PlayStation;
}
}

// --------------------------------------------------------------------------------------------------------------- the interface
std::string GameTitle()
{
    std::string title = WindowTitle();
    for (char& c : title)
    {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return title;
}

int& MenuScroll() { return g_scroll; }

void MenusInit()
{
    ReadOptions();
    ApplyVolume();
    SoundSetDevice(g_audioDevice);
}

void MenusGameVblank()
{
    // The saved choices of the game's settings set at its first vertical blank
    static bool applied = false;
    if (applied || g_game == nullptr)
    {
        return;
    }
    applied = true;
    for (int i = 0; i < g_game->settingCount; i++)
    {
        const Ps2GameSetting& setting = g_game->settings[i];
        const int saved = SavedGameChoice(setting);
        if (saved >= 0 && setting.set != nullptr)
        {
            setting.set(saved);
        }
    }
    g_savedGameApplied = true;
}

bool MenusOpen() { return g_open; }

bool PadBackIsSelect() { return g_backIsSelect || OwnPause(); }

InputOptions ControlOptions()
{
    InputOptions o;
    o.holdToToggle = g_holdToToggle;
    o.mouseSpeed = static_cast<float>(MouseSpeeds[g_mouseSpeed]) / 100.0f;
    o.mouseAcceleration = g_mouseAcceleration;
    o.compensateDeadzone = g_compensateDeadzone;
    return o;
}

bool MenusEvent(const SDL_Event& e)
{
    InputNoteDevice(e);
    switch (e.type)
    {
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        g_focused = false;
        ApplyVolume();
        if (g_pauseInBackground && !g_open && !g_options.headless)
        {
            if (!OwnPause())
            {
                OpenPause();
            }
            else if (!g_backgroundPaused)
            {
                // The game's own pause menu isn't opened for it: the game just waits
                g_backgroundPaused = true;
                KernelPause(true);
                SoundPause(true);
            }
        }
        return false;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        g_focused = true;
        ApplyVolume();
        if (g_backgroundPaused)
        {
            g_backgroundPaused = false;
            InputIgnoreHeld();
            KernelPause(false);
            SoundPause(false);
        }
        return false;
    case SDL_EVENT_KEY_DOWN:
    {
        // Alt+Enter, and Cmd+F: fullscreen or the window (what's held for it doesn't reach the game)
        if (!e.key.repeat && (((e.key.scancode == SDL_SCANCODE_RETURN || e.key.scancode == SDL_SCANCODE_KP_ENTER) &&
                               (e.key.mod & SDL_KMOD_ALT) != 0) ||
                              (e.key.scancode == SDL_SCANCODE_F && (e.key.mod & SDL_KMOD_GUI) != 0)))
        {
            DisplaySet(DisplaySetting::Fullscreen, DisplayGet(DisplaySetting::Fullscreen) != 0 ? 0 : 1);
            InputIgnoreHeld();
            return true;
        }
        if (!g_open)
        {
            if (!e.key.repeat && InputIsMenuKey(e.key.scancode) && !OwnPause())
            {
                OpenPause();
                return true;
            }
            // (a game with its own pause menu has no key of the runtime's for the Options: it asks for them from its own options
            // screen, ps2_open_settings)
            return false;
        }
        if (g_capturing)
        {
            if (!e.key.repeat)
            {
                g_capturedKey = e.key.scancode;
            }
            return true;
        }
        switch (e.key.scancode)
        {
        case SDL_SCANCODE_UP:
        case SDL_SCANCODE_W: Act(UiUp); break;
        case SDL_SCANCODE_DOWN:
        case SDL_SCANCODE_S: Act(UiDown); break;
        case SDL_SCANCODE_LEFT:
        case SDL_SCANCODE_A: Act(UiLeft); break;
        case SDL_SCANCODE_RIGHT:
        case SDL_SCANCODE_D: Act(UiRight); break;
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_SPACE:
            if (!e.key.repeat)
            {
                Act(UiConfirm);
            }
            break;
        case SDL_SCANCODE_ESCAPE:
            if (!e.key.repeat)
            {
                Act(UiBack);
            }
            break;
        case SDL_SCANCODE_BACKSPACE:
        case SDL_SCANCODE_DELETE:
            // On the Controls tab it clears a key; elsewhere Backspace goes back
            if (!e.key.repeat)
            {
                bool controls = g_screen == Screen::Options && !g_pages.empty() &&
                                g_pages[static_cast<size_t>(g_page)].title == "Controls";
                Act(controls || e.key.scancode == SDL_SCANCODE_DELETE ? UiClear : UiBack);
            }
            break;
        case SDL_SCANCODE_Q:
        case SDL_SCANCODE_PAGEUP: Act(UiTabPrevious); break;
        case SDL_SCANCODE_E:
        case SDL_SCANCODE_PAGEDOWN: Act(UiTabNext); break;
        case SDL_SCANCODE_TAB: Act((e.key.mod & SDL_KMOD_SHIFT) != 0 ? UiTabPrevious : UiTabNext); break;
        default:
            // The menu key (when it's another) goes back as Escape does
            if (!e.key.repeat && InputIsMenuKey(e.key.scancode))
            {
                Act(UiBack);
            }
            break;
        }
        return true;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (!g_open)
        {
            if (InputIsMenuKey(InputMouseKey(e.button.button)) && !OwnPause())
            {
                OpenPause();
                return true;
            }
            return false;
        }
        WindowToReference(e.button.x, e.button.y, &g_mouseX, &g_mouseY);
        g_scriptedCursor = false;
        if (g_capturing)
        {
            // A mouse button binds a key cell
            g_capturedKey = InputMouseKey(e.button.button);
            return true;
        }
        if (e.button.button == SDL_BUTTON_LEFT)
        {
            g_mouseClicked = true;
            g_mouseDown = true;
        }
        else if (e.button.button == SDL_BUTTON_RIGHT)
        {
            g_mouseRightClicked = true;
        }
        return true;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_LEFT)
        {
            g_mouseDown = false;
        }
        return g_open;
    case SDL_EVENT_MOUSE_MOTION:
        if (!g_open)
        {
            return false;
        }
        WindowToReference(e.motion.x, e.motion.y, &g_mouseX, &g_mouseY);
        g_mouseMoved = true;
        g_scriptedCursor = false;
        return true;
    case SDL_EVENT_MOUSE_WHEEL:
        if (!g_open)
        {
            return false;
        }
        if (!g_capturing)
        {
            float y = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
            g_wheel += y > 0 ? 1 : y < 0 ? -1 : 0;
        }
        return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (!g_open)
        {
            if (e.gbutton.button == SDL_GAMEPAD_BUTTON_BACK && !PadBackIsSelect())
            {
                OpenPause();
                return true;
            }
            // (a game with its own pause menu has Back as Select, and no button of the runtime's for the Options)
            return false;
        }
        if (g_capturing)
        {
            return true;
        }
        switch (e.gbutton.button)
        {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: Act(UiUp); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: Act(UiDown); break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: Act(UiLeft); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: Act(UiRight); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: Act(UiConfirm); break;
        case SDL_GAMEPAD_BUTTON_EAST:
        case SDL_GAMEPAD_BUTTON_NORTH:
        case SDL_GAMEPAD_BUTTON_START:
        case SDL_GAMEPAD_BUTTON_BACK: Act(UiBack); break;
        case SDL_GAMEPAD_BUTTON_WEST: Act(UiClear); break;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: Act(UiTabPrevious); break;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: Act(UiTabNext); break;
        default: break;
        }
        g_heldDirection = -1;
        return true;
    case SDL_EVENT_KEY_UP:
    case SDL_EVENT_TEXT_INPUT:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        return g_open;
    default:
        return false;
    }
}

void MenusFrame(double gameSeconds)
{
    g_promptsNow = static_cast<int>(CurrentPrompts());
    if (!g_options.ui.empty())
    {
        PlayScript(gameSeconds);
    }
    if (g_settingsAsked.exchange(false))
    {
        OpenSettings();
    }
    TakeInput();
}

bool MenusVisible() { return g_screen != Screen::None; }

bool MenusQuitting() { return g_quitting; }

std::string MenusShotDue()
{
    std::string shot;
    shot.swap(g_shotDue);
    if (shot.empty())
    {
        std::lock_guard<std::mutex> lock(g_controlShotLock);
        shot.swap(g_controlShot);
    }
    return shot;
}

void MenusShotWindow(const std::string& name)
{
    if (g_options.snapshotDir.empty())
    {
        Log("--control window: no --snapshots folder for it");
        return;
    }
    std::lock_guard<std::mutex> lock(g_controlShotLock);
    g_controlShot = g_options.snapshotDir + "/" + name + ".png";
}

// The game's prompt's opacity now (0-1), following what the game asks for (empty: none)
static f32 PromptOpacity(const std::string& asked)
{
    PromptFade& f = g_promptFade;
    Clock::time_point now = Clock::now();
    auto at = [&f, now] {
        f32 target = f.shown ? 1.0f : 0.0f;
        if (g_options.headless)
        {
            // Drawn only for the scripted pictures, each showing the prompt as it stands
            return target;
        }
        float seconds = std::chrono::duration<float>(now - f.changed).count();
        float t = std::min(1.0f, seconds / (f.shown ? PromptFadeInSeconds : PromptFadeOutSeconds));
        return f.from + (target - f.from) * t;
    };
    bool show = !asked.empty();
    if (show != f.shown || (show && asked != f.text))
    {
        f.from = asked != f.text && show ? 0.0f : at();
        f.shown = show;
        f.changed = now;
        if (show)
        {
            f.text = asked;
        }
    }
    return at();
}

// The game's crosshair over the picture's middle (ps2_set_crosshair), in the prompt's colours' outline for any background
static void DrawCrosshair(OverlayFrame& frame, const Ps2Crosshair& c, f32 left, f32 top, f32 width, f32 height)
{
    f32 x = left + width * 0.5f + c.dx, y = top + height * 0.5f + c.dy;
    f32 opacity = std::clamp(c.opacity, 0.0f, 1.0f);
    BoxStyle mark;
    mark.fill = Hex(c.rgb & 0xFFFFFF, opacity);
    mark.border = 1.0f;
    mark.borderColour = Hex(0x000000, 0.6f * opacity);
    if (c.style == 0)
    {
        f32 r = std::max(1.0f, c.size);
        mark.radius = r;
        frame.Box(x - r, y - r, 2 * r, 2 * r, mark);
        return;
    }
    f32 arm = std::max(1.0f, c.size), gap = std::max(0.0f, c.gap), t = std::max(1.0f, c.thickness);
    frame.Box(x - gap - arm, y - t * 0.5f, arm, t, mark);
    frame.Box(x + gap, y - t * 0.5f, arm, t, mark);
    frame.Box(x - t * 0.5f, y - gap - arm, t, arm, mark);
    frame.Box(x - t * 0.5f, y + gap, t, arm, mark);
}

void MenusDraw(OverlayDevice& device, int pixelWidth, int pixelHeight, float pixelScale, const SDL_FRect& picture)
{
    NoteWindow(pixelWidth, pixelHeight, pixelScale);
    f32 promptOpacity = PromptOpacity(g_screen == Screen::None ? InputPrompt() : std::string());
    Ps2Crosshair crosshair;
    {
        std::lock_guard<std::mutex> lock(g_crosshairLock);
        crosshair = g_crosshair;
    }
    bool crosshairShown = g_screen == Screen::None && crosshair.visible != 0 && crosshair.opacity > 0.0f;
    if (g_screen == Screen::None && promptOpacity <= 0.0f && !crosshairShown)
    {
        return;
    }
    static OverlayFrame frame;
    frame.Clear();
    if (g_screen == Screen::None)
    {
        f32 left, top, right, bottom;
        PixelsToReference(picture.x, picture.y, &left, &top);
        PixelsToReference(picture.x + picture.w, picture.y + picture.h, &right, &bottom);
        if (crosshairShown)
        {
            DrawCrosshair(frame, crosshair, left, top, right - left, bottom - top);
        }
        if (promptOpacity > 0.0f)
        {
            DrawGamePrompt(frame, g_promptFade.text, promptOpacity, left, top, right - left, bottom - top);
        }
    }
    else
    {
        MenuView view{};
        view.screen = g_screen;
        view.pages = &g_pages;
        view.page = g_page;
        view.row = g_row;
        view.column = g_column;
        view.capturing = g_capturing;
        view.keeping = g_keeping;
        float waited = std::chrono::duration<float>(Clock::now() - g_keepStart).count();
        view.keepSecondsLeft = g_keeping ? static_cast<int>(KeepSeconds - waited + 0.999f) : 0;
        float flash = std::chrono::duration<float>(Clock::now() - g_flashStart).count();
        view.flashRows[0] = g_flashRows[0];
        view.flashRows[1] = g_flashRows[1];
        view.flashOn = flash < 0.6f && (static_cast<int>(flash * 10.0f) & 1) == 0;
        view.pageChanges = g_pageChanges;
        view.pauseItems = g_pauseItems;
        view.pauseSelected = g_pauseSelected;
        view.confirmingQuit = g_confirmingQuit;
        view.boxChoice = g_boxChoice;
        view.prompts = CurrentPrompts();
        view.live = g_live;
        view.padStyle = CurrentPadStyle();
        g_regions.clear();
        DrawMenus(frame, view, g_regions);
        if (g_scriptedCursor)
        {
            bool over = false;
            for (const HitRegion& region : g_regions)
            {
                over = over || region.Contains(g_mouseX, g_mouseY);
            }
            DrawCursor(frame, g_mouseX, g_mouseY, over);
        }
    }
    DrawOverlay(frame, device, pixelWidth, pixelHeight, pixelScale);
}

std::string PadControlText(PadControl control, PromptStyle style)
{
    bool ps = style == PromptStyle::PlayStation, sw = style == PromptStyle::Switch;
    switch (control)
    {
    case PadControl::None: return "-";
    case PadControl::South:
    case PadControl::East:
    case PadControl::West:
    case PadControl::North: return "";
    case PadControl::LeftShoulder: return ps ? "L1" : sw ? "L" : "LB";
    case PadControl::RightShoulder: return ps ? "R1" : sw ? "R" : "RB";
    case PadControl::LeftTrigger: return ps ? "L2" : sw ? "ZL" : "LT";
    case PadControl::RightTrigger: return ps ? "R2" : sw ? "ZR" : "RT";
    case PadControl::Start: return ps ? "Start" : sw ? "Plus" : "Menu";
    case PadControl::BackAsSelect:
        return !PadBackIsSelect() ? "-" : ps ? "Select" : sw ? "Minus" : "View";
    case PadControl::BackAsMenu:
        // With the game's own pause menu it's the gamepad's Start
        if (OwnPause())
        {
            return ps ? "Start" : sw ? "Plus" : "Menu";
        }
        return g_backIsSelect ? "-" : ps ? "Select" : sw ? "Minus" : "View";
    case PadControl::LeftStick: return ps ? "L3" : "LS";
    case PadControl::RightStick: return ps ? "R3" : "RS";
    case PadControl::DpadUp: return "D-pad up";
    case PadControl::DpadDown: return "D-pad down";
    case PadControl::DpadLeft: return "D-pad left";
    case PadControl::DpadRight: return "D-pad right";
    case PadControl::LeftStickUp: return "Left stick up";
    case PadControl::LeftStickDown: return "Left stick down";
    case PadControl::LeftStickLeft: return "Left stick left";
    case PadControl::LeftStickRight: return "Left stick right";
    case PadControl::RightStickUp: return "Right stick up";
    case PadControl::RightStickDown: return "Right stick down";
    case PadControl::RightStickLeft: return "Right stick left";
    case PadControl::RightStickRight: return "Right stick right";
    case PadControl::PaddleRight1: return "R paddle 1";
    case PadControl::PaddleLeft1: return "L paddle 1";
    case PadControl::PaddleRight2: return "R paddle 2";
    case PadControl::PaddleLeft2: return "L paddle 2";
    }
    return "-";
}

// ------------------------------------------------------------------------------------------------------------- the launcher's
namespace
{
std::string Json(const std::string& text)
{
    std::string out = "\"";
    for (unsigned char c : text)
    {
        if (c == '"' || c == '\\')
        {
            out += '\\';
            out += static_cast<char>(c);
        }
        else if (c < 0x20)
        {
            char escaped[8];
            std::snprintf(escaped, sizeof(escaped), "\\u%04x", c);
            out += escaped;
        }
        else
        {
            out += static_cast<char>(c);
        }
    }
    return out + "\"";
}

// The Options' pages and the Extras' (their rows as the menus have them)
std::vector<Page> LauncherPages()
{
    BuildOptions();
    std::vector<Page> pages = g_pages;
    if (HasExtras())
    {
        BuildExtras();
        pages.insert(pages.end(), g_pages.begin(), g_pages.end());
    }
    g_pages.clear();
    return pages;
}
}

void MenusPrintJson()
{
    std::string out = "{\"title\": " + Json(WindowTitle()) + ", \"pages\": [";
    std::vector<Page> pages = LauncherPages();
    for (size_t p = 0; p < pages.size(); p++)
    {
        out += (p == 0 ? "" : ", ") + std::string("{\"title\": ") + Json(pages[p].title) + ", \"rows\": [";
        bool first = true;
        for (const Row& row : pages[p].rows)
        {
            if (row.kind == RowHeader || (row.shown && !row.shown()))
            {
                continue;
            }
            out += (first ? "" : ", ") + std::string("{\"label\": ") + Json(row.label) +
                   ", \"description\": " + Json(row.description);
            first = false;
            switch (row.kind)
            {
            case RowChoice:
            case RowSlider:
            {
                out += std::string(", \"kind\": ") + (row.kind == RowChoice ? "\"choice\"" : "\"slider\"") +
                       ", \"value\": " + std::to_string(row.get()) + ", \"minimum\": " + std::to_string(row.minimum) +
                       ", \"maximum\": " + std::to_string(row.maximum) + ", \"choices\": [";
                if (row.kind == RowChoice)
                {
                    for (int v = row.minimum; v <= row.maximum; v++)
                    {
                        out += (v == row.minimum ? "" : ", ") + Json(row.valueText(v));
                    }
                }
                out += "]";
                break;
            }
            case RowBinding:
                out += ", \"kind\": \"binding\", \"action\": " + std::to_string(row.action) + ", \"keys\": [" +
                       Json(InputKeyName(InputActionKey(row.action, 0))) + ", " +
                       Json(InputKeyName(InputActionKey(row.action, 1))) + "], \"group\": " +
                       Json(InputActionGroup(row.action));
                break;
            case RowHeading: out += ", \"kind\": \"heading\""; break;
            default: out += ", \"kind\": \"action\""; break;
            }
            out += "}";
        }
        out += "]}";
    }
    out += "]}\n";
    std::fputs(out.c_str(), stdout);
    std::fflush(stdout);
}

bool MenusSetFromLauncher(const std::string& page, const std::string& label, int value)
{
    std::vector<Page> pages = LauncherPages();
    for (const Page& p : pages)
    {
        if (p.title != page)
        {
            continue;
        }
        for (const Row& row : p.rows)
        {
            if (row.label != label)
            {
                continue;
            }
            if (row.kind == RowAction && row.activate)
            {
                row.activate();
                return true;
            }
            if ((row.kind == RowChoice || row.kind == RowSlider) && row.set && value >= row.minimum && value <= row.maximum)
            {
                row.set(value);
                return true;
            }
            Log("--menu-set: %s / %s can't be set to %d", page.c_str(), label.c_str(), value);
            return false;
        }
    }
    Log("--menu-set: no row %s / %s", page.c_str(), label.c_str());
    return false;
}

// ------------------------------------------------------------------------------------- the Options as text (ps2/runtime.h)
namespace
{
// The visible rows of a page, by their place in the page
std::vector<int> NativeRows(int page)
{
    std::vector<int> out;
    if (page < 0 || page >= static_cast<int>(g_pages.size()))
    {
        return out;
    }
    const std::vector<Row>& rows = g_pages[static_cast<size_t>(page)].rows;
    for (size_t i = 0; i < rows.size(); i++)
    {
        if (Shown(rows[i]) && rows[i].kind != RowHeader)
        {
            out.push_back(static_cast<int>(i));
        }
    }
    return out;
}

Row* NativeRow(int page, int row)
{
    const std::vector<int> rows = NativeRows(page);
    if (row < 0 || row >= static_cast<int>(rows.size()))
    {
        return nullptr;
    }
    return &g_pages[static_cast<size_t>(page)].rows[static_cast<size_t>(rows[static_cast<size_t>(row)])];
}

std::string NativeValue(const Row& row)
{
    if (row.kind == RowBinding)
    {
        // The keys and the controller's control, each shown only when there is one
        std::string text;
        const auto add = [&text](const std::string& part) {
            if (!part.empty())
            {
                text += (text.empty() ? "" : "  /  ") + part;
            }
        };
        for (int column = 0; column < ColumnPad; column++)
        {
            add(InputKeyName(InputActionKey(row.action, column)));
        }
        add(PadControlText(InputActionPad(row.action), PromptStyle::Keyboard));
        return text;
    }
    if ((row.kind == RowChoice || row.kind == RowSlider) && row.get && row.valueText)
    {
        return row.valueText(row.get());
    }
    return {};
}
}

int NativeKeepOnly(const char* title)
{
    for (size_t i = g_pages.size(); i-- > 0;)
    {
        if (g_pages[i].title != title)
        {
            g_pages.erase(g_pages.begin() + static_cast<long>(i));
        }
    }
    return static_cast<int>(g_pages.size());
}

int NativeOpen()
{
    BuildOptions();
    // A page with nothing on it now is not listed (every setting of a tab can be off its page at once: Ps2GameSetting's `visible`)
    for (size_t i = g_pages.size(); i-- > 0;)
    {
        const std::vector<Row>& rows = g_pages[i].rows;
        if (!rows.empty() && std::none_of(rows.begin(), rows.end(), [](const Row& r) { return Shown(r) && r.kind != RowHeading && r.kind != RowHeader; }))
        {
            g_pages.erase(g_pages.begin() + static_cast<long>(i));
        }
    }
    return static_cast<int>(g_pages.size());
}

// A page taken out of the list (the Custom difficulty numbers are chosen where a scenario starts, not in the options)
int NativeRemove(const char* title)
{
    for (size_t i = g_pages.size(); i-- > 0;)
    {
        if (g_pages[i].title == title)
        {
            g_pages.erase(g_pages.begin() + static_cast<long>(i));
        }
    }
    return static_cast<int>(g_pages.size());
}

const char* NativePageTitle(int page)
{
    return page >= 0 && page < static_cast<int>(g_pages.size()) ? g_pages[static_cast<size_t>(page)].title.c_str() : "";
}

int NativeRowCount(int page) { return static_cast<int>(NativeRows(page).size()); }

bool NativeRowText(int page, int row, Ps2SettingsRow* out)
{
    const Row* r = NativeRow(page, row);
    if (r == nullptr)
    {
        return false;
    }
    // The text outlives the call: the last rows' strings are kept (a screen reads a page's rows one after another)
    static std::string values[64];
    static int next = 0;
    std::string& value = values[static_cast<size_t>(next++ % 64)];
    value = NativeValue(*r);
    out->label = r->label.c_str();
    out->value = value.c_str();
    out->description = r->description.c_str();
    out->kind = r->kind == RowHeading ? 0 : r->kind == RowAction ? 2 : r->kind == RowBinding ? 3 : 1;
    out->place = 0;
    out->maximum = 0;
    out->bar = 0;
    out->enabled = Enabled(*r) ? 1 : 0;
    out->changed = (r->kind == RowChoice || r->kind == RowSlider) && r->initial >= 0 && r->get && r->get() != r->initial ? 1 : 0;
    if ((r->kind == RowChoice || r->kind == RowSlider) && r->get)
    {
        out->place = std::clamp(r->get(), r->minimum, r->maximum) - r->minimum;
        out->maximum = r->maximum - r->minimum;
        // Numbers in a row (a volume, a percentage) are a bar: every value's text is a number, perhaps with a sign or a percent
        bool numbers = r->valueText && out->maximum >= 3 && out->maximum <= 40;
        for (int v = r->minimum; numbers && v <= r->maximum; v++)
        {
            const std::string text = r->valueText(v);
            size_t digits = 0;
            for (char ch : text)
            {
                digits += ch >= '0' && ch <= '9' ? 1 : 0;
                numbers = numbers && ((ch >= '0' && ch <= '9') || ch == '.' || ch == ',' || ch == '+' || ch == '-' || ch == '%' || ch == ' ');
            }
            numbers = numbers && digits > 0;
        }
        out->bar = r->kind == RowSlider || numbers ? 1 : 0;
    }
    return true;
}

void NativeChange(int page, int row, int by)
{
    if (Row* r = NativeRow(page, row))
    {
        Step(*r, by);
    }
}

void NativeActivate(int page, int row)
{
    if (Row* r = NativeRow(page, row))
    {
        Activate(*r);
    }
}
}

namespace Ps2::Ui
{
namespace
{
// A binding row's cell as text, the strings kept for a while (a screen reads a page's rows one after another)
const char* Kept(const std::string& text)
{
    static std::string values[32];
    static int next = 0;
    std::string& value = values[static_cast<size_t>(next++ % 32)];
    value = text;
    return value.c_str();
}
}

const char* NativeBindingKey(int page, int row, int column)
{
    const Row* r = NativeRow(page, row);
    return r != nullptr && r->kind == RowBinding && column >= 0 && column < ColumnPad ? Kept(InputKeyName(InputActionKey(r->action, column)))
                                                                                       : "";
}

const char* NativeBindingPad(int page, int row)
{
    const Row* r = NativeRow(page, row);
    return r != nullptr && r->kind == RowBinding ? Kept(PadControlText(InputActionPad(r->action), PromptStyle::Keyboard)) : "";
}

void NativeBind(int page, int row, int column, int source, int code)
{
    const Row* r = NativeRow(page, row);
    if (r != nullptr && r->kind == RowBinding && column >= 0 && column < ColumnPad)
    {
        InputBindKey(r->action, column, source == 1 ? InputMouseKey(code) : code);
    }
}

void NativeClearKey(int page, int row, int column)
{
    const Row* r = NativeRow(page, row);
    if (r != nullptr && r->kind == RowBinding && column >= 0 && column < ColumnPad)
    {
        InputClearKey(r->action, column);
    }
}
}

extern "C" int ps2_settings_binding_columns(void) { return Ps2::Ui::ColumnPad; }
extern "C" const char* ps2_settings_binding_key(int page, int row, int column) { return Ps2::Ui::NativeBindingKey(page, row, column); }
extern "C" const char* ps2_settings_binding_pad(int page, int row) { return Ps2::Ui::NativeBindingPad(page, row); }
extern "C" void ps2_settings_bind(int page, int row, int column, int source, int code) { Ps2::Ui::NativeBind(page, row, column, source, code); }
extern "C" void ps2_settings_reset_row(int page, int row)
{
    if (Ps2::Ui::Row* r = Ps2::Ui::NativeRow(page, row); r != nullptr && r->initial >= 0 && r->set && Ps2::Ui::Enabled(*r))
    {
        r->set(r->initial);
    }
}
extern "C" void ps2_settings_clear_key(int page, int row, int column) { Ps2::Ui::NativeClearKey(page, row, column); }
extern "C" void ps2_open_settings(void)
{
    Ps2::Ui::g_context = Ps2::Ui::SettingsContext::Title;
    Ps2::Ui::g_settingsAsked = true;
}
extern "C" int ps2_settings_open(void)
{
    Ps2::Ui::g_context = Ps2::Ui::SettingsContext::Play;
    Ps2::Ui::NativeOpen();
    return Ps2::Ui::NativeRemove("Difficulty");
}
extern "C" int ps2_settings_open_rules(void)
{
    // The main menu's settings with only the Rules page: what the scenario select's Rules button shows
    Ps2::Ui::g_context = Ps2::Ui::SettingsContext::Title;
    const int count = Ps2::Ui::NativeOpen();
    (void)count;
    return Ps2::Ui::NativeKeepOnly("Difficulty");
}
extern "C" int ps2_settings_open_title(void)
{
    Ps2::Ui::g_context = Ps2::Ui::SettingsContext::Title;
    Ps2::Ui::NativeOpen();
    return Ps2::Ui::NativeRemove("Difficulty");
}
extern "C" int ps2_settings_in_play(void) { return Ps2::Ui::g_context == Ps2::Ui::SettingsContext::Play ? 1 : 0; }
extern "C" const char* ps2_settings_page_title(int page) { return Ps2::Ui::NativePageTitle(page); }
extern "C" int ps2_settings_row_count(int page) { return Ps2::Ui::NativeRowCount(page); }
extern "C" int ps2_settings_row(int page, int row, Ps2SettingsRow* out) { return Ps2::Ui::NativeRowText(page, row, out) ? 1 : 0; }
extern "C" void ps2_settings_change(int page, int row, int by) { Ps2::Ui::NativeChange(page, row, by); }
extern "C" void ps2_settings_activate(int page, int row) { Ps2::Ui::NativeActivate(page, row); }



extern "C" int ps2_prompt_choice(void) { return Ps2::Ui::g_promptChoice; }
extern "C" void ps2_set_prompt_choice(int choice)
{
    Ps2::Ui::g_promptChoice = std::clamp(choice, 0, 4);
    Ps2::Ui::SaveOptions();
}
extern "C" const char* ps2_settings_directory(void)
{
    static std::string directory;
    directory = Ps2::g_options.settingsDir;
    return directory.c_str();
}

extern "C" int ps2_prompt_style(void)
{
    // A style chosen is that one; the automatic one is the device used last, as the presenter found it
    using namespace Ps2::Ui;
    return g_promptChoice >= 1 && g_promptChoice <= 4 ? static_cast<int>(CurrentPrompts()) : g_promptsNow.load();
}

extern "C" void ps2_set_crosshair(const Ps2Crosshair* crosshair)
{
    std::lock_guard<std::mutex> lock(Ps2::Ui::g_crosshairLock);
    Ps2::Ui::g_crosshair = *crosshair;
}
