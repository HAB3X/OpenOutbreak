// Hold a key to see every control (item 60). While the key is held in play, a panel at the left of the picture lists what each
// button of the game does and which key, mouse button or pad button gives it, as the player has bound them: the keys are asked of the
// runtime for the style of prompts in use (keyboard and mouse, PlayStation, Xbox or Switch).
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "hud.h"
#include "mod_settings.h"

#include <cstring>

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
constexpr const char* ControlName = "bindings_overlay";

// What each is called in the game, and the PS2 button or stick it is (ps2_control_name's names)
struct Entry
{
    const char* label;
    const char* press;
};
const Entry Entries[] = {{"Move", "left"},         {"Run", "cross"},        {"Action, attack", "circle"}, {"Ready weapon", "r1"},
                         {"Ready forward", "r2"},  {"Reload", "l1"},        {"Ad-lib", "square"},         {"Map", "triangle"},
                         {"Call partner", "l2"},   {"Appeals", "right"},    {"Status screen", "start"},   {"Pause menu", "select"}};

constexpr int Left = 16, Top = 56, RowHeight = 22, Pad = 8, Letter = 10, LabelWidth = 15 * Letter, KeyWidth = 14 * Letter;

void Draw(Ps2Cpu* c)
{
    if (g_row < 0 || ModSettings::Choice(g_row) == 0 || ps2_control_held(ControlName) == 0 || !BiohazardControls::InPlay())
    {
        return;
    }
    const int style = ps2_prompt_style();
    const int rows = static_cast<int>(sizeof(Entries) / sizeof(Entries[0]));
    const int width = LabelWidth + KeyWidth + 2 * Pad;
    Hud::Box(c, Left, Top, Left + width, Top + (rows + 1) * RowHeight + 2 * Pad, Hud::Rgb(8, 14, 32, 0x58));
    Hud::Text(c, Left + Pad, Top + Pad, Hud::Rgb(255, 200, 80), "Controls");
    for (int i = 0; i < rows; i++)
    {
        char key[48] = "";
        ps2_control_name(Entries[i].press, style, key, sizeof(key));
        if (style == 0 && std::strcmp(Entries[i].press, "right") == 0)
        {
            std::strcpy(key, "1 to 4"); // the right stick's four ways are the appeals on the keys 1 to 4
        }
        const int y = Top + Pad + (i + 1) * RowHeight;
        Hud::Text(c, Left + Pad, y, Hud::Rgb(235, 235, 235), Entries[i].label);
        Hud::Text(c, Left + Pad + LabelWidth, y, Hud::Rgb(110, 235, 130), key[0] != 0 ? key : "-");
    }
}
}

void BindingsAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Controls", "Hold a key for the controls",
                              "Hold H to list the controls", OffOn, 0});
    Hud::Add(Draw, Hud::Place::Screen);
}

void BindingsControls(std::vector<Ps2GameControl>& controls, int playMode)
{
    controls.push_back({ControlName, "Show the controls (Comfort, hold)", "port", "H", playMode});
}
}
