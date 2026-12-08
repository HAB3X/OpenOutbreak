// The Online screens (native_online.h)
#include "native_online.h"

#include "hud.h"
#include "native_settings.h"
#include "online_preview.h"
#include "network.h"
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
// The look of the game's own Network Play screens (File 1's NET file question and caution, ~/Documents/OpenOutbreak-review/online-menu/reference): a blue
// window frame on a dark blue ground, a plate for the title in yellow, idle buttons dark with a blue edge, the chosen one green with a white edge
const uint32_t White = Rgb(255, 255, 255), Dim = Rgb(150, 156, 205), HeadingColour = Rgb(255, 255, 0),
               Warn = Rgb(255, 120, 90), Good = Rgb(110, 235, 130), Line = Rgb(60, 80, 190);
const uint32_t Ground = Rgb(20, 20, 70), FrameBlue = Rgb(70, 100, 225), WindowFill = Rgb(8, 10, 30), PlateFill = Rgb(10, 10, 48), IdleFill = Rgb(12, 10, 52),
               IdleEdge = Rgb(70, 100, 215), ChosenFill = Rgb(16, 110, 16), ChosenCap = Rgb(60, 230, 60);

// The panel (the settings screen's, as the title draws it: boxes, the game has no window pieces loaded there)
constexpr int X0 = 20, Y0 = 66, X1 = 620, Y1 = 424;
constexpr int RowsLeft = 32, RowsRight = 608, RowTop = 92, RowHeight = 24, ValueColumn = 330;

enum class Page { Browser, Host, Room, Help, Lobby, Info };
enum class Purpose { None, Username, RoomName, Password, Address, JoinPassword, Say, RuleSetName };
enum class Next { None, Host, Join, Address };   // what the name entry goes on to once a name is set

// What a row does when it is chosen
enum Action
{
    ANone,
    AName,
    AHost,
    AAddress,
    ARefresh,
    AFilter,
    AQuick,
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
    ARoom,         // arg: the server's number, arg2: the room's
    AHostServer,
    AHostName,
    AHostScenario,
    AHostPlayers,
    AHostPassword,
    AHostRule,     // arg: 0 virus, 1 bite, 2 damage, 3 time
    AHostSet,
    AHostSaveSet,
    AHostDeleteSet,
    AHostAdvanced,
    AHostDifficulty,
    AHostInfinity,
    AHostNightmare,
    AHostTone,
    AHostMode,
    AHostOpen,
    AHostGoLobby,  // a PS2 server: the game's own lobby makes the room
    ARoomStart,
    ARoomReady,
    ARoomVote,
    ARoomLock,
    ARoomDifficulty,
    ARoomMember,
    ARoomMute,
    ARoomKick,
    ARoomAddress,
    ARoomCode,
    ARoomCopyAddress,
    ARoomCopyCode,
    ARoomSay,
    ARoomLeave,
    ARoomContinue,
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

struct HostForm
{
    int server = 0;            // the number in the host page's server choices (the first OpenOutbreak server, or the PS2 one when there is none)
    std::string name = "My room";
    int scenario = 0;
    int players = 4;
    int difficulty = 1;        // the game's own: Easy, Normal, Hard, Very Hard, or Custom (the four numbers)
    bool infinity = false;
    bool nightmare = false;
    int tone = 0;
    int mode = 0;              // File 1: scenario mode or free mode
    std::string password;
    HostRules rules;
    std::string ruleSet;       // the saved rule set the rules are, "" for custom numbers
    bool advanced = false;     // the folded rows are shown
};

struct State
{
    bool open = false;
    Page page = Page::Browser;
    int frames = 0;
    bool askedName = false;   // the name entry has been offered once, for a player with no name
    // The waiting room's marks, from the server
    std::vector<std::string> readyNames;
    std::vector<std::pair<std::string, int>> votes;
    bool mapLocked = false;
    bool myReady = false;
    std::set<std::string> muted;   // the players this one muted
    int showAddressUntil = 0, showCodeUntil = 0;   // the frame the shared address and room code hide again (they start hidden, so they stay off a stream)
    uint32_t heldBefore = 0;
    int heldFrames = 0;
    int mx = -1, my = -1;
    List browserList, hostList, roomList, helpList, lobbyList, infoList;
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
    std::string notice;
    std::vector<Region> regions;
    HostForm host;
    std::unique_ptr<Online::RoomSession> session;
    ServerEntry roomServer;       // the server the session is on
    Room room;
    bool inRoom = false;          // the room was entered (or is being)
    bool isHost = false;
    bool started = false;
    HostRules startRules;
    bool startOriginal = false;
    std::vector<std::string> chat;
    std::string pendingJoinId;
    ServerEntry pendingJoinServer;
    // How the screen ended: still open, on to the game's network code (with this server), or back to the title's menu
    enum class End { Open, Proceed, Cancel } end = End::Open;
    ServerEntry chosen;
};
State g;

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

std::vector<std::string> Wrap(const std::string& text, int chars)
{
    std::vector<std::string> lines;
    std::string current, word;
    auto flush = [&] {
        if (!word.empty())
        {
            if (!current.empty() && static_cast<int>(current.size() + 1 + word.size()) > chars)
            {
                lines.push_back(current);
                current.clear();
            }
            current += (current.empty() ? "" : " ") + word;
            word.clear();
        }
    };
    for (const char ch : text)
    {
        if (ch == ' ')
        {
            flush();
        }
        else
        {
            word += ch;
        }
    }
    flush();
    if (!current.empty())
    {
        lines.push_back(current);
    }
    return lines;
}

// Title case for a plate ("MESSAGE OF THE DAY" -> "Message of the day")
std::string PlateText(const std::string& text)
{
    std::string out;
    bool first = true;
    for (const char ch : text)
    {
        out += first ? static_cast<char>(std::toupper(static_cast<unsigned char>(ch))) : static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        first = false;
    }
    return out;
}

// A window: a blue frame with its corners cut, a dark fill
void WindowBox(Ps2Cpu* c, int x0, int y0, int x1, int y1)
{
    Hud::Box(c, x0, y0, x1, y1, FrameBlue);
    Hud::Box(c, x0 + 4, y0 + 4, x1 - 4, y1 - 4, WindowFill);
    Hud::Box(c, x0 + 7, y0 + 7, x1 - 7, y0 + 8, Rgb(24, 30, 80));
    Hud::Box(c, x0 + 7, y1 - 8, x1 - 7, y1 - 7, Rgb(24, 30, 80));
    // the corners cut: steps of the ground's colour
    for (int i = 0; i < 4; i++)
    {
        const int w = 12 - i * 3;
        Hud::Box(c, x0, y0 + i * 3, x0 + w, y0 + i * 3 + 3, Ground);
        Hud::Box(c, x1 - w, y0 + i * 3, x1, y0 + i * 3 + 3, Ground);
        Hud::Box(c, x0, y1 - i * 3 - 3, x0 + w, y1 - i * 3, Ground);
        Hud::Box(c, x1 - w, y1 - i * 3 - 3, x1, y1 - i * 3, Ground);
    }
}

// The screen: the ground, the title on its plate, the window
void Panel(Ps2Cpu* c, const std::string& heading)
{
    Hud::Box(c, 0, 0, 640, 448, Ground);
    Outline(c, 160, 20, 480, 54, IdleEdge, PlateFill);
    const std::string title = PlateText(heading);
    Hud::Text(c, 320 - static_cast<int>(title.size()) * 6, 26, HeadingColour, title, 0x18);
    WindowBox(c, X0, Y0, X1, Y1);
}

// The cursor's bar: a white edge, green inside with a bright end, as the game's own menus mark the chosen button
void CursorBar(Ps2Cpu* c, int x0, int y0, int x1, int y1)
{
    Outline(c, x0, y0, x1, y1, White, ChosenFill);
    Hud::Box(c, x0 + 2, y0 + 2, x0 + 9, y1 - 2, ChosenCap);
}

// --- the rules in words ---

std::string RulesText(const HostRules& rules)
{
    return std::string("Virus ") + Rules::VirusChoices()[rules.virus] + ", bite " + Rules::VirusChoices()[rules.bite] + ", damage " +
           Rules::DamageChoices()[rules.damage] + ", time " + Rules::TimeChoices()[rules.time];
}

std::string RulesShort(const Room& room)
{
    if (!room.ruleSet.empty())
    {
        return room.ruleSet;
    }
    return room.rules == Online::OriginalRules() ? "Original" : "Custom";
}

std::vector<std::string> RoomCard(const Room& room)
{
    std::vector<std::string> card;
    card.push_back(room.name + ": " + Online::ScenarioName(room.game, room.scenario) + ", host " + room.host + ", " + std::to_string(room.players) +
                   " of " + std::to_string(room.maxPlayers) + " players" + (room.locked ? ", password" : ""));
    std::string kind = std::string(Online::DifficultyName(room.difficulty)) + (room.infinity ? ", Infinity" : "") + (room.nightmare ? ", Nightmare" : "") +
                       (room.mode == 1 ? ", Free mode" : "") + (room.tone > 0 ? std::string(", ") + Online::ToneName(room.tone) : "");
    card.push_back(kind);
    if (room.ps2Players > 0)
    {
        card.push_back("A PS2 player is in this room: the original rules apply");
    }
    else
    {
        card.push_back(RulesText(room.rules) + (room.ruleSet.empty() ? "" : " (" + room.ruleSet + ")"));
    }
    return card;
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

constexpr int Visible = 9;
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
int PillWidth(const std::string& label) { return static_cast<int>(label.size()) * 9 + 16; }

void PaintList(Ps2Cpu* c, const List& list, const std::vector<Row>& rows, int top = RowTop, int visible = Visible, int pinned = 0)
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
        if (row.heading || row.plain)
        {
            for (const Cell& cell : row.cells)
            {
                Hud::Text(c, RowsLeft + cell.x, y, cell.colour, cell.text, row.plain ? 0x12 : 0x14);
            }
            if (row.heading)
            {
                Hud::Box(c, RowsLeft, y + 20, RowsRight, y + 21, Line);
            }
            continue;
        }
        const bool here = r == list.cursor;
        if (row.small)
        {
            g.regions.push_back({RowsLeft - 6, y - 3, RowsRight, y + 21, r * TagSteps});
            if (here)
            {
                CursorBar(c, RowsLeft - 6, y - 3, RowsRight, y + 21);
            }
            for (const Cell& cell : row.cells)
            {
                Hud::Text(c, RowsLeft + cell.x, y + 1, cell.colour, cell.text, 0x12);
            }
            continue;
        }
        if (!row.subs.empty())
        {
            int x = RowsLeft;
            for (size_t b = 0; b < row.subs.size(); b++)
            {
                const Sub& sub = row.subs[b];
                const int width = PillWidth(sub.label);
                g.regions.push_back({x, y - 2, x + width, y + 21, r * TagSteps + static_cast<int>(b)});
                const bool focus = here && static_cast<int>(b) == list.sub;
                if (focus) { CursorBar(c, x, y - 2, x + width, y + 21); } else { Outline(c, x, y - 2, x + width, y + 21, IdleEdge, IdleFill); }
                Hud::Text(c, x + 8, y + 1, sub.enabled ? White : Dim, sub.label, 0x12);
                x += width + 8;
            }
            continue;
        }
        g.regions.push_back({RowsLeft - 6, y - 3, RowsRight, y + 21, r * TagSteps});
        if (here)
        {
            CursorBar(c, RowsLeft - 6, y - 3, RowsRight, y + 21);
        }
        for (const Cell& cell : row.cells)
        {
            Hud::Text(c, RowsLeft + cell.x, y, row.enabled ? cell.colour : Dim, cell.text);
        }
    }
    // The scroll bar, when the rows do not all fit
    g.bar.valid = false;
    if (count - pinned > room)
    {
        const int y0 = top + pinned * RowHeight, y1 = top + visible * RowHeight - 4;
        const int span = y1 - y0;
        const int thumb = std::max(16, span * room / (count - pinned));
        const int at = y0 + (span - thumb) * (list.first - pinned) / std::max(1, count - pinned - room);
        Hud::Box(c, 612, y0, 618, y1, Rgb(24, 36, 64));
        Outline(c, 612, at, 618, at + thumb, g.dragging ? White : Rgb(120, 140, 190), g.dragging ? Rgb(60, 100, 190) : Rgb(60, 80, 130));
        g.bar = {true, 608, y0, 622, y1, pinned, count, room};
    }
    // The scroll marks
    if (list.first > pinned)
    {
        Hud::Text(c, RowsRight - 14, top + pinned * RowHeight - 14, Dim, "^", 0x12);
    }
    if (list.first + room < count)
    {
        Hud::Text(c, RowsRight - 14, top + visible * RowHeight - 6, Dim, "v", 0x12);
    }
}

void PaintCard(Ps2Cpu* c, const std::vector<std::string>& card)
{
    Outline(c, RowsLeft - 6, 316, RowsRight, 392, IdleEdge, Rgb(6, 8, 28));
    int y = 322;
    for (const std::string& line : card)
    {
        for (const std::string& part : Wrap(line, 56))
        {
            if (y > 372)
            {
                return;
            }
            Hud::Text(c, RowsLeft + 4, y, White, part, 0x12);
            y += 18;
        }
    }
}

void PaintHint(Ps2Cpu* c, const std::string& hint) { Hud::Text(c, RowsLeft, 398, Dim, hint, 0x12); }

Row ActionRow(Action action, const std::string& label, const std::string& value, const std::string& card, bool enabled = true)
{
    Row row;
    row.action = action;
    row.enabled = enabled;
    row.cells = {{0, label, White}};
    if (!value.empty())
    {
        row.cells.push_back({ValueColumn - RowsLeft, value, Good});
    }
    row.card = Wrap(card, 56);
    return row;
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
void StartHosting();
void StartJoin(const ServerEntry& server, const std::string& roomId, const std::string& password);
void ChooseServer(const ServerEntry& server);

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
        }
        else if (after == Next::Address)
        {
            OpenEntry(Purpose::Address, "Server address", "", 40);
        }
        else if (after == Next::Join && !g.pendingJoinId.empty())
        {
            const ServerEntry server = g.pendingJoinServer;
            const std::string id = g.pendingJoinId;
            g.pendingJoinId.clear();
            StartJoin(server, id, "");
        }
        break;
    }
    case Purpose::RoomName:
        if (e.text.empty())
        {
            e.problem = "A room needs a name";
            return;
        }
        g.host.name = e.text;
        e.open = false;
        break;
    case Purpose::Password:
        g.host.password = e.text;
        e.open = false;
        break;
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
            g.notice = "Preview: " + keep + " is not connected to.";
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
    case Purpose::JoinPassword:
    {
        e.open = false;
        const std::string id = g.pendingJoinId;
        g.pendingJoinId.clear();
        StartJoin(g.pendingJoinServer, id, e.text);
        break;
    }
    case Purpose::Say:
        e.open = false;
        if (!e.text.empty() && g.session)
        {
            g.session->Say(e.text);
        }
        else if (!e.text.empty() && g.page == Page::Info)
        {
            g.previewChat.push_back(Online::Username() + ": " + e.text);
        }
        break;
    case Purpose::RuleSetName:
    {
        std::string problem;
        if (!Online::SaveRuleSet(e.text, g.host.rules, problem))
        {
            e.problem = problem;
            return;
        }
        g.host.ruleSet = e.text;
        e.open = false;
        break;
    }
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
    g.pendingJoinId.clear();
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
    y0 = 196 + row * 26;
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
    WindowBox(c, 50, 74, 590, 410);
    Hud::Text(c, 76, 90, HeadingColour, e.title);
    Outline(c, 76, 122, 564, 152, IdleEdge, Rgb(6, 8, 28));
    const bool blink = (g.frames / 20) % 2 == 0;
    Hud::Text(c, 86, 128, White, e.text + (blink ? "_" : ""));
    if (!e.problem.empty())
    {
        Hud::Text(c, 76, 160, Warn, e.problem, 0x12);
    }
    else
    {
        Hud::Text(c, 76, 160, Dim, std::to_string(e.text.size()) + " of " + std::to_string(e.max) + " letters. Type, or choose keys", 0x12);
    }
    for (int row = 0; row <= KeyRowCount; row++)
    {
        for (int col = 0; col < RowLength(row); col++)
        {
            int x0, y0, x1, y1;
            KeyPlace(row, col, x0, y0, x1, y1);
            g.regions.push_back({x0, y0, x1, y1, row * 100 + col});
            const bool here = row == e.row && col == e.col;
            if (here) { CursorBar(c, x0, y0, x1, y1); } else { Outline(c, x0, y0, x1, y1, IdleEdge, IdleFill); }
            if (row < KeyRowCount)
            {
                Hud::Text(c, x0 + 12, y0 + 2, White, std::string(1, KeyRows[row][col]));
            }
            else
            {
                const std::string label = ActionKeys[col];
                Hud::Text(c, x0 + (98 - static_cast<int>(label.size()) * 10) / 2, y0 + 2, White, label);
            }
        }
    }
}

// --- the browser ---------------------------------------------------------------------------------------------------------------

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

bool OpenRoom(const Room& room) { return room.players < room.maxPlayers && !room.members.empty(); }

Sub Button(Action action, const std::string& label, const std::string& card, bool enabled = true)
{
    Sub sub;
    sub.action = action;
    sub.label = label;
    sub.enabled = enabled;
    sub.card = Wrap(card, 56);
    return sub;
}

// The browser's rows: two rows of buttons pinned at the top (your name and the filter; what you can do), the heading, then the servers and rooms
std::vector<Row> BrowserRows()
{
    std::vector<Row> rows;
    const std::string name = Online::Username();
    Row top;
    top.subs = {Button(AName, "Playing as: " + (name.empty() ? std::string("(set a name)") : name),
                       "Your name on every server. Choose it to change it. A name has 1 to 8 letters, digits or signs."),
                Button(AFilter, std::string("Show: ") + FilterNames[g.filter], "Choose to show all servers, only OpenOutbreak servers or only PS2 servers.")};
    rows.push_back(top);
    Row buttons;
    buttons.subs = {Button(AHost, "Host a game", "Make a room on a server and set its rules. The game's own lobby then takes the players in."),
                    Button(AAddress, "Join by address", "Type a server's address to add it to this list. Add :port if it does not use the usual one (8700)."),
                    Button(ARefresh, "Refresh", "Ask every server on the list for its rooms again.")};
    if (g_layout->game == Game::File2)
    {
        bool any = false;
        for (const ServerRooms& list : g_lists)
        {
            for (const Room& room : list.rooms)
            {
                any = any || (!room.locked && OpenRoom(room));
            }
        }
        buttons.subs.push_back(Button(AQuick, "Quick join", "Join the fullest open room without a password on any OpenOutbreak server.", any));
    }
    if (Online::PreviewOn())
    {
        buttons.subs.push_back(Button(ALobby, "Lobby", "The lobby's pages with made-up data: areas, chat, partners, messages, records, rankings and the rest."));
    }
    buttons.subs.push_back(Button(AHelp, "Help", "Opening ports on the router, playing over a VPN, and which ports a server uses."));
    rows.push_back(buttons);
    bool asking = false;
    for (const ServerRooms& list : g_lists)
    {
        asking = asking || list.state == Load::Waiting || list.refreshing;
    }
    rows.push_back(Heading(asking ? "SERVERS AND ROOMS (asking...)" : "SERVERS AND ROOMS"));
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
        server.cells = {{0, Fit(list.serverName.empty() ? list.server.name : list.serverName, 26), HeadingColour}, {290, Fit(where, 17), Dim}, {450, state, colour}};
        if (!list.server.directory)
        {
            server.card = Wrap("The old PS2 Outbreak servers. The game's own lobby makes and lists the rooms, with the original rules. Choose it to go there.", 56);
        }
        else if (list.state == Load::Failed)
        {
            server.card = Wrap(list.error + ". Choose Refresh to try again" + (list.server.saved ? ", or Forget to remove this server." : "."), 56);
        }
        else
        {
            server.card = Wrap(list.motd.empty() ? "An OpenOutbreak server. Choose it to go to its lobby." : list.motd + ". Choose it to go to its lobby.", 56);
        }
        if (list.server.saved && list.server.directory)
        {
            // A server of the player's own list: the server, and two buttons for what can be done with it (nothing is left to a key nobody sees)
            const std::string label = std::string(list.server.favourite ? "* " : "") + Fit(list.serverName.empty() ? list.server.name : list.serverName, 14) + "  " + Fit(where, 17) + "  " + state;
            Sub open = Button(AServer, label, list.motd.empty() ? "An OpenOutbreak server. Choose it to go to its lobby." : list.motd + ". Choose it to go to its lobby.");
            Sub pin = Button(AFavourite, list.server.favourite ? "Unpin" : "Pin", "A pinned server stays at the top of the list.");
            Sub forget = Button(AForget, "Forget", "Takes this server off your list. Servers you play on come back when you join them again.");
            server.cells.clear();
            server.subs = {open, pin, forget};
        }
        rows.push_back(server);
        for (size_t r = 0; r < list.rooms.size(); r++)
        {
            const Room& room = list.rooms[r];
            Row row;
            row.action = ARoom;
            row.arg = static_cast<int>(s);
            row.arg2 = static_cast<int>(r);
            row.enabled = OpenRoom(room);
            row.cells = {{24, Fit(room.name, 14), White},
                         {172, Fit(Online::ScenarioName(room.game, room.scenario), 17), White},
                         {350, std::to_string(room.players) + "/" + std::to_string(room.maxPlayers), White},
                         {392, room.ps2Players > 0 ? "PS2 rules" : Fit(RulesShort(room), 10), room.ps2Players > 0 ? Warn : Good},
                         {504, room.locked ? "Password" : "", Dim}};
            row.card = RoomCard(room);
            rows.push_back(row);
        }
    }
    return rows;
}

void ChooseServer(const ServerEntry& server)
{
    if (Online::PreviewOn())
    {
        // Nothing is connected to: the game's own lobby is where this would go on, and it is not started
        g.notice = server.directory ? "Preview: the game's own lobby takes over here, on " + server.name + ". Nothing is connected."
                                    : "Preview: the PS2 servers' lobby takes over here. Nothing is connected.";
        if (server.directory && g.page == Page::Browser)
        {
            g.notice.clear();
            g.page = Page::Lobby;
            g.lobbyList = List{};
        }
        return;
    }
    if (server.directory && !Network::LobbyRedirected())
    {
        // An OpenOutbreak server has no lobby of the game's own yet: only a PS2 server is handed over to the game's own network setup
        g.notice = "The game's own lobby for OpenOutbreak servers is not ready yet. Host a game or join a room on this server instead.";
        return;
    }
    if (!g.started)
    {
        Rules::ClearRoomRules();   // no room of ours: the game's own lobby, and the original rules
    }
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

void StartJoin(const ServerEntry& server, const std::string& roomId, const std::string& password)
{
    g.session = std::make_unique<Online::RoomSession>();
    g.roomServer = server;
    g.room = Room{};
    g.inRoom = true;
    g.isHost = false;
    g.started = false;
    g.chat.clear();
    g.page = Page::Room;
    g.roomList = List{};
    g.session->Join(server, g_layout->game, roomId, password);
}

void BrowserStep(Ps2Cpu* c, const Input& in)
{
    if (!g.refreshed)
    {
        RefreshRooms();
    }
    g_lists = g.browser.Snapshot();
    std::vector<Row> rows = BrowserRows();
    const Chosen chosen = RunList(c, g.browserList, rows, in, Visible, 3);
    if (in.back)
    {
        g.end = State::End::Cancel;
        Play(c, NativeSettings::MenuSound::Back);
        return;
    }
    const Row& under = rows[static_cast<size_t>(std::clamp(g.browserList.cursor, 0, static_cast<int>(rows.size()) - 1))];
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
    case AHost:
        if (!NeedName(Next::Host))
        {
            g.page = Page::Host;
            g.hostList = List{};
        }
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
    case AQuick:
    {
        const Room* best = nullptr;
        const ServerRooms* where = nullptr;
        for (const ServerRooms& list : g_lists)
        {
            for (const Room& room : list.rooms)
            {
                if (!room.locked && OpenRoom(room) && (best == nullptr || room.players > best->players))
                {
                    best = &room;
                    where = &list;
                }
            }
        }
        if (best != nullptr)
        {
            if (Online::Username().empty())
            {
                g.pendingJoinId = best->id;
                g.pendingJoinServer = where->server;
                NeedName(Next::Join);
            }
            else
            {
                StartJoin(where->server, best->id, "");
            }
        }
        break;
    }
    case AServer:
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
    case ARoom:
    {
        const ServerRooms& list = g_lists[static_cast<size_t>(row.arg)];
        const Room& room = list.rooms[static_cast<size_t>(row.arg2)];
        g.pendingJoinId = room.id;
        g.pendingJoinServer = list.server;
        if (Online::Username().empty())
        {
            NeedName(Next::Join);
        }
        else if (room.locked)
        {
            OpenEntry(Purpose::JoinPassword, "Password for " + room.name, "", 12);
        }
        else
        {
            g.pendingJoinId.clear();
            StartJoin(list.server, room.id, "");
        }
        break;
    }
    default:
        break;
    }
}

void PaintBrowser(Ps2Cpu* c, const std::vector<Row>& rows, const List& list)
{
    PaintList(c, list, rows, RowTop, Visible, 3);
    if (!rows.empty())
    {
        const Row& under = rows[static_cast<size_t>(std::clamp(list.cursor, 0, static_cast<int>(rows.size()) - 1))];
        PaintCard(c, under.subs.empty() ? under.card : under.subs[static_cast<size_t>(std::clamp(list.sub, 0, static_cast<int>(under.subs.size()) - 1))].card);
    }
    PaintHint(c, "Circle: choose   Cross: back   Wheel: scroll");
}

// --- hosting -----------------------------------------------------------------------------------------------------------------

// The servers a room can be made on: the OpenOutbreak ones, then the PS2 one
std::vector<ServerEntry> HostServers()
{
    std::vector<ServerEntry> out;
    for (const ServerEntry& server : ListedServers())
    {
        if (server.directory)
        {
            out.push_back(server);
        }
    }
    out.push_back(Online::Ps2Server());
    return out;
}

void StartHosting()
{
    const std::vector<ServerEntry> servers = HostServers();
    const ServerEntry server = servers[static_cast<size_t>(std::clamp(g.host.server, 0, static_cast<int>(servers.size()) - 1))];
    Room room;
    room.name = g.host.name;
    room.scenario = g.host.scenario;
    room.maxPlayers = g.host.players;
    room.difficulty = g.host.difficulty;
    room.infinity = g.host.infinity;
    room.nightmare = g.host.nightmare && g_layout->game == Game::File2;
    room.tone = g_layout->game == Game::File2 ? g.host.tone : 0;
    room.mode = g_layout->game == Game::File1 ? g.host.mode : 0;
    // The four numbers are the room's only when the difficulty is Custom; otherwise every row is at the game's own
    room.rules = g.host.difficulty == 4 ? g.host.rules : Online::OriginalRules();
    room.ruleSet = g.host.difficulty == 4 ? g.host.ruleSet : "";
    g.session = std::make_unique<Online::RoomSession>();
    g.roomServer = server;
    g.room = Room{};
    g.inRoom = true;
    g.isHost = true;
    g.started = false;
    g.chat.clear();
    g.page = Page::Room;
    g.roomList = List{};
    g.session->Host(server, g_layout->game, room, g.host.password);
}

std::vector<Row> HostRows()
{
    std::vector<Row> rows;
    const std::vector<ServerEntry> servers = HostServers();
    g.host.server = std::clamp(g.host.server, 0, static_cast<int>(servers.size()) - 1);
    const ServerEntry& server = servers[static_cast<size_t>(g.host.server)];
    rows.push_back(ActionRow(AHostServer, "Server", Fit(server.name, 26),
                             server.directory ? "Where the room is made. Left and right choose; the servers are the ones on your list."
                                              : "The old PS2 Outbreak servers. Their own lobby makes the room, with the original rules."));
    if (!server.directory)
    {
        rows.push_back(ActionRow(AHostGoLobby, "Go to the PS2 lobby", "", "The game's own network screens take over. Rules are the original game's."));
        return rows;
    }
    const std::string password = g.host.password.empty() ? "None" : std::string(g.host.password.size(), '*');
    rows.push_back(ActionRow(AHostName, "Room name", Fit(g.host.name, 20), "What the room is called in the lists."));
    rows.push_back(ActionRow(AHostScenario, "Scenario", Fit(Online::ScenarioName(g_layout->game, g.host.scenario), 22), "The scenario the room plays."));
    static const char* const DifficultyNotes[] = {"The game's Easy: the gentlest enemies.", "The game's Normal.", "The game's Hard.", "The game's Very Hard.",
                                                  "Your own numbers for the virus gauge, damage and timers (they show below)."};
    rows.push_back(ActionRow(AHostDifficulty, "Difficulty", Online::DifficultyName(g.host.difficulty), DifficultyNotes[g.host.difficulty]));
    if (g_layout->game == Game::File1)
    {
        rows.push_back(ActionRow(AHostMode, "Game mode", g.host.mode == 0 ? "Scenario mode" : "Free mode",
                                 g.host.mode == 0 ? "Play the scenario as written; its clear times are ranked." : "Free mode: its own clear times (File 1's second server kind)."));
    }
    rows.push_back(ActionRow(AHostPlayers, "Players in the room", std::to_string(g.host.players), "How many players the room holds, 2 to 4."));
    if (g.host.difficulty == 4)
    {
        // The extra rows appear only while their own switch is on
        rows.push_back(Heading("CUSTOM NUMBERS"));
        rows.push_back(ActionRow(AHostSet, "Rule set", g.host.ruleSet.empty() ? "Custom numbers" : Fit(g.host.ruleSet, 20),
                                 "Left and right pick one of your saved sets, or your own numbers. A set's name shows on the room's card."));
        const char* const names[4] = {"Virus gauge rise over time", "Virus gauge added per bite", "Damage taken per hit", "Scenario timer speed"};
        const char* const notes[4] = {"How fast the virus gauge rises with time.", "How much a bite adds to the virus gauge.",
                                      "The hit points a player loses to each hit.", "How fast the scenario's timers (the escape countdown) run."};
        const char* const* choices[4] = {Rules::VirusChoices(), Rules::VirusChoices(), Rules::DamageChoices(), Rules::TimeChoices()};
        const int values[4] = {g.host.rules.virus, g.host.rules.bite, g.host.rules.damage, g.host.rules.time};
        for (int i = 0; i < 4; i++)
        {
            Row row = ActionRow(AHostRule, names[i], choices[i][values[i]],
                                std::string(notes[i]) + " Every OpenOutbreak player gets these before the scenario loads. A PS2 player in the room keeps the original rules for all.");
            row.arg = i;
            rows.push_back(row);
        }
    }
    rows.push_back(Heading("ROOM OPTIONS"));
    rows.push_back(ActionRow(AHostInfinity, "Infinite ammo (Infinity)", g.host.infinity ? "On" : "Off", "The game's Infinity option for the room. Shown on the room's card."));
    if (g_layout->game == Game::File2)
    {
        rows.push_back(ActionRow(AHostNightmare, "Nightmare", g.host.nightmare ? "On" : "Off", "The game's Nightmare option for the room. Shown on the room's card."));
        rows.push_back(ActionRow(AHostTone, "Room tone", Online::ToneName(g.host.tone), "A line for the room's card, as the game's own lobby has (anyone welcome, fastest clear, beginners wanted...)."));
    }
    rows.push_back(ActionRow(AHostOpen, "Open the room", "", "Make the room on " + server.name + " and wait for players."));
    // Rarely used: folded until asked for
    rows.push_back(ActionRow(AHostAdvanced, g.host.advanced ? "Advanced: hide" : "Advanced: show", "", "A password for the room, and saving or deleting rule sets."));
    if (g.host.advanced)
    {
        rows.push_back(ActionRow(AHostPassword, "Room password", password, "Only players who know it can join. Leave it empty for an open room."));
        rows.push_back(ActionRow(AHostSaveSet, "Save these rules as a set", "", "Keeps the four numbers above under a name, for any room you make later."));
        rows.push_back(ActionRow(AHostDeleteSet, "Delete this rule set", "", "Forgets the saved set shown above. The numbers stay as they are.", !g.host.ruleSet.empty()));
    }
    return rows;
}

int Cycle(int value, int by, int count) { return (value + by + count) % count; }

void HostStep(Ps2Cpu* c, const Input& in)
{
    const std::vector<Row> rows = HostRows();
    const Chosen chosen = RunList(c, g.hostList, rows, in);
    if (in.back)
    {
        g.page = Page::Browser;
        Play(c, NativeSettings::MenuSound::Back);
        return;
    }
    const Row& under = rows[static_cast<size_t>(std::clamp(g.hostList.cursor, 0, static_cast<int>(rows.size()) - 1))];
    const int by = chosen.adjust != 0 ? chosen.adjust : (chosen.row >= 0 ? 1 : 0);
    if (by == 0)
    {
        return;
    }
    const Row& row = chosen.row >= 0 ? rows[static_cast<size_t>(chosen.row)] : under;
    Play(c, chosen.row >= 0 ? NativeSettings::MenuSound::Choose : NativeSettings::MenuSound::Move);
    switch (row.action)
    {
    case AHostServer:
        g.host.server = Cycle(g.host.server, by, static_cast<int>(HostServers().size()));
        break;
    case AHostName:
        if (chosen.row >= 0)
        {
            OpenEntry(Purpose::RoomName, "Room name", g.host.name, 16);
        }
        break;
    case AHostScenario:
        g.host.scenario = Cycle(g.host.scenario, by, Online::ScenarioCount(g_layout->game));
        break;
    case AHostPlayers:
        g.host.players = 2 + Cycle(g.host.players - 2, by, 3);
        break;
    case AHostPassword:
        if (chosen.row >= 0)
        {
            OpenEntry(Purpose::Password, "Room password (empty for none)", g.host.password, 12);
        }
        break;
    case AHostDifficulty:
        g.host.difficulty = Cycle(g.host.difficulty, by, 5);
        break;
    case AHostInfinity:
        g.host.infinity = !g.host.infinity;
        break;
    case AHostNightmare:
        g.host.nightmare = !g.host.nightmare;
        break;
    case AHostTone:
        g.host.tone = Cycle(g.host.tone, by, Online::ToneCount());
        break;
    case AHostMode:
        g.host.mode = 1 - g.host.mode;
        break;
    case AHostAdvanced:
        if (chosen.row >= 0)
        {
            g.host.advanced = !g.host.advanced;
        }
        break;
    case AHostSet:
    {
        // Custom numbers, then the saved sets in turn; a set puts its numbers in the four rows
        const std::vector<Online::RuleSet> sets = Online::RuleSets();
        int at = -1;
        for (size_t i = 0; i < sets.size(); i++)
        {
            at = sets[i].name == g.host.ruleSet ? static_cast<int>(i) : at;
        }
        const int next = Cycle(at + 1, by, static_cast<int>(sets.size()) + 1) - 1;
        if (next < 0)
        {
            g.host.ruleSet.clear();
        }
        else
        {
            g.host.ruleSet = sets[static_cast<size_t>(next)].name;
            g.host.rules = sets[static_cast<size_t>(next)].rules;
        }
        break;
    }
    case AHostSaveSet:
        if (chosen.row >= 0)
        {
            OpenEntry(Purpose::RuleSetName, "Name for this rule set", g.host.ruleSet, 16);
        }
        break;
    case AHostDeleteSet:
        if (chosen.row >= 0)
        {
            Online::DeleteRuleSet(g.host.ruleSet);
            g.host.ruleSet.clear();
        }
        break;
    case AHostRule:
    {
        int* value[4] = {&g.host.rules.virus, &g.host.rules.bite, &g.host.rules.damage, &g.host.rules.time};
        const int counts[4] = {6, 6, 6, 5};
        *value[row.arg] = Cycle(*value[row.arg], by, counts[row.arg]);
        // Changed by hand: no longer the saved set
        for (const Online::RuleSet& set : Online::RuleSets())
        {
            if (set.name == g.host.ruleSet && !(set.rules == g.host.rules))
            {
                g.host.ruleSet.clear();
            }
        }
        break;
    }
    case AHostOpen:
        if (chosen.row >= 0)
        {
            StartHosting();
        }
        break;
    case AHostGoLobby:
        if (chosen.row >= 0)
        {
            ChooseServer(HostServers()[static_cast<size_t>(g.host.server)]);
        }
        break;
    default:
        break;
    }
}

// --- a room ----------------------------------------------------------------------------------------------------------------

void LeaveRoom()
{
    if (g.session)
    {
        g.session->Leave();
        g.session.reset();
    }
    g.inRoom = false;
    g.readyNames.clear();
    g.votes.clear();
    g.mapLocked = g.myReady = false;
    g.muted.clear();
    g.showAddressUntil = g.showCodeUntil = 0;
    g.started = false;
    g.page = Page::Browser;
    RefreshRooms();
}

void PumpSession(Ps2Cpu* c)
{
    if (!g.session)
    {
        return;
    }
    for (const Event& event : g.session->Poll())
    {
        switch (event.kind)
        {
        case Event::Hosted:
        case Event::Joined:
        case Event::Updated:
        {
            g.room = event.room;
            std::string members;
            for (const std::string& name : event.room.members)
            {
                members += (members.empty() ? "" : ", ") + name;
            }
            Log(std::string(event.kind == Event::Hosted ? "room made" : event.kind == Event::Joined ? "room entered" : "room changed") + ": " + event.room.name + ", players [" + members +
                "], scenario " + std::to_string(event.room.scenario) + ", difficulty " + std::to_string(event.room.difficulty) + ", rules " + Online::EncodeRules(event.room.rules) +
                " = " + RulesText(event.room.rules) + ", seed " + std::to_string(event.room.seed));
            break;
        }
        case Event::Chat:
            Log("chat " + event.from + ": " + event.text);
            g.chat.push_back(event.from + ": " + event.text);
            break;
        case Event::Started:
            g.started = true;
            g.startRules = event.rules;
            g.startOriginal = event.original;
            // Every OpenOutbreak player plays the scenario by these (they act once the game is in network play)
            Rules::SetRoomRules({event.rules.virus, event.rules.bite, event.rules.damage, event.rules.time});
            Log("the scenario starts: scenario " + std::to_string(event.room.scenario) + ", difficulty " + std::to_string(event.room.difficulty) + ", seed " +
                std::to_string(event.room.seed));
            Log("the room's rules arrived: " + Online::EncodeRules(event.rules) + " = " + RulesText(event.rules) + (event.original ? " (the original rules: a PS2 player is in the room)" : ""));
            Play(c, NativeSettings::MenuSound::Choose);
            break;
        case Event::Lobby:
            {
                std::string ready, votes;
                for (const std::string& name : event.ready)
                {
                    ready += (ready.empty() ? "" : ",") + name;
                }
                for (const auto& vote : event.votes)
                {
                    votes += (votes.empty() ? "" : ",") + vote.first + "=" + std::to_string(vote.second);
                }
                Log("waiting room: ready [" + ready + "], votes [" + votes + "], map " + (event.locked ? "locked" : "open"));
            }
            g.readyNames = event.ready;
            g.votes = event.votes;
            g.mapLocked = event.locked;
            g.myReady = std::find(event.ready.begin(), event.ready.end(), Online::Username()) != event.ready.end();
            break;
        case Event::Kicked:
            g.notice = "The host removed you from the room";
            LeaveRoom();
            break;
        case Event::Dropped:
            g.chat.push_back(event.from + " dropped out: an AI takes over the character");
            break;
        case Event::Closed:
            if (g.page == Page::Room)
            {
                g.notice = g.isHost ? "The connection to the server ended" : "The host closed the room";
                LeaveRoom();
            }
            break;
        case Event::Failed:
            g.notice = event.text;
            if (g.room.id.empty())
            {
                LeaveRoom();   // the room was never entered
            }
            break;
        }
    }
}

std::vector<Row> RoomRows()
{
    std::vector<Row> rows;
    if (g.started)
    {
        rows.push_back(ActionRow(ARoomContinue, "Continue to the game's lobby", "",
                                 "The scenario is starting with the rules above. The game's own lobby takes the players in."));
    }
    else if (g.isHost)
    {
        rows.push_back(ActionRow(ARoomStart, "Start the scenario", "", "Sends the rules to every OpenOutbreak player, then the game's lobby takes everyone in.", !g.room.id.empty()));
    }
    else
    {
        rows.push_back(ActionRow(ARoomStart, "Waiting for the host to start", "", "The host starts the scenario.", false));
    }
    rows.push_back(ActionRow(ARoomSay, "Say something", "", "Write a line to everyone in the room.", !g.room.id.empty()));
    if (g.isHost && !g.room.id.empty())
    {
        // What a friend needs to join, hidden until it is chosen, and hidden again after a few seconds or when chosen again
        const std::string address = g.roomServer.address + ":" + std::to_string(g.roomServer.port);
        const std::string code = Online::MakeRoomCode(g.roomServer.address, g.roomServer.port);
        const bool addressShown = g.frames < g.showAddressUntil, codeShown = g.frames < g.showCodeUntil;
        Row addressRow = ActionRow(ARoomAddress, "Address to share", addressShown ? address : "**********", "Hidden until chosen, so it stays off a stream. Chosen again, or after a few seconds, it hides.");
        Row codeRow = ActionRow(ARoomCode, "Room code to share", code.empty() ? "needs a numbered address" : codeShown ? code : "***********",
                                "A short code for the same address: a friend types it under Join. Hidden until chosen.", !code.empty());
        // Two buttons each: show or hide, and copy (the clipboard gets the text without it being shown)
        addressRow.cells.clear();
        addressRow.subs = {Button(ARoomAddress, addressShown ? address : "Address: **********", "Hidden until chosen, so it stays off a stream. Chosen again, or after a few seconds, it hides."),
                           Button(ARoomCopyAddress, "Copy", "Puts the address on the clipboard to paste to a friend, without showing it.")};
        codeRow.cells.clear();
        codeRow.subs = {Button(ARoomCode, code.empty() ? "Code: needs a numbered address" : codeShown ? code : "Code: ***********",
                               "A short code for the same address: a friend types it under Join. Hidden until chosen.", !code.empty()),
                        Button(ARoomCopyCode, "Copy", "Puts the room code on the clipboard to paste to a friend, without showing it.", !code.empty())};
        rows.push_back(addressRow);
        rows.push_back(codeRow);
    }
    if (!g.started && !g.room.id.empty())
    {
        // The waiting room: a ready mark, the vote for the scenario, the host's say on the map and the difficulty, and each other player
        rows.push_back(ActionRow(ARoomReady, "Ready", g.myReady ? "yes" : "no", "Marks you ready for the others to see. The host starts the scenario when everyone is."));
        rows.push_back(ActionRow(ARoomVote, "Vote for the scenario", Online::ScenarioName(g.room.game, g.room.scenario),
                                 "Left and Right pick a scenario to vote for. The most votes wins, the host's vote breaks a tie, unless the host locked it."));
        if (g.isHost)
        {
            rows.push_back(ActionRow(ARoomLock, "Lock the scenario", g.mapLocked ? "locked" : "open", "Locked, the scenario shown stays whatever the votes say."));
            const bool ps2 = g.room.ps2Players > 0;
            rows.push_back(ActionRow(ARoomDifficulty, "Difficulty", Online::DifficultyName(g.room.difficulty),
                                     ps2 ? "Left and Right change it. Custom is not available while a PS2 player is in the room."
                                         : "Left and Right change it for everyone in the room."));
        }
        for (const std::string& name : g.room.members)
        {
            if (name == Online::Username())
            {
                continue;
            }
            Row member;
            member.action = ARoomMember;
            const bool isReady = std::find(g.readyNames.begin(), g.readyNames.end(), name) != g.readyNames.end();
            Sub label = Button(ARoomMember, Fit(name, 10) + (isReady ? " (ready)" : ""), "A player in the room.", false);
            Sub mute = Button(ARoomMute, g.muted.count(name) ? "Unmute" : "Mute", "Mute stops this player's chat from reaching you.");
            member.subs = {label, mute};
            if (g.isHost)
            {
                member.subs.push_back(Button(ARoomKick, "Kick", "Takes this player out of the room, and he cannot come back to it."));
            }
            member.arg = static_cast<int>(&name - &g.room.members[0]);
            rows.push_back(member);
        }
    }
    rows.push_back(ActionRow(ARoomLeave, "Leave the room", "", g.isHost ? "Closes the room for everyone." : "Back to the list."));
    return rows;
}

void RoomStep(Ps2Cpu* c, const Input& in)
{
    const std::vector<Row> rows = RoomRows();
    const Chosen chosen = RunList(c, g.roomList, rows, in, 5);
    if (in.back)
    {
        LeaveRoom();
        Play(c, NativeSettings::MenuSound::Back);
        return;
    }
    if (chosen.row < 0 && chosen.adjust == 0)
    {
        return;
    }
    Play(c, chosen.row >= 0 ? NativeSettings::MenuSound::Choose : NativeSettings::MenuSound::Move);
    const Row& chosenRow = rows[static_cast<size_t>(chosen.row >= 0 ? chosen.row : std::clamp(g.roomList.cursor, 0, static_cast<int>(rows.size()) - 1))];
    if (chosen.row < 0 && chosenRow.action != ARoomVote && chosenRow.action != ARoomDifficulty)
    {
        return;   // Left and Right change only the rows that cycle
    }
    const Action action = chosenRow.subs.empty() ? chosenRow.action : chosenRow.subs[static_cast<size_t>(std::min<int>(chosen.sub, static_cast<int>(chosenRow.subs.size()) - 1))].action;
    const int by = chosen.adjust != 0 ? chosen.adjust : 1;
    const std::string member = chosenRow.action == ARoomMember && chosenRow.arg >= 0 && chosenRow.arg < static_cast<int>(g.room.members.size())
                                   ? g.room.members[static_cast<size_t>(chosenRow.arg)] : std::string();
    switch (action)
    {
    case ARoomReady:
        g.myReady = !g.myReady;
        if (g.session)
        {
            g.session->Ready(g.myReady);
        }
        break;
    case ARoomVote:
        if (g.session)
        {
            g.session->Vote(Cycle(g.room.scenario, by, Online::ScenarioCount(g.room.game)));
        }
        break;
    case ARoomLock:
        if (g.session)
        {
            if (g.mapLocked)
            {
                g.session->UnlockMap();
            }
            else
            {
                g.session->LockMap(g.room.scenario);
            }
        }
        break;
    case ARoomDifficulty:
        if (g.session)
        {
            const int levels = g.room.ps2Players > 0 ? 4 : 5;
            g.session->SetRoom(Cycle(std::min(g.room.difficulty, levels - 1), by, levels), -1, -1, -1, -1);
        }
        break;
    case ARoomMute:
        if (!member.empty() && g.session)
        {
            const bool on = g.muted.count(member) == 0;
            if (on)
            {
                g.muted.insert(member);
            }
            else
            {
                g.muted.erase(member);
            }
            g.session->Mute(member, on);
        }
        break;
    case ARoomKick:
        if (!member.empty() && g.session)
        {
            g.session->Kick(member);
        }
        break;
    case ARoomStart:
        if (g.session)
        {
            g.session->Start();
        }
        break;
    case ARoomCopyAddress:
        ps2_set_clipboard((g.roomServer.address + ":" + std::to_string(g.roomServer.port)).c_str());
        g.notice = "Address copied";
        break;
    case ARoomCopyCode:
        ps2_set_clipboard(Online::MakeRoomCode(g.roomServer.address, g.roomServer.port).c_str());
        g.notice = "Room code copied";
        break;
    case ARoomAddress:
        g.showAddressUntil = g.frames < g.showAddressUntil ? 0 : g.frames + 6 * 60;
        break;
    case ARoomCode:
        g.showCodeUntil = g.frames < g.showCodeUntil ? 0 : g.frames + 6 * 60;
        break;
    case ARoomSay:
        OpenEntry(Purpose::Say, "Say something", "", 48);
        break;
    case ARoomLeave:
        LeaveRoom();
        break;
    case ARoomContinue:
        ChooseServer(g.roomServer);
        break;
    default:
        break;
    }
}

void PaintRoom(Ps2Cpu* c, const std::vector<Row>& rows)
{
    int y = 92;
    if (g.room.id.empty())
    {
        Hud::Text(c, RowsLeft, y, Dim, "Connecting...");
    }
    else
    {
        const Room& room = g.room;
        Hud::Text(c, RowsLeft, y, HeadingColour, Fit(room.name, 30));
        Hud::Text(c, 350, y, Dim, Fit(g.roomServer.name, 26), 0x12);
        y += 24;
        Hud::Text(c, RowsLeft, y, White, std::string(Online::ScenarioName(room.game, room.scenario)) + ", host " + room.host + ", " +
                                             std::to_string(room.players) + " of " + std::to_string(room.maxPlayers) + " players");
        y += 22;
        std::string who;
        for (const std::string& member : room.members)
        {
            who += (who.empty() ? "" : ", ") + member + (member == room.host ? " (host)" : "");
        }
        if (room.ps2Players > 0)
        {
            who += (who.empty() ? "" : ", ") + std::to_string(room.ps2Players) + " on PS2";
        }
        Hud::Text(c, RowsLeft, y, Good, Fit(who, 56), 0x12);
        y += 20;
        const HostRules shown = g.started ? g.startRules : Online::EffectiveRules(room);
        (void)shown;
        const bool original = g.started ? g.startOriginal : room.ps2Players > 0;
        Hud::Text(c, RowsLeft, y, White, Fit(RulesText(shown), 56), 0x12);
        y += 18;
        if (original)
        {
            Hud::Text(c, RowsLeft, y, Warn, "A PS2 player is in this room: the original rules apply.", 0x12);
        }
        else if (!room.ruleSet.empty())
        {
            Hud::Text(c, RowsLeft, y, Dim, "The host's rule set: " + room.ruleSet, 0x12);
        }
        else
        {
            Hud::Text(c, RowsLeft, y, Dim, g.started ? "These rules were sent to every OpenOutbreak player." : "The host's rules, sent before the scenario loads.", 0x12);
        }
        y += 18;
        const std::vector<std::string> card = RoomCard(room);
        if (card.size() > 1)
        {
            Hud::Text(c, RowsLeft, y, Good, Fit(card[1], 56), 0x12);
        }
    }
    // The rows, then the chat
    const int top = 216;
    PaintList(c, g.roomList, rows, top, 5);
    Outline(c, RowsLeft - 6, 342, RowsRight, 392, IdleEdge, Rgb(6, 8, 28));
    const int shown = 2;
    const int first = std::max(0, static_cast<int>(g.chat.size()) - shown);
    for (int i = 0; first + i < static_cast<int>(g.chat.size()); i++)
    {
        Hud::Text(c, RowsLeft + 4, 348 + i * 20, White, Fit(g.chat[static_cast<size_t>(first + i)], 56), 0x12);
    }
    if (g.chat.empty())
    {
        Hud::Text(c, RowsLeft + 4, 348, Dim, "Nobody has said anything yet.", 0x12);
    }
    PaintHint(c, "Circle: choose   Cross: leave the room");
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
    {"On the same network", {"Nothing to open. Servers announce themselves, so they show", "up in the list. Or use Join by address with the host's", "address on your network (for example 192.168.1.20)."}},
    {"Over the internet", {"The host's router must send these ports to the server:", "8700 TCP (rooms), 8701 UDP (network announcements),", "53 UDP and 80, 443, 8200, 8300, 8590, 8690 TCP (the game's", "own lobby on an OpenOutbreak server). Use the UPnP row", "above, or forward them in the router by hand. Then give", "players your internet address; they use Join by address."}},
    {"With a VPN (no ports to open)", {"Everyone joins one VPN network (Tailscale, ZeroTier,", "Hamachi, WireGuard). The host gives the address the VPN", "gave them; players use Join by address. Nothing to open."}},
    {"No accounts", {"Nothing to sign up for. Your name stays on this machine", "and goes only to the server you join."}},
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
    rows.push_back(ActionRow(AUpnpOpen, "Open the server's ports (UPnP)", busy ? "working..." : "",
                             "For someone running a server here: asks the router to send the server's ports to this machine. Routers with UPnP off need the ports opened by hand.", !busy));
    rows.push_back(ActionRow(AUpnpClose, "Close them again", "", "Gives the ports back to the router.", !busy && mapped));
    rows.push_back(TextRow(Fit(status, 62), mapped ? Good : Dim));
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
        Row row = ActionRow(ALobbyPage, Online::PageTitle(page, g_layout->game), "", "A page of the game's online lobby, filled with made-up players and records.");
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
            Row row = TextRow(lines[i]);
            row.card = Wrap(lines[i], 56);
            rows.push_back(row);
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
    const Rules::RoomChoices own = Rules::LocalChoices();
    g.host.rules.virus = own.virus;
    g.host.rules.bite = own.bite;
    g.host.rules.damage = own.damage;
    g.host.rules.time = own.time;
    g.open = true;
    g.heldBefore = static_cast<uint32_t>(ps2_read_pad());
    g.session = nullptr;
    ps2_capture_pad(1);
}

void Finish(Ps2Cpu* c)
{
    Typing::Claim(false);
    ps2_capture_pad(0);
    g.session.reset();
    g.open = false;
    (void)c;
}

// One frame of the screen
void Frame(Ps2Cpu* c)
{
    g.frames++;
    const Input in = Gather();   // (the pointer hits the regions the last frame drew)
    PumpSession(c);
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
        case Page::Browser: BrowserStep(c, in); break;
        case Page::Host: HostStep(c, in); break;
        case Page::Room: RoomStep(c, in); break;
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
        // The entry is a window of its own over the plain ground: nothing of the page shows through
        Hud::Box(c, 0, 0, 640, 448, Ground);
        PaintEntry(c);
    }
    else if (!g.notice.empty())
    {
        Hud::Box(c, 0, 0, 640, 448, Ground);   // (the notice is a window of its own: nothing of the page shows through)
    }
    else
    switch (g.page)
    {
    case Page::Browser:
        Panel(c, "ONLINE");
        PaintBrowser(c, BrowserRows(), g.browserList);
        break;
    case Page::Host:
    {
        Panel(c, "HOST A GAME");
        const std::vector<Row> rows = HostRows();
        PaintList(c, g.hostList, rows);
        PaintCard(c, rows[static_cast<size_t>(std::clamp(g.hostList.cursor, 0, static_cast<int>(rows.size()) - 1))].card);
        PaintHint(c, "Circle: choose   Cross: back   Left, right: change");
        break;
    }
    case Page::Room:
        Panel(c, "ROOM");
        PaintRoom(c, RoomRows());
        break;
    case Page::Lobby:
    {
        Panel(c, "LOBBY (PREVIEW)");
        const std::vector<Row> rows = LobbyRows();
        PaintList(c, g.lobbyList, rows, RowTop, Visible, 1);
        PaintCard(c, rows[static_cast<size_t>(std::clamp(g.lobbyList.cursor, 0, static_cast<int>(rows.size()) - 1))].card);
        PaintHint(c, "Circle: choose   Cross: back   Wheel: scroll");
        break;
    }
    case Page::Info:
    {
        Panel(c, Online::PageTitle(g.infoPage, g_layout->game));
        const std::vector<Row> rows = InfoRows();
        PaintList(c, g.infoList, rows, RowTop, 11, 0);
        PaintHint(c, "Circle: choose   Cross: back   Wheel and Page keys: scroll");
        break;
    }
    case Page::Help:
    {
        Panel(c, "HELP WITH CONNECTING");
        const std::vector<Row> rows = HelpRows();
        PaintList(c, g.helpList, rows, RowTop, 11);
        PaintHint(c, "Circle: choose   Cross: back   Wheel: scroll");
        break;
    }
    }
    if (!g.entry.open && !g.notice.empty())
    {
        WindowBox(c, 140, 160, 500, 272);
        int y = 182;
        for (const std::string& line : Wrap(g.notice, 32))
        {
            Hud::Text(c, 166, y, White, line);
            y += 22;
        }
        Hud::Text(c, 166, 238, Dim, "Circle: OK", 0x12);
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
    case Page::Browser: list = &g.browserList; break;
    case Page::Host: list = &g.hostList; break;
    case Page::Room: list = &g.roomList; break;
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
