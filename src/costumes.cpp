// The costume picker on the character select (costumes.h)
#include "costumes.h"

#include "mod_settings.h"
#include "native_settings.h"

namespace Costumes
{
namespace
{
const Layout* g_layout = nullptr;
int g_row = -1;
// The select's tick's work areas, as of its last tick
uint32_t g_w = 0, g_s = 0;

const char* const OffOn[] = {"Off", "On", nullptr};
const char* const Names[] = {"TYPE-A", "TYPE-B", "TYPE-C"};

constexpr uint32_t Choosing = 1;
constexpr int Types = 3;
constexpr uint32_t ExtraCharacters = 8;

// The box, in the picture's 640 x 448: under the highlighted figure, where the game puts its costume's name
constexpr int CenterX = 213, Top = 228, Width = 84, RowHeight = 13, Margin = 4;

// The picker as it stands: a row for each unlocked costume of the highlighted character
struct Panel
{
    int type[Types] = {};   // the costume (0 A, 1 B, 2 C) of each row
    int rows = 0;
    int choice = 0;         // the row chosen
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;

    int RowTop(int row) const { return y0 + Margin + row * RowHeight; }
};

bool Plausible(uint32_t address) { return address >= 0x100000 && address < 0x2000000; }

// The picker, when the select is up with a character to choose a costume for; false when the setting is off, another step is on, or the
// highlighted character has one costume only
bool Read(Panel& panel)
{
    if (g_layout == nullptr || g_row < 0 || ModSettings::Choice(g_row) == 0 || !Plausible(g_w) || !Plausible(g_s) ||
        rd8(g_s + g_layout->step) != Choosing)
    {
        return false;
    }
    const uint32_t character = rd8(g_w + g_layout->character);
    if (character >= ExtraCharacters || rd32(g_s + g_layout->costumeCount + 4 * character) < 2)
    {
        return false;
    }
    for (int type = 0; type < Types; type++)
    {
        if (rd32(g_s + g_layout->costumes + 4 * (character * Types + static_cast<uint32_t>(type))) != 0)
        {
            panel.type[panel.rows++] = type;
        }
    }
    panel.choice = rd8(g_w + g_layout->choice);
    panel.x0 = CenterX - Width / 2;
    panel.x1 = CenterX + Width / 2;
    panel.y0 = Top;
    panel.y1 = Top + 2 * Margin + panel.rows * RowHeight;
    return panel.rows >= 2 && panel.choice < panel.rows;
}

constexpr uint32_t PanelFill = 0x50402010, PanelFrame = 0x80D09060, RowFill = 0x70B07020, White = 0x80808080, Grey = 0x80686868;
constexpr int FrameWidth = 2, TextSize = 0x0E;

void Draw(Ps2Cpu* c, const Panel& panel)
{
    NativeSettings::DrawBox(c, panel.x0, panel.y0, panel.x1, panel.y1, PanelFill);
    NativeSettings::DrawBox(c, panel.x0, panel.y0, panel.x1, panel.y0 + FrameWidth, PanelFrame);
    NativeSettings::DrawBox(c, panel.x0, panel.y1 - FrameWidth, panel.x1, panel.y1, PanelFrame);
    NativeSettings::DrawBox(c, panel.x0, panel.y0, panel.x0 + FrameWidth, panel.y1, PanelFrame);
    NativeSettings::DrawBox(c, panel.x1 - FrameWidth, panel.y0, panel.x1, panel.y1, PanelFrame);
    for (int row = 0; row < panel.rows; row++)
    {
        const int top = panel.RowTop(row);
        const bool chosen = row == panel.choice;
        if (chosen)
        {
            NativeSettings::DrawBox(c, panel.x0 + FrameWidth, top, panel.x1 - FrameWidth, top + RowHeight, RowFill);
        }
        NativeSettings::DrawText(c, panel.x0 + 14, top, chosen ? White : Grey, Names[panel.type[row]], TextSize);
    }
}
}

void AddSettings()
{
    // Only where the select's work area is known (File 1): elsewhere the row is not offered and the select runs as the game made it.
    // Parked at the owner's word (2026-12-08): offered in test runs only
    if (!ModSettings::ParkedOffered() || g_layout == nullptr || g_layout->costumes == 0)
    {
        return;
    }
    g_row = ModSettings::Add({"Gameplay", "Character select", "Costume choice",
                              "Lists the costumes you have unlocked under the highlighted character, to choose with the pad, the keys or the mouse",
                              OffOn, 0});
}

void Use(const Layout& layout) { g_layout = &layout; }

void Step(Ps2Cpu* c, Ps2Function original)
{
    g_w = c->r[4].uw[0];
    g_s = c->r[5].uw[0];
    original(c);
    Panel panel;
    if (Read(panel))
    {
        Draw(c, panel);
    }
}

void Targets(Pointer::Screen& screen)
{
    Panel panel;
    if (!Read(panel))
    {
        return;
    }
    screen.moveSound = {g_layout->sound, 2};
    for (int row = 0; row < panel.rows; row++)
    {
        const float top = static_cast<float>(panel.RowTop(row));
        // A click confirms the character in this costume, as a click on a portrait does; the wheel steps the choice as the pad's
        // up and down do
        Pointer::Target& target = screen.Item({static_cast<float>(panel.x0), top, static_cast<float>(panel.x1), top + RowHeight},
                                              g_w + g_layout->choice, 1, row, Pointer::Circle);
        target.wheelUp = Pointer::Up;
        target.wheelDown = Pointer::Down;
    }
}
}
