// The Online screens (native_online.h)
#include "native_online.h"

#include "hud.h"
#include "native_settings.h"
#include "online_preview.h"
#include "lobby_host.h"
#include "network.h"
#include "online_control.h"
#include "online_socket.h"
#include "online_code.h"
#include "online_session.h"
#include "online_upnp.h"
#include "rules.h"
#include "typing.h"

#include "ps2/runtime.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <string>
#include <vector>

namespace NativeOnline
{
// How wide the game's font draws a line: ten pixels a letter at the default size 0x14 (nine at 0x12, twelve at 0x18, sixteen at 0x20). Every letter is
// counted at this full width, so a line that fits by this count fits on the picture (the font's narrow letters leave a little room over)
int TextWidth(const std::string& text, int size)
{
    const int letter = size == 0x12 ? 9 : size == 0x18 ? 12 : size == 0x20 ? 16 : 10;
    return static_cast<int>(text.size()) * letter;
}

namespace
{
using Hud::Rgb;
using Online::Event;
using Online::Game;
using Online::HostRules;
using Online::Load;
using Online::Room;
using Online::ServerEntry;
using Online::ServerRooms;

const Layout* g_layout = nullptr;

// The game's pad bits (PS2 order) and the keys this screen reads (SDL scancodes)
constexpr uint32_t PadUp = 1u << 4, PadRight = 1u << 5, PadDown = 1u << 6, PadLeft = 1u << 7, PadTriangle = 1u << 12, PadCircle = 1u << 13,
                   PadCross = 1u << 14;
constexpr int KeyEscape = 41;   // the one key these screens read besides typing: back, as everywhere (the lists scroll with the pad, the wheel and the bar)

// Colours, as the settings screen has them (Classic style)
// The look of the game's own lobby screens (~/Documents/OpenOutbreak-review/online-menu/reference): black bars with the title in white and purple, rows as
// dark blue boxes with a light blue edge, the chosen row orange-brown with a white edge
const uint32_t White = Rgb(255, 255, 255), Dim = Rgb(160, 168, 220), HeadingColour = Rgb(190, 200, 255),
               Warn = Rgb(255, 120, 90), Good = Rgb(110, 235, 130), Line = Rgb(60, 80, 190);
// (the game's blending darkens what is drawn, so the values here are brighter than the colours seen on the picture)
const uint32_t Ground = Rgb(2, 4, 44), RowFill = Rgb(0, 16, 40), RowEdge = Rgb(78, 108, 230), ChosenFill = Rgb(100, 52, 8), ChosenCap = Rgb(160, 84, 14),
               BarBlack = Rgb(0, 0, 0), TitleEdge = Rgb(140, 90, 255), FrameBlue = RowEdge, WindowFill = Rgb(0, 10, 34), ChosenText = Rgb(60, 240, 60),
               HeaderText = Rgb(150, 170, 255), ScanLine = Rgb(4, 8, 54), IdleEdge = RowEdge, IdleFill = RowFill, PlateFill = Rgb(10, 10, 48), ChosenLine = Rgb(30, 30, 255);

// The grid of the game's own lobby screens (measured from ~/Documents/OpenOutbreak-review/online-menu/reference, in the picture's 640 x 448): black bars at the
// top (to 48) and bottom (from 408), the rows 34 to 598 across, 23 high and 26 apart, the labels 27 in from the row's edge, the values at 301
constexpr int BarTop = 48, BarBottom = 408;
constexpr int RowsLeft = 34, RowsRight = 598, RowTop = 56, RowHeight = 26, RowBox = 23, ValueColumn = 301;
constexpr int X0 = 20, Y0 = 66, X1 = 620, Y1 = 424;

enum class Page { Menu, Browser, Host, Help, Lobby, Info };   // the popup (HOST or JOIN), the JOIN page, the HOST page, the help, and the preview's pages
enum class Purpose { None, Username, Address, Say };
enum class Next { None, Host, Join, Address };   // what the name entry goes on to once a name is set

// What a row does when it is chosen
enum Action
{
    ANone,
    AName,
    AAddress,
    ARefresh,
    AFilter,
    AHelp,
    ALobby,        // the lobby's pages (the preview's)
    ALobbyPage,    // arg: the page
    AToggle,       // arg: the line
    AInfoSay,      // the chat page's say-something row
    AUpnpOpen,
    AUpnpClose,
    AHelpSection,  // arg: the section
    AServer,       // arg: the server's number in the browser's lists
    AFavourite,    // a saved server: pinned to the top of the list, or not
    AForget,       // a saved server: taken off the list
    AMenuHost,     // the popup's rows
    AMenuJoin,
    AHostServer,   // the HOST page's rows
    AHostAddress,
    AHostCopy,
    AHostCustom,   // the custom settings' fold
    AHostRule,     // arg: the row of Rules' list
    AHostGo,
};

struct Cell
{
    int x;
    std::string text;
    uint32_t colour;
};
// A button in a row of buttons (the browser's top rows): the row is one stop for the cursor up and down, left and right move between its buttons
struct Sub
{
    Action action = ANone;
    std::string label;
    bool enabled = true;
    std::vector<std::string> card;
};
struct Row
{
    Action action = ANone;
    int arg = 0, arg2 = 0;
    bool heading = false;
    bool plain = false;        // text only: the cursor skips it, and it has no underline
    bool small = false;        // small text; the cursor can rest on it (a help page reads line by line) and choosing it does nothing
    bool stretch = false;      // a row of buttons whose first fills the row up to the others (a server and its Pin and Forget buttons)
    bool enabled = true;
    std::vector<Cell> cells;
    std::vector<Sub> subs;           // a row of buttons instead of cells
    std::vector<std::string> card;   // what the card under the list says while this row has the cursor
};

struct Input
{
    bool up = false, down = false, left = false, right = false, confirm = false, back = false;
    int wheel = 0;
    bool clicked = false;
    int cx = 0, cy = 0;
    bool moved = false;
    int mx = -1, my = -1;
    bool held = false;      // the left button is down
    std::string typed;
};

struct Region
{
    int x0, y0, x1, y1;
    int tag;
};

struct List
{
    int cursor = 0;
    int sub = 0;        // the button the cursor is on, in a row of buttons
    int first = 0;
};

struct Entry
{
    bool open = false;
    Purpose purpose = Purpose::None;
    std::string title, text, problem;
    size_t max = 16;
    int row = 0, col = 0;
};

struct State
{
    bool open = false;
    Page page = Page::Menu;
    int frames = 0;
    bool askedName = false;   // the name entry has been offered once, for a player with no name
    uint32_t heldBefore = 0;
    int heldFrames = 0;
    int mx = -1, my = -1;
    List menuList, browserList, hostList, helpList, lobbyList, infoList;
    unsigned helpOpen = 1;             // the help's sections that are unfolded (the first)
    Online::LobbyPage infoPage = Online::LobbyPage::Motd;
    std::set<int> switchedOn;          // the preview's switches, by line
    std::vector<std::string> previewChat;
    bool dragging = false;             // the scroll bar's thumb is being dragged
    struct Bar
    {
        bool valid = false;
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        int pinned = 0, count = 0, room = 0;
    } bar;                             // the list's scroll bar as last drawn
    int filter = 0;               // 0 all servers, 1 OpenOutbreak, 2 PS2
    Online::Browser browser;
    bool refreshed = false;
    Entry entry;
    Next after = Next::None;
    std::vector<std::string> notice;   // the notice window's lines, each its own line (empty: no notice)
    std::vector<Region> regions;
    int hostServer = 0;                // the HOST page's choice: 0 this computer, then the OpenOutbreak servers on the player's list
    int showAddressUntil = 0;          // the frame the shared address hides again (it starts hidden, so it stays off a stream)
    bool customOpen = false;           // the HOST page's custom settings are unfolded
    // How the screen ended: still open, on to the game's network code (with this server), or back to the title's menu
    enum class End { Open, Proceed, Cancel } end = End::Open;
    ServerEntry chosen;
};
State g;

// The notice window's lines hold this many letters (at size 0x12)
constexpr int NoticeChars = 52;

// A line in the game's log
void Log(const std::string& text)
{
    std::fprintf(stderr, "online: %s\n", text.c_str());
    std::fflush(stderr);
}

// --- drawing --------------------------------------------------------------------------------------------------------------

void Outline(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t line, uint32_t fill)
{
    Hud::Box(c, x0, y0, x1, y1, line);
    Hud::Box(c, x0 + 1, y0 + 1, x1 - 1, y1 - 1, fill);
}

std::string Fit(const std::string& text, int chars)
{
    if (static_cast<int>(text.size()) <= chars)
    {
        return text;
    }
    return text.substr(0, static_cast<size_t>(std::max(0, chars - 2))) + "..";
}

// What a row says about itself in the caption under the list: one or two lines, each its own line of the caption (a line is never wrapped; the tests
// fail when one is longer than the caption's box)
std::vector<std::string> Card(const std::string& first, const std::string& second = "")
{
    std::vector<std::string> card = {first};
    if (!second.empty())
    {
        card.push_back(second);
    }
    return card;
}

// A row of the game's own lists (the Rule screen's): a near black fill, a blue line along the top and the bottom and a striped cap at each end
void RowBoxDraw(Ps2Cpu* c, int x0, int y0, int x1, int y1)
{
    Hud::Box(c, x0, y0, x1, y1, RowFill);
    Hud::Box(c, x0 + 3, y0, x1 - 3, y0 + 2, RowEdge);
    Hud::Box(c, x0 + 3, y1 - 2, x1 - 3, y1, RowEdge);
    for (int y = y0 + 3; y < y1 - 3; y += 4)
    {
        Hud::Box(c, x0, y, x0 + 3, std::min(y + 2, y1 - 3), RowEdge);
        Hud::Box(c, x1 - 3, y, x1, std::min(y + 2, y1 - 3), RowEdge);
    }
}

// The chosen row: a white edge round a dark brown that lightens toward the right, a blue line inside along the bottom
void CursorBar(Ps2Cpu* c, int x0, int y0, int x1, int y1)
{
    Hud::Box(c, x0, y0, x1, y1, White);
    Hud::Box(c, x0 + 2, y0 + 2, x1 - 2, y1 - 2, ChosenFill);
    Hud::Box(c, x0 + 2, y1 - 4, x1 - 2, y1 - 2, ChosenLine);
    const int width = x1 - x0;
    Hud::Box(c, x0 + width * 80 / 100, y0 + 2, x1 - 2, y1 - 4, ChosenCap);
    Hud::Box(c, x0 + width * 88 / 100, y0 + 2, x1 - 2, y1 - 4, Rgb(190, 100, 20));
}

// Text with the game's purple glow: the title and the hints on the black bars
void GlowText(Ps2Cpu* c, int x, int y, const std::string& text, int size)
{
    for (const int dx : {-1, 1})
    {
        Hud::Text(c, x + dx, y, TitleEdge, text, size);
    }
    for (const int dy : {-1, 1})
    {
        Hud::Text(c, x, y + dy, TitleEdge, text, size);
    }
    Hud::Text(c, x, y, White, text, size);
}

// A window with its corners cut (the big frame of the room screens, and the dialogs): a light blue edge, a dark fill
void WindowBox(Ps2Cpu* c, int x0, int y0, int x1, int y1)
{
    Hud::Box(c, x0, y0, x1, y1, FrameBlue);
    Hud::Box(c, x0 + 2, y0 + 2, x1 - 2, y1 - 2, WindowFill);
    for (int i = 0; i < 4; i++)
    {
        const int w = 12 - i * 3;
        Hud::Box(c, x0, y0 + i * 3, x0 + w, y0 + i * 3 + 3, Ground);
        Hud::Box(c, x1 - w, y0 + i * 3, x1, y0 + i * 3 + 3, Ground);
        Hud::Box(c, x0, y1 - i * 3 - 3, x0 + w, y1 - i * 3, Ground);
        Hud::Box(c, x1 - w, y1 - i * 3 - 3, x1, y1 - i * 3, Ground);
    }
}

// The ground: the game's dark blue with its faint horizontal scan lines
void PaintGround(Ps2Cpu* c)
{
    Hud::Box(c, 0, 0, 640, 448, Ground);
    for (int y = BarTop + 2; y < BarBottom; y += 4)
    {
        Hud::Box(c, 0, y, 640, y + 1, ScanLine);
    }
}

// The screen: the ground, the black bars, the title at the top left
void Panel(Ps2Cpu* c, const std::string& heading)
{
    PaintGround(c);
    Hud::Box(c, 0, 0, 640, BarTop, BarBlack);
    Hud::Box(c, 0, BarBottom, 640, 448, BarBlack);
    std::string title;
    for (const char ch : heading)
    {
        title += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    GlowText(c, 22, 12, title, 0x20);
}

// --- input ----------------------------------------------------------------------------------------------------------------

Input Gather()
{
    Input in;
    const uint32_t held = static_cast<uint32_t>(ps2_read_pad());
    const uint32_t fresh = held & ~g.heldBefore;
    const uint32_t directions = PadUp | PadRight | PadDown | PadLeft;
    uint32_t direction = fresh & directions;
    g.heldFrames = (held & directions) != 0 && (held & directions) == (g.heldBefore & directions) ? g.heldFrames + 1 : 0;
    if ((held & directions) != 0 && g.heldFrames > 24 && g.heldFrames % 6 == 0)
    {
        direction = held & directions;   // held: it repeats
    }
    in.up = (direction & PadUp) != 0;
    in.down = (direction & PadDown) != 0;
    in.left = (direction & PadLeft) != 0;
    in.right = (direction & PadRight) != 0;
    in.confirm = (fresh & PadCircle) != 0;
    in.back = (fresh & (PadCross | PadTriangle)) != 0;
    g.heldBefore = held;

    int key;
    while (ps2_take_key(&key))
    {
        if (key == KeyEscape)
        {
            in.back = true;
        }
    }
    char typed[64];
    const int count = ps2_take_typed(typed, static_cast<int>(sizeof(typed)));
    in.typed.assign(typed, static_cast<size_t>(std::max(0, count)));
    float fx, fy;
    if (ps2_mouse_moved(&fx, &fy))
    {
        g.mx = static_cast<int>(fx * 640);
        g.my = static_cast<int>(fy * 448);
        in.moved = g.frames > 3;   // (a pointer reported on the first frames is where it already was, not the player moving it: the cursor stays on the first row)
    }
    in.mx = g.mx;
    in.my = g.my;
    in.held = ps2_mouse_left_held() != 0;
    // A click acts where the pointer was when it was pressed, not where it is now
    while (ps2_take_click(&fx, &fy))
    {
        in.clicked = true;
        in.cx = static_cast<int>(fx * 640);
        in.cy = static_cast<int>(fy * 448);
        g.mx = in.cx;
        g.my = in.cy;
    }
    int kind;
    while (ps2_take_mouse_event(&kind, &fx, &fy))
    {
        g.mx = static_cast<int>(fx * 640);
        g.my = static_cast<int>(fy * 448);
        if (kind == PS2_MOUSE_WHEEL_UP)
        {
            in.wheel -= 3;
        }
        else if (kind == PS2_MOUSE_WHEEL_DOWN)
        {
            in.wheel += 3;
        }
        // (the other buttons, the right one included, do nothing here)
    }
    return in;
}

int RegionAt(int x, int y)
{
    for (const Region& r : g.regions)
    {
        if (x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1)
        {
            return r.tag;
        }
    }
    return -1;
}

void Play(Ps2Cpu* c, NativeSettings::MenuSound sound) { NativeSettings::PlaySound(c, sound); }

// --- a list of rows ---------------------------------------------------------------------------------------------------------

// The row the cursor can rest on from `from` in the direction `by` (-1: none)
int Rest(const std::vector<Row>& rows, int from, int by)
{
    for (int i = from; i >= 0 && i < static_cast<int>(rows.size()); i += by)
    {
        if (!rows[static_cast<size_t>(i)].heading && !rows[static_cast<size_t>(i)].plain)
        {
            return i;
        }
    }
    return -1;
}

struct Chosen
{
    int row = -1;      // the row chosen (confirm or a click), else -1
    int sub = 0;       // its button, in a row of buttons
    int adjust = 0;    // -1 or 1: left or right on a row that has no buttons
};

constexpr int Visible = 11;
constexpr int RoomListTop = 234, RoomListRows = 4;   // (the waiting room's buttons: under its window, four at a time)
// A region's tag: the row and the button in it
constexpr int TagSteps = 16;

// `pinned` rows stay at the top; the others scroll under them
Chosen RunList(Ps2Cpu* c, List& list, const std::vector<Row>& rows, const Input& in, int visible = Visible, int pinned = 0)
{
    Chosen chosen;
    const int count = static_cast<int>(rows.size());
    if (count == 0)
    {
        return chosen;
    }
    auto resting = [&](int r) { return r >= 0 && r < count && !rows[static_cast<size_t>(r)].heading && !rows[static_cast<size_t>(r)].plain; };
    auto subCount = [&](int r) { return std::max<int>(1, static_cast<int>(rows[static_cast<size_t>(r)].subs.size())); };
    list.cursor = std::clamp(list.cursor, 0, count - 1);
    if (!resting(list.cursor))
    {
        const int next = Rest(rows, list.cursor, 1);
        list.cursor = next >= 0 ? next : std::max(0, Rest(rows, list.cursor, -1));
    }
    auto move = [&](int by) {
        const int to = Rest(rows, list.cursor + by, by);
        if (to >= 0 && to != list.cursor)
        {
            list.cursor = to;
            Play(c, NativeSettings::MenuSound::Move);
        }
    };
    if (in.up) move(-1);
    if (in.down) move(1);
    if (in.wheel != 0)
    {
        const int by = in.wheel < 0 ? -1 : 1;
        for (int n = 0; n < std::min(std::abs(in.wheel), count); n++)
        {
            const int to = Rest(rows, list.cursor + by, by);
            if (to < 0)
            {
                break;
            }
            list.cursor = to;
        }
    }
    list.sub = std::clamp(list.sub, 0, subCount(list.cursor) - 1);
    if (in.moved)
    {
        // Hover moves the cursor to the row (and button) under the pointer
        const int tag = RegionAt(in.mx, in.my);
        const int row = tag / TagSteps, sub = tag % TagSteps;
        if (tag >= 0 && resting(row) && sub < subCount(row) && (row != list.cursor || sub != list.sub))
        {
            list.cursor = row;
            list.sub = sub;
            Play(c, NativeSettings::MenuSound::Move);
        }
    }
    if (in.clicked)
    {
        // The click's own place decides, whatever the cursor was on
        const int tag = RegionAt(in.cx, in.cy);
        const int row = tag / TagSteps, sub = tag % TagSteps;
        if (tag >= 0 && resting(row) && sub < subCount(row))
        {
            list.cursor = row;
            list.sub = sub;
            chosen.row = row;
        }
    }
    else if (in.confirm)
    {
        chosen.row = list.cursor;
    }
    chosen.sub = list.sub;
    const Row& under = rows[static_cast<size_t>(list.cursor)];
    if (in.left || in.right)
    {
        const int by = in.left ? -1 : 1;
        if (under.subs.size() > 1)
        {
            const int to = std::clamp(list.sub + by, 0, static_cast<int>(under.subs.size()) - 1);
            if (to != list.sub)
            {
                list.sub = to;
                Play(c, NativeSettings::MenuSound::Move);
            }
        }
        else
        {
            chosen.adjust = by;
        }
    }
    // A button or row that is greyed out does nothing
    const bool enabled = under.subs.empty() ? under.enabled : under.subs[static_cast<size_t>(list.sub)].enabled;
    if (chosen.row >= 0)
    {
        const Row& hit = rows[static_cast<size_t>(chosen.row)];
        const int sub = std::min(chosen.sub, subCount(chosen.row) - 1);
        if (!(hit.subs.empty() ? hit.enabled : hit.subs[static_cast<size_t>(sub)].enabled))
        {
            chosen.row = -1;
        }
    }
    if (!enabled)
    {
        chosen.adjust = 0;
    }
    // The scroll bar: a click on it or a drag along it puts the list there
    const int room = std::max(1, visible - pinned);
    bool barMoved = false;
    if (g.bar.valid && g.bar.count - g.bar.pinned > g.bar.room)
    {
        auto place = [&](int y) {
            const int span = g.bar.y1 - g.bar.y0;
            const int thumb = std::max(16, span * g.bar.room / (g.bar.count - g.bar.pinned));
            const double fraction = std::clamp((y - g.bar.y0 - thumb / 2.0) / std::max(1, span - thumb), 0.0, 1.0);
            list.first = g.bar.pinned + static_cast<int>(fraction * (g.bar.count - g.bar.pinned - g.bar.room) + 0.5);
            barMoved = true;
        };
        if (in.clicked && in.cx >= g.bar.x0 && in.cx < g.bar.x1 && in.cy >= g.bar.y0 && in.cy < g.bar.y1)
        {
            g.dragging = true;
            place(in.cy);
        }
        else if (g.dragging && in.held)
        {
            place(in.my);
        }
    }
    if (!in.held)
    {
        g.dragging = false;
    }
    // Keep the cursor in view
    if (list.cursor >= pinned && !barMoved)
    {
        if (list.cursor < list.first)
        {
            list.first = list.cursor;
        }
        if (list.cursor >= list.first + room)
        {
            list.first = list.cursor - room + 1;
        }
    }
    list.first = std::clamp(list.first, pinned, std::max(pinned, count - room));
    if (barMoved)
    {
        // The cursor goes to a row that is on the picture
        if (list.cursor >= pinned && list.cursor < list.first)
        {
            const int to = Rest(rows, list.first, 1);
            list.cursor = to >= 0 ? to : list.cursor;
        }
        else if (list.cursor >= list.first + room)
        {
            const int to = Rest(rows, list.first + room - 1, -1);
            list.cursor = to >= 0 ? to : list.cursor;
        }
    }
    return chosen;
}

// The button's width: its letters and a margin
int PillWidth(const std::string& label) { return TextWidth(label, 0x12) + 14; }

// A small blue triangle pointing down (more rows below) or up (more above), as the room list has
void Arrow(Ps2Cpu* c, int x, int y, bool down)
{
    for (int i = 0; i < 8; i++)
    {
        const int w = down ? 18 - i * 2 : 4 + i * 2;
        Hud::Box(c, x + (18 - w) / 2, y + i * 2, x + (18 + w) / 2, y + i * 2 + 2, Rgb(100, 130, 235));
    }
}

void PaintList(Ps2Cpu* c, const List& list, const std::vector<Row>& rows, int top = RowTop, int visible = Visible, int pinned = 0, int left = RowsLeft, int right = RowsRight)
{
    const int count = static_cast<int>(rows.size());
    const int room = std::max(1, visible - pinned);
    for (int i = 0; i < visible; i++)
    {
        // The pinned rows first, then the scrolling ones from `first`
        const int r = i < pinned ? i : list.first + (i - pinned);
        if (r >= count)
        {
            break;
        }
        const Row& row = rows[static_cast<size_t>(r)];
        const int y = top + i * RowHeight;
        const int y1 = y + RowBox;
        if (row.heading || row.plain)
        {
            // A header of the lobby's lists: a box of its own, its words in a pale blue
            RowBoxDraw(c, left, y, right, y1);
            for (const Cell& cell : row.cells)
            {
                Hud::Text(c, left + 27 + cell.x, y + 1, row.heading ? HeaderText : cell.colour, cell.text, row.plain ? 0x12 : 0x14);
            }
            continue;
        }
        const bool here = r == list.cursor;
        if (row.small)
        {
            g.regions.push_back({left, y, right, y + RowBox, r * TagSteps});
            if (here)
            {
                CursorBar(c, left, y, right, y1);
            }
            else
            {
                RowBoxDraw(c, left, y, right, y1);
            }
            for (const Cell& cell : row.cells)
            {
                Hud::Text(c, left + 12 + cell.x, y + 3, cell.colour, cell.text, 0x12);
            }
            continue;
        }
        if (!row.subs.empty())
        {
            int x = left;
            int others = 0;
            for (size_t b = 1; b < row.subs.size(); b++)
            {
                others += PillWidth(row.subs[b].label) + 6;
            }
            for (size_t b = 0; b < row.subs.size(); b++)
            {
                const Sub& sub = row.subs[b];
                const int width = row.stretch && b == 0 ? right - left - others : PillWidth(sub.label);
                g.regions.push_back({x, y, x + width, y + RowBox, r * TagSteps + static_cast<int>(b)});
                const bool focus = here && static_cast<int>(b) == list.sub;
                if (focus)
                {
                    CursorBar(c, x, y, x + width, y1);
                }
                else
                {
                    RowBoxDraw(c, x, y, x + width, y1);
                }
                Hud::Text(c, x + 8, y + 3, sub.enabled ? (focus ? ChosenText : White) : Dim, sub.label, 0x12);
                x += width + 6;
            }
            continue;
        }
        g.regions.push_back({left, y, right, y + RowBox, r * TagSteps});
        if (here)
        {
            CursorBar(c, left, y, right, y1);
        }
        else
        {
            RowBoxDraw(c, left, y, right, y1);
        }
        for (const Cell& cell : row.cells)
        {
            // The chosen row's value is green, as the rules screen's is
            const uint32_t colour = !row.enabled ? Dim : (here && cell.x > 0 && cell.colour == Good ? ChosenText : cell.colour);
            Hud::Text(c, left + 27 + cell.x, y + 2, colour, cell.text);
        }
        // A choice's value has its triangles round it when the row has the cursor (left and right change it)
        if (here && row.cells.size() > 1 && (row.action == AHostServer || row.action == AHostRule))
        {
            const int vx = left + 27 + row.cells[1].x;
            const int vend = vx + static_cast<int>(row.cells[1].text.size()) * 10;
            for (int k = 0; k < 6; k++)
            {
                Hud::Box(c, vx - 18 + k, y + 4 + k, vx - 17 + k, y + 18 - k, Rgb(200, 205, 240));
                Hud::Box(c, vend + 12 - k, y + 4 + k, vend + 13 - k, y + 18 - k, Rgb(200, 205, 240));
            }
        }
    }
    // The scroll bar, when the rows do not all fit, and the arrows
    g.bar.valid = false;
    if (count - pinned > room)
    {
        const int y0 = top + pinned * RowHeight, y1 = top + visible * RowHeight - 4;
        const int span = y1 - y0;
        const int thumb = std::max(16, span * room / (count - pinned));
        const int at = y0 + (span - thumb) * (list.first - pinned) / std::max(1, count - pinned - room);
        Hud::Box(c, 606, y0, 612, y1, Rgb(24, 30, 100));
        Outline(c, 606, at, 612, at + thumb, g.dragging ? White : RowEdge, g.dragging ? Rgb(120, 54, 12) : Rgb(50, 66, 170));
        g.bar = {true, 602, y0, 616, y1, pinned, count, room};
    }
    if (list.first > pinned)
    {
        Arrow(c, 578, top + pinned * RowHeight - 14, false);
    }
    if (list.first + room < count)
    {
        Arrow(c, 578, top + visible * RowHeight - 10, true);
    }
}

// The caption box under the list (as the room list's "Select Vacant" line): what the chosen row does, one line each, the second in yellow
constexpr int CaptionTop = 350, CaptionBottom = 394;

void PaintCard(Ps2Cpu* c, const std::vector<std::string>& card)
{
    Outline(c, RowsLeft, CaptionTop, RowsRight, CaptionBottom, RowEdge, RowFill);
    for (size_t i = 0; i < card.size() && i < 2; i++)
    {
        Hud::Text(c, RowsLeft + 8, CaptionTop + 4 + static_cast<int>(i) * 19, i == 0 ? White : Rgb(255, 255, 80), card[i], 0x12);
    }
}

// A button of the pad drawn small on the bottom bar: a coloured disc with its sign
enum class Pad { None, Circle, Cross, Triangle };
struct Hint
{
    Pad pad;
    std::string label;
};
const Hint HintChoose = {Pad::Circle, "Choose"}, HintBack = {Pad::Cross, "Back"}, HintScroll = {Pad::None, "Wheel: scroll"},
           HintChange = {Pad::None, "Left, right: change"}, HintScrollKeys = {Pad::None, "Wheel, Page keys: scroll"};

void PadIcon(Ps2Cpu* c, int x, int y, Pad pad)
{
    const uint32_t colour = pad == Pad::Circle ? Rgb(215, 70, 70) : pad == Pad::Cross ? Rgb(80, 110, 235) : Rgb(40, 170, 80);
    Hud::Box(c, x + 3, y, x + 11, y + 14, colour);
    Hud::Box(c, x, y + 3, x + 14, y + 11, colour);
    Hud::Box(c, x + 1, y + 1, x + 13, y + 13, colour);
    if (pad == Pad::Circle)
    {
        Hud::Box(c, x + 4, y + 4, x + 10, y + 10, White);
        Hud::Box(c, x + 5, y + 5, x + 9, y + 9, colour);
    }
    else if (pad == Pad::Cross)
    {
        for (int k = 0; k < 7; k++)
        {
            Hud::Box(c, x + 4 + k, y + 4 + k, x + 6 + k, y + 6 + k, White);
            Hud::Box(c, x + 10 - k, y + 4 + k, x + 12 - k, y + 6 + k, White);
        }
    }
    else
    {
        for (int k = 0; k < 4; k++)
        {
            Hud::Box(c, x + 7 - k, y + 3 + k * 2, x + 7 + k + 1, y + 5 + k * 2, White);
        }
    }
}

// The key hints on the bottom bar, as the original's button legend: the pad's button and what it does, in the game's glow
void PaintHints(Ps2Cpu* c, const std::vector<Hint>& hints)
{
    int x = RowsLeft;
    for (const Hint& hint : hints)
    {
        if (hint.pad != Pad::None)
        {
            PadIcon(c, x, 417, hint.pad);
            x += 20;
        }
        GlowText(c, x, 416, hint.label, 0x14);
        x += TextWidth(hint.label) + 18;
    }
}

Row ActionRow(Action action, const std::string& label, const std::string& value, const std::vector<std::string>& card, bool enabled = true)
{
    Row row;
    row.action = action;
    row.enabled = enabled;
    row.cells = {{0, label, White}};
    if (!value.empty())
    {
        row.cells.push_back({ValueColumn - RowsLeft, value, Good});
    }
    row.card = card;
    return row;
}

Row ActionRow(Action action, const std::string& label, const std::string& value, const std::string& card, bool enabled = true)
{
    return ActionRow(action, label, value, Card(card), enabled);
}

Row Heading(const std::string& text)
{
    Row row;
    row.heading = true;
    row.cells = {{0, text, HeadingColour}};
    return row;
}

// --- the entry --------------------------------------------------------------------------------------------------------------

// The on-screen keyboard's rows; the last row's keys are the actions
const char* const KeyRows[] = {"ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", "abcdefghijklm", "nopqrstuvwxyz", "0123456789", ".-_:/@!?'"};
constexpr int KeyRowCount = 6;
const char* const ActionKeys[] = {"Space", "Delete", "Clear", "OK", "Cancel"};
constexpr int ActionCount = 5;

void OpenEntry(Purpose purpose, const std::string& title, const std::string& text, size_t max)
{
    g.entry = Entry{};
    g.entry.open = true;
    g.entry.purpose = purpose;
    g.entry.title = title;
    g.entry.text = text;
    g.entry.max = max;
    g.entry.row = KeyRowCount;
    g.entry.col = 3;
}

void RefreshRooms();
void ChooseServer(const ServerEntry& server);
bool NeedName(Next next);

// The entry's text accepted: what it was for
void Accept(Ps2Cpu* c)
{
    Entry& e = g.entry;
    switch (e.purpose)
    {
    case Purpose::Username:
    {
        std::string problem;
        if (!Online::SetUsername(e.text, problem))
        {
            e.problem = problem;
            return;
        }
        e.open = false;
        const Next after = g.after;
        g.after = Next::None;
        if (after == Next::Host)
        {
            g.page = Page::Host;
            g.hostList = List{};
        }
        else if (after == Next::Address)
        {
            OpenEntry(Purpose::Address, "Server address", "", 40);
        }
        break;
    }
    case Purpose::Address:
    {
        ServerEntry added;
        std::string problem;
        if (Online::PreviewOn())
        {
            // Checked as an address, but not kept or asked
            const std::string keep = e.text;
            if (!Online::AddServer(keep, added, problem))
            {
                e.problem = problem;
                return;
            }
            Online::RemoveServer(added);
            e.open = false;
            g.notice = {"Preview: the address is fine, nothing is connected.", Fit(keep, 50)};
            break;
        }
        if (!Online::AddServer(e.text, added, problem))
        {
            e.problem = problem;
            return;
        }
        e.open = false;
        RefreshRooms();
        break;
    }
    case Purpose::Say:
        e.open = false;
        if (!e.text.empty() && g.page == Page::Info)
        {
            g.previewChat.push_back(Online::Username() + ": " + e.text);
        }
        break;
    case Purpose::None:
        e.open = false;
        break;
    }
    Play(c, NativeSettings::MenuSound::Choose);
}

void Cancel(Ps2Cpu* c)
{
    g.entry.open = false;
    g.after = Next::None;
    Play(c, NativeSettings::MenuSound::Back);
}

void Type(char ch)
{
    Entry& e = g.entry;
    if (e.text.size() < e.max && ch >= 0x20 && ch <= 0x7E)
    {
        e.text += ch;
        e.problem.clear();
    }
}

// A key of the on-screen keyboard pressed: (row, column)
void PressKey(Ps2Cpu* c, int row, int col)
{
    Entry& e = g.entry;
    if (row < KeyRowCount)
    {
        Type(KeyRows[row][col]);
        Play(c, NativeSettings::MenuSound::Choose);
        return;
    }
    switch (col)
    {
    case 0: Type(' '); Play(c, NativeSettings::MenuSound::Choose); break;
    case 1:
        if (!e.text.empty())
        {
            e.text.pop_back();
        }
        e.problem.clear();
        Play(c, NativeSettings::MenuSound::Back);
        break;
    case 2: e.text.clear(); e.problem.clear(); Play(c, NativeSettings::MenuSound::Back); break;
    case 3: Accept(c); break;
    default: Cancel(c); break;
    }
}

int RowLength(int row) { return row < KeyRowCount ? static_cast<int>(std::string(KeyRows[row]).size()) : ActionCount; }

// The key cell's place: the keys are 36 wide and 22 high, each row centred
void KeyPlace(int row, int col, int& x0, int& y0, int& x1, int& y1)
{
    if (row < KeyRowCount)
    {
        const int width = RowLength(row) * 36;
        x0 = 320 - width / 2 + col * 36;
        x1 = x0 + 34;
    }
    else
    {
        x0 = 76 + col * 102;
        x1 = x0 + 98;
    }
    y0 = 128 + row * 26;
    y1 = y0 + 22;
}

void EntryStep(Ps2Cpu* c, const Input& in)
{
    Entry& e = g.entry;
    for (const char ch : in.typed)
    {
        if (ch == '\b' || ch == 0x7F)
        {
            if (!e.text.empty())
            {
                e.text.pop_back();
            }
            e.problem.clear();
        }
        else if (ch == '\r' || ch == '\n')
        {
            Accept(c);
            return;
        }
        else
        {
            Type(ch);
        }
    }
    if (in.back)
    {
        Cancel(c);
        return;
    }
    auto clampCol = [&] { e.col = std::clamp(e.col, 0, RowLength(e.row) - 1); };
    if (in.up && e.row > 0) { e.row--; clampCol(); Play(c, NativeSettings::MenuSound::Move); }
    if (in.down && e.row < KeyRowCount) { e.row++; clampCol(); Play(c, NativeSettings::MenuSound::Move); }
    if (in.left && e.col > 0) { e.col--; Play(c, NativeSettings::MenuSound::Move); }
    if (in.right && e.col < RowLength(e.row) - 1) { e.col++; Play(c, NativeSettings::MenuSound::Move); }
    if (in.moved)
    {
        const int tag = RegionAt(in.mx, in.my);
        if (tag >= 0 && (tag / 100 != e.row || tag % 100 != e.col))
        {
            e.row = tag / 100;
            e.col = tag % 100;
            Play(c, NativeSettings::MenuSound::Move);
        }
    }
    if (in.clicked)
    {
        const int tag = RegionAt(in.cx, in.cy);
        if (tag >= 0)
        {
            e.row = tag / 100;
            e.col = tag % 100;
            PressKey(c, e.row, e.col);
        }
    }
    else if (in.confirm)
    {
        PressKey(c, e.row, e.col);
    }
}

void PaintEntry(Ps2Cpu* c)
{
    const Entry& e = g.entry;
    WindowBox(c, RowsLeft, 56, RowsRight, 322);
    Outline(c, 52, 68, 580, 98, RowEdge, RowFill);
    const bool blink = (g.frames / 20) % 2 == 0;
    Hud::Text(c, 62, 73, White, e.text + (blink ? "_" : ""));
    if (!e.problem.empty())
    {
        Hud::Text(c, 52, 106, Warn, Fit(e.problem, 58), 0x12);
    }
    else
    {
        Hud::Text(c, 52, 106, Dim, std::to_string(e.text.size()) + " of " + std::to_string(e.max) + " letters. Type, or choose keys", 0x12);
    }
    for (int row = 0; row <= KeyRowCount; row++)
    {
        for (int col = 0; col < RowLength(row); col++)
        {
            int x0, y0, x1, y1;
            KeyPlace(row, col, x0, y0, x1, y1);
            g.regions.push_back({x0, y0, x1, y1, row * 100 + col});
            const bool here = row == e.row && col == e.col;
            if (here) { CursorBar(c, x0, y0, x1, y1); } else { RowBoxDraw(c, x0, y0, x1, y1); }
            if (row < KeyRowCount)
            {
                Hud::Text(c, x0 + 12, y0 + 2, here ? ChosenText : White, std::string(1, KeyRows[row][col]));
            }
            else
            {
                const std::string label = ActionKeys[col];
                Hud::Text(c, x0 + (98 - TextWidth(label)) / 2, y0 + 2, here ? ChosenText : White, label);
            }
        }
    }
    PaintHints(c, {HintChoose, HintBack, {Pad::None, "Type with the keyboard"}});
}

// --- the first choice: HOST or JOIN --------------------------------------------------------------------------------------------

// A small window over the title, as the difficulty box is over the character select: two rows, the chosen one orange with a white edge
constexpr int PopupLeft = 110, PopupRight = 530, PopupTop = 150, PopupRows = 2, PopupBottom = PopupTop + 40 + PopupRows * RowHeight + 44;

std::vector<Row> MenuRows()
{
    Row host = ActionRow(AMenuHost, "HOST", "", Card("Make a game: on this computer or on a server.", "Friends join you by your address."));
    Row join = ActionRow(AMenuJoin, "JOIN", "", Card("Go into a game somebody hosts: the servers,", "the PS2 servers, or an address."));
    for (Row* row : {&host, &join})
    {
        row->cells[0].x = (PopupRight - PopupLeft - TextWidth(row->cells[0].text, 0x14)) / 2 - 27;   // (the words sit in the middle of the box)
    }
    return {host, join};
}

void MenuStep(Ps2Cpu* c, const Input& in)
{
    const std::vector<Row> rows = MenuRows();
    const Chosen chosen = RunList(c, g.menuList, rows, in, PopupRows);
    if (in.back)
    {
        g.end = State::End::Cancel;
        Play(c, NativeSettings::MenuSound::Back);
        return;
    }
    if (chosen.row < 0)
    {
        return;
    }
    Play(c, NativeSettings::MenuSound::Choose);
    if (rows[static_cast<size_t>(chosen.row)].action == AMenuHost)
    {
        if (!NeedName(Next::Host))
        {
            g.page = Page::Host;
            g.hostList = List{};
        }
    }
    else
    {
        g.page = Page::Browser;
        g.browserList = List{};
    }
}

void PaintMenu(Ps2Cpu* c, const std::vector<Row>& rows, const List& list)
{
    WindowBox(c, PopupLeft - 14, PopupTop, PopupRight + 14, PopupBottom);
    GlowText(c, PopupLeft + (PopupRight - PopupLeft - TextWidth("NETWORK PLAY", 0x14)) / 2, PopupTop + 8, "NETWORK PLAY", 0x14);
    PaintList(c, list, rows, PopupTop + 32, PopupRows, 0, PopupLeft, PopupRight);
    const std::vector<std::string>& card = rows[static_cast<size_t>(std::clamp(list.cursor, 0, static_cast<int>(rows.size()) - 1))].card;
    for (size_t i = 0; i < card.size() && i < 2; i++)
    {
        Hud::Text(c, PopupLeft, PopupTop + 36 + PopupRows * RowHeight + 8 + static_cast<int>(i) * 18, i == 0 ? White : Rgb(255, 255, 80), card[i], 0x12);
    }
    PaintHints(c, {HintChoose, HintBack});
}

// --- JOIN: the servers --------------------------------------------------------------------------------------------------------

std::vector<ServerRooms> g_lists;   // the browser's lists as of this frame

// The servers the lists ask: the player's, or in the preview the PS2 server and the preview's own (nothing else is connected to)
std::vector<ServerEntry> ListedServers()
{
    if (Online::PreviewOn())
    {
        return {Online::Ps2Server(), Online::PreviewServer(g_layout->game)};
    }
    return Online::Servers();
}

void RefreshRooms()
{
    g.browser.Refresh(g_layout->game, ListedServers(), Online::PreviewOn() ? -1 : Online::LanPort);
    g.refreshed = true;
}

bool Wanted(const ServerEntry& server)
{
    return g.filter == 0 || (g.filter == 1) == server.directory;
}

const char* const FilterNames[] = {"All servers", "OpenOutbreak servers", "PS2 Outbreak servers"};

Sub Button(Action action, const std::string& label, const std::vector<std::string>& card, bool enabled = true)
{
    Sub sub;
    sub.action = action;
    sub.label = label;
    sub.enabled = enabled;
    sub.card = card;
    return sub;
}

Sub Button(Action action, const std::string& label, const std::string& card, bool enabled = true) { return Button(action, label, Card(card), enabled); }

Row NameRow()
{
    const std::string name = Online::Username();
    return ActionRow(AName, "Playing as", name.empty() ? std::string("(set a name)") : name,
                     Card("Your name on every server. Choose it to change it.", "A name has 1 to 8 letters, digits or signs."));
}

// JOIN's rows: what can be done, a header, then the servers. A server is chosen to go into its own lobby (the PS2 servers: into the game's own login)
std::vector<Row> BrowserRows()
{
    std::vector<Row> rows;
    rows.push_back(ActionRow(AAddress, "Join by address", "", Card("Type a server's address to add it to this list.", "Add :port if it does not use the usual one (8700).")));
    rows.push_back(ActionRow(ARefresh, "Refresh", "", "Ask every server on the list again."));
    if (Online::PreviewOn())
    {
        rows.push_back(ActionRow(ALobby, "Lobby", "", "The lobby's pages, filled with made-up data."));
    }
    rows.push_back(ActionRow(AHelp, "Help", "", "Opening ports on the router, VPNs, and the ports used."));
    rows.push_back(NameRow());
    rows.push_back(ActionRow(AFilter, "Show", FilterNames[g.filter], "Choose to show all, OpenOutbreak or PS2 servers."));
    bool asking = false;
    for (const ServerRooms& list : g_lists)
    {
        asking = asking || list.state == Load::Waiting || list.refreshing;
    }
    Row header;
    header.heading = true;
    header.cells = {{0, asking ? "SERVER (asking...)" : "SERVER", HeaderText}, {232, "ADDRESS", HeaderText}, {400, "ROOMS", HeaderText}};
    rows.push_back(header);
    for (size_t s = 0; s < g_lists.size(); s++)
    {
        const ServerRooms& list = g_lists[s];
        if (!Wanted(list.server))
        {
            continue;
        }
        Row server;
        server.action = AServer;
        server.arg = static_cast<int>(s);
        std::string where = list.server.directory ? (list.server.lan ? "LAN " : "") + list.server.address + (list.server.port != Online::DirectoryPort ? ":" + std::to_string(list.server.port) : "") : "PS2 lobby";
        std::string state;
        uint32_t colour = Good;
        if (!list.server.directory)
        {
            state = "own lobby";
        }
        else if (list.state == Load::Waiting)
        {
            state = "loading...";
            colour = Dim;
        }
        else if (list.state == Load::Failed)
        {
            state = "no answer";
            colour = Warn;
        }
        else
        {
            state = std::to_string(list.rooms.size()) + (list.rooms.size() == 1 ? " room" : " rooms");
        }
        server.cells = {{0, Fit(list.serverName.empty() ? list.server.name : list.serverName, 22), White}, {232, Fit(where, 15), Dim}, {400, state, colour}};
        if (!list.server.directory)
        {
            server.card = Card("The old PS2 Outbreak servers, with the original rules.", "Choose it to go to the game's own login and lobby.");
        }
        else if (list.state == Load::Failed)
        {
            server.card = Card(Fit(list.error, 58), list.server.saved ? "Choose Refresh to try again, or Forget to remove it." : "Choose Refresh to try again.");
        }
        else
        {
            server.card = Card(list.motd.empty() ? "An OpenOutbreak server." : Fit(list.motd, 58), "Choose it to go to its lobby.");
        }
        if (list.server.saved && list.server.directory)
        {
            // A server of the player's own list: the server, and two buttons for what can be done with it (nothing is left to a key nobody sees)
            const std::string label = std::string(list.server.favourite ? "* " : "") + Fit(list.serverName.empty() ? list.server.name : list.serverName, 12) + "  " + Fit(where, 15) + "  " + state;
            Sub open = Button(AServer, label, Card(list.motd.empty() ? "An OpenOutbreak server." : Fit(list.motd, 58), "Choose it to go to its lobby."));
            Sub pin = Button(AFavourite, list.server.favourite ? "Unpin" : "Pin", "A pinned server stays at the top of the list.");
            Sub forget = Button(AForget, "Forget", Card("Takes this server off your list.", "A server you play on comes back when you join it again."));
            server.cells.clear();
            server.subs = {open, pin, forget};
            server.stretch = true;
        }
        rows.push_back(server);
    }
    return rows;
}

void ChooseServer(const ServerEntry& server)
{
    if (Online::PreviewOn())
    {
        // Nothing is connected to: the game's own lobby is where this would go on, and it is not started
        g.notice = server.directory ? std::vector<std::string>{"Preview: the game's own lobby takes over here,", "on " + Fit(server.name, 40) + ". Nothing is connected."}
                                    : std::vector<std::string>{"Preview: the PS2 servers' lobby takes over here.", "Nothing is connected."};
        if (server.directory && g.page == Page::Browser)
        {
            g.notice.clear();
            g.page = Page::Lobby;
            g.lobbyList = List{};
        }
        return;
    }
    if (server.directory)
    {
        // An OpenOutbreak server has a lobby of the game's own (src/lobby_server.h): the game's network setup is pointed at it, its screens are what the player sees
        std::string problem;
        const std::string address = Online::ResolveAddress(server.address, problem);
        const bool file1 = g_layout->game == Game::File1;
        const int lobbyPort = server.lobbyPort != 0 ? server.lobbyPort : file1 ? 8300 : 8200, gamePort = server.gamePort != 0 ? server.gamePort : file1 ? 8690 : 8590;
        if (address.empty() || !Network::UseLobby(address + ":" + std::to_string(lobbyPort) + ":" + std::to_string(gamePort)))
        {
            g.notice = {"Cannot reach " + Fit(server.name, 40) + ".", Fit(problem.empty() ? "Check the address." : problem, 50)};
            return;
        }
        // The game's second connection to the lobby: it says this game is ours, gives the lobby the custom settings (they are the room's if this player makes it)
        // and hears the rules the game is to play by
        OnlineControl::Open(address, lobbyPort, Network::SessionText());
        OnlineControl::Publish(Rules::SnapshotForRoom());
    }
    else
    {
        Network::ClearLobby();
        OnlineControl::Close();
    }
    Rules::ClearRoomRules();   // no room of ours yet: the rules are the original's until the game's own Rule screen sets some
    g.chosen = server;
    g.end = State::End::Proceed;
}

bool NeedName(Next next)
{
    if (!Online::Username().empty())
    {
        return false;
    }
    g.after = next;
    OpenEntry(Purpose::Username, "Choose a name to play online", "", static_cast<size_t>(Online::MaxNameLength));
    return true;
}

void BrowserStep(Ps2Cpu* c, const Input& in)
{
    if (!g.refreshed)
    {
        RefreshRooms();
    }
    g_lists = g.browser.Snapshot();
    std::vector<Row> rows = BrowserRows();
    const Chosen chosen = RunList(c, g.browserList, rows, in, Visible);
    if (in.back)
    {
        g.page = Page::Menu;
        Play(c, NativeSettings::MenuSound::Back);
        return;
    }
    if (chosen.row < 0)
    {
        return;
    }
    const Row& row = rows[static_cast<size_t>(chosen.row)];
    // A row of buttons: the button's action
    const Action action = row.subs.empty() ? row.action : row.subs[static_cast<size_t>(std::min<int>(chosen.sub, static_cast<int>(row.subs.size()) - 1))].action;
    Play(c, NativeSettings::MenuSound::Choose);
    switch (action)
    {
    case AName:
        OpenEntry(Purpose::Username, "Your name", Online::Username(), static_cast<size_t>(Online::MaxNameLength));
        break;
    case AAddress:
        if (!NeedName(Next::Address))
        {
            OpenEntry(Purpose::Address, "Server address", "", 40);
        }
        break;
    case ARefresh:
        RefreshRooms();
        break;
    case ALobby:
        g.page = Page::Lobby;
        g.lobbyList = List{};
        break;
    case AHelp:
        Log("the Help page is up");
        g.page = Page::Help;
        g.helpList = List{};
        break;
    case AFilter:
        g.filter = (g.filter + 1) % 3;
        break;
    case AServer:
        if (Online::Username().empty())
        {
            NeedName(Next::None);
            break;
        }
        ChooseServer(g_lists[static_cast<size_t>(row.arg)].server);
        break;
    case AFavourite:
    {
        const ServerEntry server = g_lists[static_cast<size_t>(row.arg)].server;
        Online::SetFavourite(server, !server.favourite);
        RefreshRooms();
        break;
    }
    case AForget:
        Online::RemoveServer(g_lists[static_cast<size_t>(row.arg)].server);
        RefreshRooms();
        break;
    default:
        break;
    }
}

void PaintBrowser(Ps2Cpu* c, const std::vector<Row>& rows, const List& list)
{
    PaintList(c, list, rows, RowTop, Visible);
    if (!rows.empty())
    {
        const Row& under = rows[static_cast<size_t>(std::clamp(list.cursor, 0, static_cast<int>(rows.size()) - 1))];
        PaintCard(c, under.subs.empty() ? under.card : under.subs[static_cast<size_t>(std::clamp(list.sub, 0, static_cast<int>(under.subs.size()) - 1))].card);
    }
    PaintHints(c, {HintChoose, HintBack, HintScroll});
}

// --- HOST: where the game's own lobby is ------------------------------------------------------------------------------------------

// The places a game can be hosted: this computer's own lobby, then the OpenOutbreak servers on the player's list
std::vector<ServerEntry> HostPlaces()
{
    std::vector<ServerEntry> places;
    ServerEntry own;
    own.name = "This computer";
    places.push_back(own);
    for (const ServerEntry& server : Online::Servers())
    {
        if (server.directory)
        {
            places.push_back(server);
        }
    }
    return places;
}

// The address a friend joins this computer by (the lobby's ports are the disc's own, so the address alone is enough)
std::string OwnAddressText()
{
    const std::string own = Online::OwnAddress();
    return own.empty() ? "no network" : own;
}

std::vector<Row> HostRows()
{
    std::vector<Row> rows;
    const std::vector<ServerEntry> places = HostPlaces();
    g.hostServer = std::clamp(g.hostServer, 0, static_cast<int>(places.size()) - 1);
    const bool own = g.hostServer == 0;
    Row header;
    header.heading = true;
    header.cells = {{0, "HOST", HeaderText}, {ValueColumn - RowsLeft, "PLACE", HeaderText}};
    rows.push_back(header);
    rows.push_back(ActionRow(AHostServer, "Host on", Fit(places[static_cast<size_t>(g.hostServer)].name, 24),
                             own ? Card("This computer is the lobby; friends join you by your address.", "Left and right choose a server instead.")
                                 : Card("The game's own lobby on that server makes the room.", "Left and right choose another place.")));
    rows.push_back(NameRow());
    if (own)
    {
        const bool shown = g.frames < g.showAddressUntil;
        Row address;
        address.action = AHostAddress;
        address.card = Card("Hidden until chosen, so it stays off a stream.", "Chosen again, or after a few seconds, it hides.");
        address.subs = {Button(AHostAddress, shown ? "Address: " + OwnAddressText() : "Address: **********", address.card),
                        Button(AHostCopy, "Copy", "Puts the address on the clipboard, without showing it.")};
        address.cells.clear();
        rows.push_back(address);
    }
    Row custom = ActionRow(AHostCustom, std::string(g.customOpen ? "- " : "+ ") + "Custom settings", "", Card("The rules a room plays by when its rule set is custom.", "Choose to fold or unfold them."));
    rows.push_back(custom);
    if (g.customOpen)
    {
        for (int i = 0; i < Rules::CustomRowCount(); i++)
        {
            const Rules::CustomRow row = Rules::CustomRowAt(i);
            Row shown = ActionRow(AHostRule, Fit(row.name, 26), row.label, Card(Fit(row.description, 58), "Left and right change it."));
            shown.arg = i;
            rows.push_back(shown);
        }
    }
    rows.push_back(ActionRow(AHostGo, "Host", "", Card("Goes on into the game's own screens: your ID, the area,", "then Open on the room list makes the room and its rules.")));
    return rows;
}

void HostStep(Ps2Cpu* c, const Input& in)
{
    const std::vector<Row> rows = HostRows();
    const Chosen chosen = RunList(c, g.hostList, rows, in, Visible);
    if (in.back)
    {
        g.page = Page::Menu;
        Play(c, NativeSettings::MenuSound::Back);
        return;
    }
    const std::vector<ServerEntry> places = HostPlaces();
    if (chosen.adjust != 0 && rows[static_cast<size_t>(g.hostList.cursor)].action == AHostServer)
    {
        const int count = static_cast<int>(places.size());
        g.hostServer = (g.hostServer + chosen.adjust + count) % count;
        Play(c, NativeSettings::MenuSound::Move);
        return;
    }
    if (chosen.adjust != 0 && rows[static_cast<size_t>(g.hostList.cursor)].action == AHostRule)
    {
        Rules::ChangeCustomRow(rows[static_cast<size_t>(g.hostList.cursor)].arg, chosen.adjust);
        Play(c, NativeSettings::MenuSound::Move);
        return;
    }
    if (chosen.row < 0)
    {
        return;
    }
    const Row& row = rows[static_cast<size_t>(chosen.row)];
    const Action action = row.subs.empty() ? row.action : row.subs[static_cast<size_t>(std::min<int>(chosen.sub, static_cast<int>(row.subs.size()) - 1))].action;
    Play(c, NativeSettings::MenuSound::Choose);
    switch (action)
    {
    case AHostServer:
        g.hostServer = (g.hostServer + 1) % static_cast<int>(places.size());
        break;
    case AName:
        OpenEntry(Purpose::Username, "Your name", Online::Username(), static_cast<size_t>(Online::MaxNameLength));
        break;
    case AHostAddress:
        g.showAddressUntil = g.frames < g.showAddressUntil ? 0 : g.frames + 6 * 60;
        break;
    case AHostCustom:
        g.customOpen = !g.customOpen;
        break;
    case AHostRule:
    {
        // Choosing a rule moves it on, and round to the first after the last
        const Rules::CustomRow rule = Rules::CustomRowAt(row.arg);
        Rules::ChangeCustomRow(row.arg, rule.choice + 1 < rule.choices ? 1 : -rule.choice);
        break;
    }
    case AHostCopy:
        ps2_set_clipboard(OwnAddressText().c_str());
        g.notice = {"Address copied."};
        break;
    case AHostGo:
    {
        if (Online::PreviewOn())
        {
            g.notice = {"Preview: the game's own lobby takes over here.", "Nothing is connected."};
            break;
        }
        if (g.hostServer != 0)
        {
            ChooseServer(places[static_cast<size_t>(g.hostServer)]);
            break;
        }
        std::string problem;
        if (!LobbyHost::Start(g_layout->game == Game::File1, problem))
        {
            g.notice = {"This computer cannot be the lobby.", Fit(problem, 50)};
            break;
        }
        ServerEntry own;
        own.name = "This computer";
        own.address = "127.0.0.1";
        own.lobbyPort = LobbyHost::LobbyPort();
        own.gamePort = LobbyHost::GamePort();
        ChooseServer(own);
        break;
    }
    default:
        break;
    }
}

// --- help with connecting -----------------------------------------------------------------------------------------------------

// What the router's port-opening is doing (a worker thread fills it in)
struct Upnp
{
    std::mutex mutex;
    std::string status = "Not tried";
    bool busy = false;
    bool mapped = false;
    Online::Gateway gateway;
};
std::shared_ptr<Upnp> g_upnp = std::make_shared<Upnp>();

void UpnpOpen()
{
    const std::shared_ptr<Upnp> upnp = g_upnp;
    if (Online::PreviewOn())
    {
        std::lock_guard<std::mutex> lock(upnp->mutex);
        upnp->status = "Preview: the router is not asked";
        return;
    }
    {
        std::lock_guard<std::mutex> lock(upnp->mutex);
        if (upnp->busy)
        {
            return;
        }
        upnp->busy = true;
        upnp->status = "Looking for your router...";
    }
    std::thread([upnp] {
        Online::Gateway gateway;
        std::string error, status;
        bool mapped = false;
        if (Online::FindGateway(gateway, error))
        {
            const std::string local = Online::LocalAddressFor(gateway.host, gateway.port);
            if (local.empty())
            {
                status = "Found the router, but not this machine's address on it";
            }
            else if (Online::MapPorts(gateway, local, Online::ServerPorts(), error))
            {
                const std::string outside = Online::ExternalAddress(gateway);
                status = "Ports opened to " + local + (outside.empty() ? "" : ". Your address on the internet: " + outside);
                mapped = true;
            }
            else
            {
                status = error;
            }
        }
        else
        {
            status = error;
        }
        std::lock_guard<std::mutex> lock(upnp->mutex);
        upnp->gateway = gateway;
        upnp->mapped = mapped;
        upnp->status = status;
        upnp->busy = false;
    }).detach();
}

void UpnpClose()
{
    const std::shared_ptr<Upnp> upnp = g_upnp;
    {
        std::lock_guard<std::mutex> lock(upnp->mutex);
        if (upnp->busy || !upnp->mapped)
        {
            return;
        }
        upnp->busy = true;
        upnp->status = "Closing the ports...";
    }
    std::thread([upnp] {
        Online::Gateway gateway;
        {
            std::lock_guard<std::mutex> lock(upnp->mutex);
            gateway = upnp->gateway;
        }
        const bool closed = Online::UnmapPorts(gateway, Online::ServerPorts());
        std::lock_guard<std::mutex> lock(upnp->mutex);
        upnp->mapped = !closed;
        upnp->status = closed ? "The ports are closed again" : "The router would not close some ports; they stay open until it restarts";
        upnp->busy = false;
    }).detach();
}

Row TextRow(const std::string& text, uint32_t colour = White)
{
    Row row;
    row.small = true;
    row.cells = {{0, text, colour}};
    return row;
}

// The help's sections: each folds (folded, apart from the first, until asked for)
struct HelpSection
{
    const char* title;
    std::vector<const char*> lines;
};
const HelpSection HelpSections[] = {
    {"On the same network", {"Nothing to open: servers on your network show in the list.", "Or use Join address with the host's local address.", "For example 192.168.1.20."}},
    {"Over the internet", {"The host's router must forward these ports to the server.", "8700 TCP: rooms. 8701 UDP: network announcements.",
                           "Game lobby, UDP: 53.", "Game lobby, TCP: 80, 443, 8200, 8300, 8590, 8690.", "Use the UPnP row above, or forward them by hand.",
                           "Then give players your internet address.", "They use Join address."}},
    {"With a VPN (no ports to open)", {"Everyone joins one VPN (Tailscale, ZeroTier, Hamachi).", "The host shares the address the VPN gave them.",
                                       "Players use Join address. Nothing to open."}},
    {"No accounts", {"Nothing to sign up for.", "Your name stays on this machine.", "It goes only to the server you join."}},
};

std::vector<Row> HelpRows()
{
    std::vector<Row> rows;
    std::string status;
    bool busy, mapped;
    {
        std::lock_guard<std::mutex> lock(g_upnp->mutex);
        status = g_upnp->status;
        busy = g_upnp->busy;
        mapped = g_upnp->mapped;
    }
    rows.push_back(ActionRow(AUpnpOpen, "Open ports (UPnP)", busy ? "working..." : "",
                             Card("For a server run here: the router sends its ports to this machine.", "A router with UPnP off needs them opened by hand."), !busy));
    rows.push_back(ActionRow(AUpnpClose, "Close them again", "", "Gives the ports back to the router.", !busy && mapped));
    rows.push_back(TextRow(Fit(status, 58), mapped ? Good : Dim));
    for (int i = 0; i < static_cast<int>(sizeof(HelpSections) / sizeof(HelpSections[0])); i++)
    {
        const bool open = (g.helpOpen >> i) & 1;
        Row head = ActionRow(AHelpSection, std::string(open ? "- " : "+ ") + HelpSections[i].title, "", "Choose to fold or unfold this part of the help.");
        head.arg = i;
        rows.push_back(head);
        if (open)
        {
            for (const char* line : HelpSections[i].lines)
            {
                rows.push_back(TextRow(line));
            }
        }
    }
    return rows;
}

void HelpStep(Ps2Cpu* c, const Input& in)
{
    const std::vector<Row> rows = HelpRows();
    const Chosen chosen = RunList(c, g.helpList, rows, in, 11);
    if (in.back)
    {
        g.page = Page::Browser;
        Play(c, NativeSettings::MenuSound::Back);
        return;
    }
    if (chosen.row < 0)
    {
        return;
    }
    Play(c, NativeSettings::MenuSound::Choose);
    switch (rows[static_cast<size_t>(chosen.row)].action)
    {
    case AUpnpOpen: UpnpOpen(); break;
    case AUpnpClose: UpnpClose(); break;
    case AHelpSection: g.helpOpen ^= 1u << rows[static_cast<size_t>(chosen.row)].arg; break;
    default: break;
    }
}

// --- the lobby's pages (the preview's) ----------------------------------------------------------------------------------------

std::vector<Row> LobbyRows()
{
    std::vector<Row> rows;
    rows.push_back(Heading("THE GAME'S LOBBY, WITH MADE-UP DATA"));
    for (int p = 0; p < static_cast<int>(Online::LobbyPage::Count); p++)
    {
        const Online::LobbyPage page = static_cast<Online::LobbyPage>(p);
        if (!Online::PageExists(page, g_layout->game))
        {
            continue;
        }
        Row row = ActionRow(ALobbyPage, Online::PageTitle(page, g_layout->game), "", "A page of the game's online lobby, with made-up data.");
        row.arg = p;
        rows.push_back(row);
    }
    return rows;
}

void LobbyStep(Ps2Cpu* c, const Input& in)
{
    const std::vector<Row> rows = LobbyRows();
    const Chosen chosen = RunList(c, g.lobbyList, rows, in, Visible, 1);
    if (in.back)
    {
        g.page = Page::Browser;
        Play(c, NativeSettings::MenuSound::Back);
        return;
    }
    if (chosen.row >= 0 && rows[static_cast<size_t>(chosen.row)].action == ALobbyPage)
    {
        g.infoPage = static_cast<Online::LobbyPage>(rows[static_cast<size_t>(chosen.row)].arg);
        g.infoList = List{};
        g.page = Page::Info;
        Play(c, NativeSettings::MenuSound::Choose);
    }
}

// A page's rows: its lines (a line that starts with * is a switch), the chat page's say-something row first
std::vector<Row> InfoRows()
{
    std::vector<Row> rows;
    const bool chat = g.infoPage == Online::LobbyPage::Chat;
    if (chat)
    {
        rows.push_back(ActionRow(AInfoSay, "Say something", "", "Write a line to the chat."));
    }
    const std::vector<std::string> lines = Online::PageLines(g.infoPage, g_layout->game);
    for (size_t i = 0; i < lines.size(); i++)
    {
        if (!lines[i].empty() && lines[i][0] == '*')
        {
            Row row = ActionRow(AToggle, std::string(g.switchedOn.count(static_cast<int>(i)) != 0 ? "[x] " : "[ ] ") + lines[i].substr(1), "",
                                "Choose to switch it on or off.");
            row.arg = static_cast<int>(i);
            rows.push_back(row);
        }
        else
        {
            rows.push_back(TextRow(lines[i]));
        }
    }
    if (chat)
    {
        for (const std::string& line : g.previewChat)
        {
            rows.push_back(TextRow(line, Good));
        }
    }
    return rows;
}

void InfoStep(Ps2Cpu* c, const Input& in)
{
    const std::vector<Row> rows = InfoRows();
    const Chosen chosen = RunList(c, g.infoList, rows, in, 11, 0);
    if (in.back)
    {
        g.page = Page::Lobby;
        Play(c, NativeSettings::MenuSound::Back);
        return;
    }
    if (chosen.row < 0)
    {
        return;
    }
    const Row& row = rows[static_cast<size_t>(chosen.row)];
    if (row.action == AToggle)
    {
        const int line = row.arg;
        if (g.switchedOn.count(line) != 0)
        {
            g.switchedOn.erase(line);
        }
        else
        {
            g.switchedOn.insert(line);
        }
        Play(c, NativeSettings::MenuSound::Choose);
    }
    else if (row.action == AInfoSay)
    {
        OpenEntry(Purpose::Say, "Say something", "", 48);
        Play(c, NativeSettings::MenuSound::Choose);
    }
}

// --- the screen ----------------------------------------------------------------------------------------------------------------

// What the player pressed before the screen came up is not for it: the keys, typed letters, clicks and mouse events the title left unread (the Escape of
// START on the way to the menu stays in the queue, and would read as a Back on the screen's first frame and leave it)
void DropEarlierInput()
{
    int key, kind;
    char typed[64];
    float x, y;
    while (ps2_take_key(&key)) {}
    while (ps2_take_typed(typed, static_cast<int>(sizeof(typed))) > 0) {}
    while (ps2_take_click(&x, &y)) {}
    while (ps2_take_mouse_event(&kind, &x, &y)) {}
}

void Begin()
{
    g = State();
    DropEarlierInput();
    Rules::ClearRoomRules();
    g.open = true;
    g.heldBefore = static_cast<uint32_t>(ps2_read_pad());
    ps2_capture_pad(1);
}

void Finish(Ps2Cpu* c)
{
    Typing::Claim(false);
    ps2_capture_pad(0);
    g.open = false;
    (void)c;
}

// One frame of the screen
void Frame(Ps2Cpu* c)
{
    g.frames++;
    const Input in = Gather();   // (the pointer hits the regions the last frame drew)
    if (!g.askedName)
    {
        // A player with no name is asked for one first (Back leaves the entry for the browser)
        g.askedName = true;
        NeedName(Next::None);
    }
    Typing::Claim(g.entry.open);
    if (!g.notice.empty())
    {
        if (in.confirm || in.back || in.clicked)
        {
            g.notice.clear();
            Play(c, NativeSettings::MenuSound::Choose);
        }
    }
    else if (g.entry.open)
    {
        EntryStep(c, in);
    }
    else
    {
        switch (g.page)
        {
        case Page::Menu: MenuStep(c, in); break;
        case Page::Browser: BrowserStep(c, in); break;
        case Page::Host: HostStep(c, in); break;
        case Page::Help: HelpStep(c, in); break;
        case Page::Lobby: LobbyStep(c, in); break;
        case Page::Info: InfoStep(c, in); break;
        }
    }
    if (g.end != State::End::Open)
    {
        return;
    }
    // Drawn: the regions of this frame are what the next frame's pointer hits
    g.regions.clear();
    if (g.entry.open)
    {
        // The entry is a screen of its own: nothing of the page shows through
        Panel(c, g.entry.title);
        PaintEntry(c);
    }
    else if (!g.notice.empty())
    {
        PaintGround(c);   // (the notice is a window of its own: nothing of the page shows through)
    }
    else
    switch (g.page)
    {
    case Page::Menu:
        PaintMenu(c, MenuRows(), g.menuList);
        break;
    case Page::Browser:
        Panel(c, "JOIN");
        PaintBrowser(c, BrowserRows(), g.browserList);
        break;
    case Page::Host:
    {
        Panel(c, "HOST");
        const std::vector<Row> rows = HostRows();
        PaintList(c, g.hostList, rows);
        PaintCard(c, rows[static_cast<size_t>(std::clamp(g.hostList.cursor, 0, static_cast<int>(rows.size()) - 1))].card);
        PaintHints(c, {HintChoose, HintBack, HintChange});
        break;
    }
    case Page::Lobby:
    {
        Panel(c, "LOBBY (PREVIEW)");
        const std::vector<Row> rows = LobbyRows();
        PaintList(c, g.lobbyList, rows, RowTop, Visible, 1);
        PaintCard(c, rows[static_cast<size_t>(std::clamp(g.lobbyList.cursor, 0, static_cast<int>(rows.size()) - 1))].card);
        PaintHints(c, {HintChoose, HintBack, HintScroll});
        break;
    }
    case Page::Info:
    {
        Panel(c, Online::PageTitle(g.infoPage, g_layout->game));
        const std::vector<Row> rows = InfoRows();
        PaintList(c, g.infoList, rows, RowTop, 11, 0);
        PaintHints(c, {HintChoose, HintBack, HintScrollKeys});
        break;
    }
    case Page::Help:
    {
        Panel(c, "HELP WITH CONNECTING");
        const std::vector<Row> rows = HelpRows();
        PaintList(c, g.helpList, rows, RowTop, 11);
        PaintHints(c, {HintChoose, HintBack, HintScroll});
        break;
    }
    }
    if (!g.entry.open && !g.notice.empty())
    {
        const int height = 36 + static_cast<int>(g.notice.size()) * 20 + 30;
        const int top = 224 - height / 2;
        WindowBox(c, 60, top, 580, top + height);
        int y = top + 22;
        for (const std::string& line : g.notice)
        {
            Hud::Text(c, 84, y, White, line, 0x12);
            y += 20;
        }
        PadIcon(c, 84, top + height - 34, Pad::Circle);
        Hud::Text(c, 104, top + height - 35, Dim, "OK", 0x12);
    }
}
}

void Use(const Layout& layout) { g_layout = &layout; }

bool Open() { return g.open; }

TestState Look()
{
    List* list = nullptr;
    switch (g.page)
    {
    case Page::Menu: list = &g.menuList; break;
    case Page::Browser: list = &g.browserList; break;
    case Page::Host: list = &g.hostList; break;
    case Page::Help: list = &g.helpList; break;
    case Page::Lobby: list = &g.lobbyList; break;
    case Page::Info: list = &g.infoList; break;
    }
    return {static_cast<int>(g.page), list->cursor, list->sub, list->first, g.entry.open, static_cast<int>(g.infoPage)};
}

void NetworkRow(Ps2Cpu* c, Ps2Function original)
{
    static const bool off = std::getenv("BH_ONLINE_SCREENS_OFF") != nullptr;
    using Clock = std::chrono::steady_clock;
    // After a server was chosen the game's own step runs each frame until the title hands over to the network overlay: a call within a second
    // of the last is the same visit (a new visit to the row comes a while after)
    static bool handedOver = false;
    static Clock::time_point lastCall;
    const Clock::time_point now = Clock::now();
    const bool sameVisit = now - lastCall < std::chrono::seconds(1);
    lastCall = now;
    if (g_layout == nullptr || off || (handedOver && sameVisit))
    {
        original(c);
        return;
    }
    handedOver = false;
    if (!g.open)
    {
        Begin();
    }
    Frame(c);
    if (g.end == State::End::Open)
    {
        return;
    }
    const bool proceed = g.end == State::End::Proceed;
    const ServerEntry chosen = g.chosen;
    Finish(c);
    if (proceed)
    {
        // On to the game's own network code, pointed at the server chosen: the old PS2 servers' DNS, or the OpenOutbreak server's own
        ps2_network_set_dns(chosen.address.c_str());
        Log("on to the game's network setup with " + chosen.name + " (" + chosen.address + ")");
        handedOver = true;
        original(c);
    }
    else
    {
        const Ps2Cpu saved = *c;
        ps2_call(c, g_layout->cancel);   // the title's own "back to the menu", with the title's work area still in a0
        *c = saved;
    }
}
}
