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
    bool rooms = false;         // the room browser is up (over the scenario list)
    int roomScenario = -1;
    std::vector<RoomRef> roomList;
    int roomIndex = 0;
    float tileX = 0, tileY = 0; // its highlight, gliding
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

// the footer's Rooms hint (a click on it opens the room browser as its key does)
Ui::Rect RoomsHint() { return {292, 420, 390, 440}; }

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
        std::snprintf(line, sizeof(line), "%s   scenario %d   %s   %zu rooms", s->name, s->number, s->source == Source::File1 ? "File 1" : "File 2",
                      RoomsOf(s->number).size());
        NativeSettings::DrawText(c, 36, 376, Ui::Colour::Text, Ui::Fit(line, 568), 0x14);
    }
    Ui::Footer(c, "");
    int x = 24;
    x = Ui::Hint(c, x, 420, "ENTER", "Choose");
    x = Ui::Hint(c, x, 420, "ARROWS", "Move");
    x = Ui::Hint(c, x, 420, "Q", "Rooms");
    Ui::Hint(c, x, 420, "SHIFT", "Back");
}

void Choose(Ps2Cpu* c, const Scenario& s)
{
    RequestStartRoom(-1);
    g.chosen = s.number;
    g.leaving = 1;
    NativeSettings::PlaySound(c, NativeSettings::MenuSound::Choose);
}

// ---- the room browser: every room of the scenario in a grid; choosing one starts the scenario there
constexpr int TileColumns = 5, TileRows = 6, TileW = 114, TileH = 40, TileGap = 5, GridX = 24 + (592 - (TileColumns * TileW + (TileColumns - 1) * TileGap)) / 2, GridY = 100;

Ui::Rect TileBox(int index, int firstRow)
{
    const int col = index % TileColumns, row = index / TileColumns - firstRow;
    const int x = GridX + col * (TileW + TileGap), y = GridY + row * (TileH + TileGap);
    return {x, y, x + TileW, y + TileH};
}

int FirstRow() { return std::clamp(g.roomIndex / TileColumns - TileRows + 1, 0, std::max(0, (static_cast<int>(g.roomList.size()) - 1) / TileColumns - TileRows + 1)); }

std::string RoomName(const RoomRef& r)
{
    char text[24];
    if (r.variant == 0)
    {
        std::snprintf(text, sizeof(text), "Room %d", r.room);
    }
    else
    {
        std::snprintf(text, sizeof(text), "Room %d-%d", r.room, r.variant);
    }
    return text;
}

void OpenRooms(Ps2Cpu* c, const Scenario& s)
{
    g.rooms = true;
    g.roomScenario = s.number;
    g.roomList = RoomsOf(s.number);
    g.roomIndex = 0;
    g.tileX = static_cast<float>(TileBox(0, 0).x0);
    g.tileY = static_cast<float>(TileBox(0, 0).y0);
    NativeSettings::PlaySound(c, NativeSettings::MenuSound::Choose);
}

void DrawRooms(Ps2Cpu* c, const Scenario& s)
{
    Ui::Backdrop(c);
    char title[64];
    std::snprintf(title, sizeof(title), "ROOMS   %s", s.name);
    char right[32];
    std::snprintf(right, sizeof(right), "%zu rooms", g.roomList.size());
    Ui::Header(c, Ui::Fit(title, 380, 0x18), right);
    Ui::Panel(c, {24, 52, 616, 404});
    const int first = FirstRow();
    const Ui::Rect here = TileBox(g.roomIndex, first);
    g.tileX = Ui::Glide(g.tileX, static_cast<float>(here.x0));
    g.tileY = Ui::Glide(g.tileY, static_cast<float>(here.y0));
    Ui::Highlight(c, {static_cast<int>(g.tileX), static_cast<int>(g.tileY), static_cast<int>(g.tileX) + TileW, static_cast<int>(g.tileY) + TileH});
    for (int i = first * TileColumns; i < static_cast<int>(g.roomList.size()) && i < (first + TileRows) * TileColumns; i++)
    {
        const Ui::Rect r = TileBox(i, first);
        const bool hover = r.Contains(g.mouseX, g.mouseY);
        Ui::Row(c, r, i == g.roomIndex, hover, RoomName(g.roomList[static_cast<size_t>(i)]), "", Ui::Colour::Dim);
    }
    // a bar for where the grid is in the list
    const int rows = (static_cast<int>(g.roomList.size()) + TileColumns - 1) / TileColumns;
    if (rows > TileRows)
    {
        const int top = GridY, height = TileRows * (TileH + TileGap) - TileGap;
        const int barH = std::max(16, height * TileRows / rows), barY = top + (height - barH) * first / std::max(1, rows - TileRows);
        NativeSettings::DrawBox(c, 604, top, 608, top + height, Ui::Colour::PanelEdge);
        NativeSettings::DrawBox(c, 604, barY, 608, barY + barH, Ui::Colour::Accent);
    }
    NativeSettings::DrawText(c, 36, 66, Ui::Colour::Dim, "Pick a room to start the scenario in it", 0x14);
    Ui::Footer(c, "");
    int x = 24;
    x = Ui::Hint(c, x, 420, "ENTER", "Start here");
    x = Ui::Hint(c, x, 420, "ARROWS", "Move");
    Ui::Hint(c, x, 420, "SHIFT", "Back");
}

// One frame of the room browser; true when it handled the frame
bool RoomsFrame(Ps2Cpu* c, const Ui::Input& in, const Scenario& s)
{
    const int count = static_cast<int>(g.roomList.size());
    const int first = FirstRow();
    if (in.moved)
    {
        for (int i = first * TileColumns; i < count && i < (first + TileRows) * TileColumns; i++)
        {
            if (TileBox(i, first).Contains(in.mouseX, in.mouseY))
            {
                g.roomIndex = i;
            }
        }
    }
    int step = 0;
    if (in.left) step--;
    if (in.right) step++;
    if (in.up) step -= TileColumns;
    if (in.down) step += TileColumns;
    step += in.wheel * TileColumns;
    if (in.pageUp) step -= TileColumns * TileRows;
    if (in.pageDown) step += TileColumns * TileRows;
    if (step != 0)
    {
        g.roomIndex = std::clamp(g.roomIndex + step, 0, count - 1);
        NativeSettings::PlaySound(c, NativeSettings::MenuSound::Move);
    }
    bool start = in.confirm;
    if (in.clicked)
    {
        const int now = FirstRow();
        for (int i = now * TileColumns; i < count && i < (now + TileRows) * TileColumns; i++)
        {
            if (TileBox(i, now).Contains(in.clickX, in.clickY))
            {
                g.roomIndex = i;
                start = true;
            }
        }
    }
    if (in.back)
    {
        g.rooms = false;
        NativeSettings::PlaySound(c, NativeSettings::MenuSound::Back);
        return true;
    }
    if (start && count > 0)
    {
        // the scenario starts with its characters in that room (File3::RequestStartRoom: the opening script's start records take it)
        Choose(c, s);
        RequestStartRoom(g.roomList[static_cast<size_t>(g.roomIndex)].room);
        g.rooms = false;
        return true;
    }
    DrawRooms(c, s);
    return true;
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
    if (g.rooms)
    {
        if (const Scenario* s = Find(static_cast<uint16_t>(g.roomScenario)))
        {
            RoomsFrame(c, in, *s);
            return;
        }
        g.rooms = false;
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
    if (const Scenario* s = At(columns, g.column, g.row); s != nullptr && (in.pageUp || in.pageDown || (in.clicked && RoomsHint().Contains(in.clickX, in.clickY))))
    {
        OpenRooms(c, *s);
        return;
    }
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
