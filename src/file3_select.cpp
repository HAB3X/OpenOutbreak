// File 3's scenario select: the game's own select (the demo overlay's screen 8, five or six of File 2's cards) is covered by ours, which lists
// every scenario of both games (the registry, config/file3.toml) in two columns, File 1's and File 2's, and takes the choice back to the game.
// Keyboard, mouse and pad all work (src/ui_kit.h); right click does nothing. See docs/file3-architecture.md.
#include "file3.h"
#include "file3_ui.h"

#include "native_settings.h"
#include "pointer.h"
#include "text_map.h"
#include "ps2/runtime.h"
#include "ui_kit.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace File3
{
namespace
{
// File 2's select (the demo overlay BIN/1.DAT): the word holding its state's address, the state's byte saying which select is up (8: the scenario
// select), and the byte the game writes the chosen scenario's number to when a card is confirmed
constexpr uint32_t SelectWord = 0x24B080, ScreenByte = 8, CardCursor = 0x264;
constexpr uint8_t ScenarioScreen = 8;
const char* const SelectOverlay = "BIN/1.DAT";

struct State
{
    bool up = false;            // our screen is up
    int column = 0, row = 0;    // the cursor: the source's column, the row in it
    float glideY = 0;           // the highlight, gliding
    Ui::Pad pad;
    int mouseX = -1, mouseY = -1;
    int leaving = 0;            // frames of waiting for the pad to be let go after the choice
    int chosen = -1;            // the scenario chosen (stays until the game starts it)
} g;

bool SelectUp()
{
    if (!Pointer::OverlayLoaded(SelectOverlay))
    {
        return false;
    }
    const uint32_t state = rd32(SelectWord) & 0x1FFFFFFFu;
    return state != 0 && state < 0x1FFFFF0u && rd8(state + ScreenByte) == ScenarioScreen;
}

// The scenarios of one source, in registry order
std::vector<const Scenario*> Column(Source source)
{
    std::vector<const Scenario*> out;
    for (size_t i = 0; i < Current().count; i++)
    {
        if (Current().scenarios[i].source == source)
        {
            out.push_back(&Current().scenarios[i]);
        }
    }
    return out;
}

constexpr Ui::Rect ColumnBox[2] = {{24, 60, 316, 356}, {324, 60, 616, 356}};
constexpr int RowTop = 92, RowHeight = 36;

Ui::Rect RowBox(int column, int row)
{
    return {ColumnBox[column].x0 + 6, RowTop + row * RowHeight, ColumnBox[column].x1 - 6, RowTop + (row + 1) * RowHeight - 2};
}

const Scenario* At(const std::vector<const Scenario*> columns[2], int column, int row)
{
    return row >= 0 && row < static_cast<int>(columns[column].size()) ? columns[column][static_cast<size_t>(row)] : nullptr;
}

void Draw(Ps2Cpu* c, const std::vector<const Scenario*> columns[2])
{
    Ui::Backdrop(c);
    Ui::Header(c, "SCENARIO SELECT", "OpenOutbreak");
    const char* const titles[2] = {"FILE 1", "FILE 2"};
    const uint32_t colours[2] = {Ui::Colour::File1, Ui::Colour::File2};
    for (int col = 0; col < 2; col++)
    {
        Ui::Panel(c, ColumnBox[col]);
        NativeSettings::DrawText(c, ColumnBox[col].x0 + 12, ColumnBox[col].y0 + 8, colours[col], titles[col], 0x14);
        NativeSettings::DrawBox(c, ColumnBox[col].x0 + 8, ColumnBox[col].y0 + 30, ColumnBox[col].x1 - 8, ColumnBox[col].y0 + 31, colours[col]);
    }
    const Ui::Rect here = RowBox(g.column, g.row);
    g.glideY = Ui::Glide(g.glideY, static_cast<float>(here.y0));
    Ui::Highlight(c, {here.x0, static_cast<int>(g.glideY), here.x1, static_cast<int>(g.glideY) + (here.y1 - here.y0)});
    for (int col = 0; col < 2; col++)
    {
        for (int row = 0; row < static_cast<int>(columns[col].size()); row++)
        {
            char note[16];
            std::snprintf(note, sizeof(note), "%d", columns[col][static_cast<size_t>(row)]->number);
            const bool hover = RowBox(col, row).Contains(g.mouseX, g.mouseY);
            Ui::Row(c, RowBox(col, row), col == g.column && row == g.row, hover, columns[col][static_cast<size_t>(row)]->name, note, Ui::Colour::Dim);
        }
    }
    if (const Scenario* s = At(columns, g.column, g.row))
    {
        Ui::Panel(c, {24, 364, 616, 404});
        char line[96];
        std::snprintf(line, sizeof(line), "%s   scenario %d   %s", s->name, s->number, s->source == Source::File1 ? "File 1" : "File 2");
        NativeSettings::DrawText(c, 36, 376, Ui::Colour::Text, Ui::Fit(line, 568), 0x14);
    }
    Ui::Footer(c, "");
    int x = 24;
    x = Ui::Hint(c, x, 420, "ENTER", "Choose");
    x = Ui::Hint(c, x, 420, "ARROWS", "Move");
    Ui::Hint(c, x, 420, "SHIFT", "Back");
}

void Choose(Ps2Cpu* c, const Scenario& s)
{
    g.chosen = s.number;
    g.leaving = 1;
    NativeSettings::PlaySound(c, NativeSettings::MenuSound::Choose);
}
}

int Chosen() { return g.chosen; }
bool SelectCovering() { return g.up || g.leaving > 0; }

namespace
{
void Frame(Ps2Cpu* c)
{
    if (!Active())
    {
        return;
    }
    const bool up = SelectUp();
    if (!up)
    {
        g.leaving = 0;
        if (g.up)
        {
            g.up = false;
            Pointer::Claim(false);
            ps2_capture_pad(0);
        }
        return;
    }
    if (!g.up && g.leaving == 0)
    {
        g.up = true;
        g.chosen = -1;
        g.column = g.row = 0;
        g.glideY = static_cast<float>(RowBox(0, 0).y0);
        g.pad = Ui::Pad{};
        g.pad.held = static_cast<uint32_t>(ps2_read_pad());      // (a button still down from the title is not a press)
        ps2_capture_pad(1);
        Pointer::Claim(true);
    }
    if (g.leaving > 0)
    {
        // The choice is made: the game is given its own confirm once the key is let go (a new press for it), then our screen stays covered over
        // the game's until the game moves to its character select
        if (g.leaving == 1 && (static_cast<uint32_t>(ps2_read_pad()) & 0xF008u) == 0)
        {
            // the game's own cursor goes to its first card (Training Ground, always open) and it is given its confirm: it goes on to its
            // character select, and the scenario it starts is the one chosen here (File3::StageHook)
            wr8((rd32(SelectWord) & 0x1FFFFFFFu) + CardCursor, 0);
            ps2_capture_pad(0);
            Pointer::Claim(false);
            ps2_press_buttons(1u << 13, 0.12);
            g.leaving = 2;
        }
        const std::vector<const Scenario*> shown[2] = {Column(Source::File1), Column(Source::File2)};
        Draw(c, shown);
        return;
    }
    std::vector<const Scenario*> columns[2] = {Column(Source::File1), Column(Source::File2)};
    Ui::Input in = g.pad.Read();
    if (in.moved)
    {
        g.mouseX = in.mouseX;
        g.mouseY = in.mouseY;
    }
    // the pointer over a row sets the cursor
    if (in.moved)
    {
        for (int col = 0; col < 2; col++)
        {
            for (int row = 0; row < static_cast<int>(columns[col].size()); row++)
            {
                if (RowBox(col, row).Contains(g.mouseX, g.mouseY))
                {
                    g.column = col;
                    g.row = row;
                }
            }
        }
    }
    const auto clampRow = [&]() { g.row = std::clamp(g.row, 0, std::max(0, static_cast<int>(columns[g.column].size()) - 1)); };
    int move = 0;
    if (in.up) move--;
    if (in.down) move++;
    move += in.wheel;
    if (move != 0)
    {
        const int size = static_cast<int>(columns[g.column].size());
        g.row = ((g.row + move) % size + size) % size;
        NativeSettings::PlaySound(c, NativeSettings::MenuSound::Move);
    }
    if (in.left || in.right)
    {
        g.column = std::clamp(g.column + (in.right ? 1 : -1), 0, 1);
        clampRow();
        NativeSettings::PlaySound(c, NativeSettings::MenuSound::Move);
    }
    bool confirm = in.confirm;
    if (in.clicked)
    {
        for (int col = 0; col < 2; col++)
        {
            for (int row = 0; row < static_cast<int>(columns[col].size()); row++)
            {
                if (RowBox(col, row).Contains(in.clickX, in.clickY))
                {
                    g.column = col;
                    g.row = row;
                    confirm = true;
                }
            }
        }
    }
    if (const Scenario* s = At(columns, g.column, g.row); s != nullptr && confirm)
    {
        Choose(c, *s);
    }
    if (in.back)
    {
        // back to the title: the game gets its own cross
        NativeSettings::PlaySound(c, NativeSettings::MenuSound::Back);
        ps2_capture_pad(0);
        Pointer::Claim(false);
        g.up = false;
        ps2_press_buttons(1u << 14, 0.12);
        return;
    }

    Draw(c, columns);
}
}

void SelectFrame(Ps2Cpu* c)
{
    Frame(c);
    TextMap::Hide(g.up);       // (the game's own text under our screen is not drawn)
}
}
