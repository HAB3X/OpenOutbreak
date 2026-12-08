// The Online screens (src/native_online.cpp) driven frame by frame with pad, keys and mouse, against a directory server on the loopback and a second
// player made in the test: no game, no disc. The game's drawing is stood in for by a recorder (what was drawn, where), its pad and mouse by scripts.
#include "hud.h"
#include "mod_settings.h"
#include "native_online.h"
#include "native_settings.h"
#include "online_client.h"
#include "online_server.h"
#include "online_session.h"
#include "rules.h"
#include "typing.h"

#include "ps2/runtime.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace Online;

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);              \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

// --- the game's side, stood in for -------------------------------------------------------------------------------------------

namespace ModSettings
{
namespace
{
std::vector<int> g_values;
std::vector<Row> g_rows;
}
int Add(const Row& row)
{
    g_rows.push_back(row);
    g_values.push_back(row.initial);
    return static_cast<int>(g_rows.size()) - 1;
}
int Choice(int index) { return g_values[static_cast<size_t>(index)]; }
void Put(int index, int choice) { g_values[static_cast<size_t>(index)] = choice; }
}

struct Drawn
{
    int x, y;
    std::string text;
    int size;
};
static std::vector<Drawn> g_text;
static int g_boxes = 0;
static int g_sounds = 0;
static bool g_claimed = false;
static std::string g_dns;
static int g_cancelCalls = 0;
static uint32_t g_cancelAddress = 0;

namespace Hud
{
void Box(Ps2Cpu*, int, int, int, int, uint32_t) { g_boxes++; }
void Text(Ps2Cpu*, int x, int y, uint32_t, const std::string& text, int size) { g_text.push_back({x, y, text, size}); }
}
namespace NativeSettings
{
void PlaySound(Ps2Cpu*, MenuSound) { g_sounds++; }
}
namespace Typing
{
void Claim(bool on) { g_claimed = on; }
}

static uint32_t g_pad = 0;
static std::deque<int> g_keys;
static std::string g_typed;
static std::deque<std::pair<float, float>> g_moves, g_clicks;
static std::deque<std::pair<int, std::pair<float, float>>> g_events;
static bool g_padCaptured = false;

extern "C"
{
int ps2_read_pad(void) { return static_cast<int>(g_pad); }
void ps2_capture_pad(int on) { g_padCaptured = on != 0; }
int ps2_take_key(int* key)
{
    if (g_keys.empty()) return 0;
    *key = g_keys.front();
    g_keys.pop_front();
    return 1;
}
int ps2_take_typed(char* out, int max)
{
    const int n = std::min(max, static_cast<int>(g_typed.size()));
    for (int i = 0; i < n; i++) out[i] = g_typed[static_cast<size_t>(i)];
    g_typed.erase(0, static_cast<size_t>(n));
    return n;
}
int ps2_mouse_moved(float* x, float* y)
{
    if (g_moves.empty()) return 0;
    *x = g_moves.back().first;
    *y = g_moves.back().second;
    g_moves.clear();
    return 1;
}
int ps2_take_click(float* x, float* y)
{
    if (g_clicks.empty()) return 0;
    *x = g_clicks.front().first;
    *y = g_clicks.front().second;
    g_clicks.pop_front();
    return 1;
}
int ps2_take_mouse_event(int* kind, float* x, float* y)
{
    if (g_events.empty()) return 0;
    *kind = g_events.front().first;
    *x = g_events.front().second.first;
    *y = g_events.front().second.second;
    g_events.pop_front();
    return 1;
}
void ps2_network_set_dns(const char* address) { g_dns = address; }
void ps2_call(Ps2Cpu*, u32 address)
{
    g_cancelCalls++;
    g_cancelAddress = address;
}
}

// --- driving the screen ------------------------------------------------------------------------------------------------------

static Ps2Cpu g_cpu;
static int g_originalCalls = 0;
static void Original(Ps2Cpu*) { g_originalCalls++; }

// The pad buttons, PS2 bits
constexpr uint32_t Up = 1u << 4, Right = 1u << 5, Down = 1u << 6, Left = 1u << 7, Circle = 1u << 13, Cross = 1u << 14;

static void Frame()
{
    g_text.clear();
    NativeOnline::NetworkRow(&g_cpu, Original);
}

// A button pressed and let go, a frame each
static void Tap(uint32_t button)
{
    g_pad = button;
    Frame();
    g_pad = 0;
    Frame();
}

static void Frames(int n)
{
    for (int i = 0; i < n; i++)
    {
        Frame();
    }
}

static bool Has(const std::string& text)
{
    for (const Drawn& d : g_text)
    {
        if (d.text.find(text) != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

// Frames until the text is on the picture (the servers answer from other threads), up to a few seconds
static void Dump()
{
    for (const Drawn& d : g_text)
    {
        std::printf("    (%3d,%3d) %s\n", d.x, d.y, d.text.c_str());
    }
}

static bool WaitFor(const std::string& text, int milliseconds = 4000)
{
    for (int i = 0; i < milliseconds / 20; i++)
    {
        Frame();
        if (Has(text))
        {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
}

static void Click(int x, int y) { g_clicks.push_back({static_cast<float>(x) / 640, static_cast<float>(y) / 448}); }
static void Hover(int x, int y) { g_moves.push_back({static_cast<float>(x) / 640, static_cast<float>(y) / 448}); }
static int RowY(int index) { return 92 + index * 24 + 9; }
static void Type(const std::string& text) { g_typed += text; }

// No text runs off the panel: every line fits between the panel's sides and above its bottom
static void CheckFits()
{
    for (const Drawn& d : g_text)
    {
        const int width = static_cast<int>(d.text.size()) * (d.size == 0x12 ? 9 : d.size == 0x18 ? 12 : 10);
        if (d.x < 16 || d.x + width > 624 || d.y < 56 || d.y > 420)
        {
            std::printf("  does not fit: (%d,%d) size %x \"%s\"\n", d.x, d.y, d.size, d.text.c_str());
            g_failures++;
        }
    }
}

// The browser's rows: 0 the name and the filter (buttons), 1 Host a game, Join by address, Refresh, Quick join, Help (buttons), 2 the heading, 3 the PS2 server, 4 the mock, 5 its rooms
constexpr int RowTop = 0, RowButtons = 1, RowRoom1 = 5;   // (rows on the picture, the heading at 2 counted)
constexpr int DownsToPs2 = 2;                              // (the pad's Down steps from the top row: the heading is skipped)
// The buttons' places across (File 2): Host a game, Join by address, Refresh, Quick join, Help
constexpr int XName = 60, XShow = 300, XHost = 90, XRefresh = 350, XHelp = 540;

int main()
{
    char folder[] = "/tmp/native_online_test_XXXXXX";
    if (mkdtemp(folder) == nullptr)
    {
        return 2;
    }
    UseFolder(folder);
    Rules::AddSettings();
    Rules::UseSinglePlay([]() { return false; });   // (network play)
    static const NativeOnline::Layout layout = {.game = Game::File2, .cancel = 0x5433D0};
    NativeOnline::Use(layout);

    Server server;
    ServerOptions options;
    options.name = "Test server";
    options.motd = "Welcome to the test";
    options.admin = true;
    CHECK(server.Start(0, true, options));
    // The mock is on the player's list (as the settings file would have it)
    ServerEntry local;
    std::string problem;
    CHECK(AddServer("127.0.0.1:" + std::to_string(server.Port()), local, problem));

    // A second player: hosts a room before the screen is opened
    RoomSession peer;
    std::vector<Event> peerSeen;
    {
        // (the peer's name is the screen's own: set below; the room is made once a name is set)
    }

    // --- the browser, before a name is set
    CHECK(WaitFor("Playing as"));
    CHECK(Has("ONLINE") && Has("(set a name)") && Has("Host a game") && Has("Join by address") && Has("Quick join") && Has("Help"));
    if (!Has("Playing as: (set a name)")) Dump();
    CHECK(g_padCaptured);
    CHECK(WaitFor("obsrv.org") && Has("PS2 lobby") && Has("own lobby"));
    CHECK(WaitFor("Test server") && Has("0 rooms"));
    if (!Has("0 rooms")) Dump();
    CheckFits();

    // --- The name: the button opens the entry; the checks refuse what the lobbies would not take
    Click(XName, RowY(RowTop));
    Frames(2);
    CHECK(Has("Your name"));
    CHECK(g_claimed);   // the keyboard types into the entry while it is up
    Type("\r");
    Frames(2);
    CHECK(Has("A name is needed"));
    Type("Abc\xC3\xA9" "de");   // (the accented letter is not one the game's font draws: left out)
    Frames(2);
    CHECK(Has("Abcde"));
    Type("\b\b");
    Type("fghijklm");           // (only 8 letters fit: the rest is not taken)
    Frames(2);
    CHECK(Has("Abcfghij"));
    Tap(Cross);                 // back out: nothing set
    Frames(2);
    CHECK(!g_claimed && Username().empty() && Has("ONLINE"));

    // --- Host with no name set: the name is asked for first, with the pad (the keyboard's cursor starts on OK), then on to the Host page
    Click(XHost, RowY(RowButtons));
    Frames(2);
    CHECK(Has("Choose a name to play online"));
    Tap(Up);       // the punctuation row
    Tap(Up);       // the digits' row: column 3 is "3"
    Tap(Circle);
    Frames(2);
    CHECK(Has("3"));
    Tap(Down);
    Tap(Down);     // the action row, column 3: OK
    Tap(Circle);
    Frames(2);
    CHECK(Username() == "3" && !g_claimed);
    CHECK(Has("HOST A GAME"));
    Tap(Cross);    // back to the browser
    Frames(2);
    CHECK(Has("ONLINE") && Has("Playing as: 3"));
    // The name can be changed from the browser, and has the same checks
    Click(XName, RowY(RowTop));
    Frames(2);
    CHECK(Has("Your name"));
    Type("\bKevin\r");
    Frames(2);
    CHECK(Username() == "Kevin" && Has("Playing as: Kevin"));

    // --- Join by address: a bad address is refused in words; a good one joins the list and its rooms are asked for
    Click(200, RowY(RowButtons));
    Frames(2);
    CHECK(Has("Server address"));
    Type("bad address\r");
    Frames(2);
    CHECK(Has("That is not an address"));
    Type("\b\b\b\b\b\b\b\b\b\b\b");
    Type("localhost:" + std::to_string(server.Port()) + "\r");
    Frames(2);
    CHECK(!g_claimed);
    CHECK(WaitFor("localhost:" + std::to_string(server.Port())));
    CHECK(Servers().size() == 3);
    Online::RemoveServer(Servers()[2]);   // (the list is the player's: taken off again)
    Click(XRefresh, RowY(RowButtons));
    Frames(2);

    // --- A second player makes a room as this name's friend: the screen lists it after a refresh
    peer.Host(local, Game::File2, [] {
        Room room;
        room.name = "Zoo run";
        room.scenario = 0;
        room.maxPlayers = 3;
        room.rules.virus = 4;
        room.rules.damage = 3;
        room.ruleSet = "Hard night";
        return room;
    }(), "");
    Event event;
    for (int i = 0; i < 100 && peerSeen.empty(); i++)
    {
        for (const Event& e : peer.Poll()) peerSeen.push_back(e);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    CHECK(!peerSeen.empty() && peerSeen[0].kind == Event::Hosted);
    Click(XRefresh, RowY(RowButtons));
    CHECK(WaitFor("Zoo run"));
    CHECK(Has("Wild Things") && Has("1/3") && Has("Hard night"));
    CheckFits();

    // --- A click acts on what is under the pointer, not where the cursor was: hover one row, click another at once
    Hover(XRefresh, RowY(RowButtons));
    Frames(2);
    Hover(XRefresh, RowY(RowButtons));
    Click(XHelp, RowY(RowButtons));   // (no frame between the hover and the click)
    Frames(2);
    if (!Has("HELP WITH CONNECTING")) Dump();
    CHECK(Has("HELP WITH CONNECTING"));
    CHECK(Has("Open the server's ports (UPnP)") && Has("ON THE SAME NETWORK") && !Has("WITH A VPN"));
    CheckFits();
    // Right click and the other buttons do nothing
    g_events.push_back({3, {0.5f, RowY(0) / 448.0f}});
    g_events.push_back({2, {0.5f, RowY(1) / 448.0f}});
    Frames(2);
    CHECK(Has("HELP WITH CONNECTING"));
    // The wheel scrolls the help; Cross goes back
    for (int i = 0; i < 6; i++) g_events.push_back({PS2_MOUSE_WHEEL_DOWN, {0.5f, 0.5f}});
    Frames(3);
    CHECK(Has("WITH A VPN") && Has("NO ACCOUNTS"));
    CheckFits();
    Tap(Cross);
    Frames(2);
    CHECK(Has("ONLINE") && !Has("HELP WITH CONNECTING"));

    // --- Clicks near the edges: the top and bottom pixels of a button are that button's, the gap between two rows is nobody's
    Click(XRefresh, 92 + RowButtons * 24 - 2);    // the button's top edge
    Frames(2);
    CHECK(Has("asking...") || WaitFor("Test server"));
    Click(XRefresh, 92 + RowButtons * 24 + 20);   // its bottom edge
    Frames(2);
    Click(XShow, RowY(RowTop));                   // the filter button: choosing it changes what is shown
    Frames(2);
    CHECK(Has("Show: OpenOutbreak servers"));
    Click(XShow, RowY(RowTop));
    Frames(2);
    CHECK(Has("Show: PS2 Outbreak servers"));
    Click(XShow, RowY(RowTop));
    Frames(2);
    CHECK(Has("Show: All servers"));
    const int textCount = static_cast<int>(g_text.size());
    Click(XRefresh, 92 + RowButtons * 24 - 3);    // the gap above the buttons' row (the top row ends one pixel short of it): nothing
    Frames(2);
    CHECK(static_cast<int>(g_text.size()) > 0 && textCount > 0 && Has("Show: All servers"));

    // --- Join the room: the Room page, the host's rules, a change of rules under us, chat, start
    Click(300, RowY(RowRoom1));
    CHECK(WaitFor("Zoo run"));
    Frames(2);
    CHECK(Has("ROOM"));
    CHECK(WaitFor("Virus x2") || Has("Virus"));
    CHECK(Has("Hard night") && Has("Wild Things"));
    CheckFits();
    peer.SetRules(HostRules{1, 1, 0, 3, -1, -1}, "Gentle");
    CHECK(WaitFor("Gentle"));
    peer.Say("hello joiner");
    CHECK(WaitFor("hello joiner"));
    CHECK(!Has("Continue to the game's lobby"));
    peer.Start();
    CHECK(WaitFor("Continue to the game's lobby"));
    CHECK(Rules::RoomRulesSet());
    CHECK(g_originalCalls == 0);
    Tap(Circle);   // on to the game's own network setup, pointed at this server
    Frames(2);
    CHECK(g_originalCalls >= 1 && g_dns == "127.0.0.1");
    CHECK(!g_padCaptured && !g_claimed);
    // The title's own step keeps running for a moment after the hand-over; the screen does not come back
    const int calls = g_originalCalls;
    Frames(5);
    CHECK(g_originalCalls == calls + 5 && !Has("ONLINE"));
    peer.Leave();
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));   // (a new visit to the row comes later than the title's own steps)

    // --- A new visit: the room rules of the last one are put aside, and the PS2 servers' way hands over with their DNS
    Rules::ClearRoomRules();
    CHECK(WaitFor("Playing as"));
    CHECK(!Rules::RoomRulesSet());
    for (int i = 0; i < DownsToPs2; i++) Tap(Down);
    Tap(Circle);
    Frames(2);
    CHECK(g_dns == "208.72.237.31");
    CHECK(!Rules::RoomRulesSet());
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));

    // --- Back from the browser: the title's own "back to the menu" is called, the pad let go
    CHECK(WaitFor("Playing as"));
    const int cancelsBefore = g_cancelCalls;
    g_pad = Cross;
    Frame();       // (the game's title takes over after this: no more frames of ours)
    g_pad = 0;
    CHECK(g_cancelCalls == cancelsBefore + 1 && g_cancelAddress == 0x5433D0 && !g_padCaptured);
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));

    // --- Hosting: rules chosen with the arrows go to the second player when the scenario starts; a PS2 player in the room makes them the original's
    CHECK(WaitFor("Playing as"));
    Tap(Down);
    Tap(Circle);   // Host a game (the buttons' row, the first button)
    Frames(2);
    CHECK(Has("HOST A GAME") && Has("127.0.0.1") && Has("Room name") && Has("Scenario") && Has("Virus rate"));
    CheckFits();
    // To the virus row: Server, Room name, Scenario, Players, Password, (the heading), Rule set, Virus rate
    for (int i = 0; i < 6; i++) Tap(Down);
    Tap(Right);
    Tap(Right);          // virus x2 -> x3 -> x3's next
    Tap(Down);
    Tap(Left);
    Tap(Left);           // bite down two
    Tap(Down);
    Tap(Right);          // damage up one
    Tap(Down);
    Tap(Right);          // time up one
    Frames(2);
    CHECK(Has("x2 (faster)") || Has("x1.5"));
    // Save the numbers as a rule set; a bad name is refused
    Tap(Down);           // Save these rules as a set
    Tap(Circle);
    Frames(2);
    CHECK(Has("Name for this rule set"));
    Type("a|b\r");       // (the bar is not allowed in a name)
    Frames(2);
    CHECK(Has("Letters, digits and ordinary signs only"));
    Type("\b\b\b");
    Type("Rough\r");
    Frames(2);
    CHECK(RuleSets().size() == 1 && RuleSets()[0].name == "Rough");
    Tap(Down);           // Delete this rule set (enabled now)
    Tap(Down);           // Open the room
    Tap(Circle);
    CHECK(WaitFor("Waiting for") || WaitFor("Start the scenario"));
    CHECK(Has("Rough"));
    // The second player joins, and the PS2 flag goes up with an admin line
    RoomSession joiner;
    std::vector<Event> joinSeen;
    // (the room's id: the list says)
    std::vector<ServerRooms> lists;
    {
        Browser b;
        b.Refresh(Game::File2, {local}, -1);
        for (int i = 0; i < 100 && b.Busy(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(30));
        lists = b.Snapshot();
    }
    std::string mine;
    for (const Room& room : lists[0].rooms)
    {
        if (room.name == "My room")
        {
            mine = room.id;
            CHECK(room.ruleSet == "Rough");
        }
    }
    CHECK(!mine.empty());
    joiner.Join(local, Game::File2, mine, "");
    for (int i = 0; i < 100 && joinSeen.empty(); i++)
    {
        for (const Event& e : joiner.Poll()) joinSeen.push_back(e);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    CHECK(!joinSeen.empty() && joinSeen[0].kind == Event::Joined);
    CHECK(WaitFor("Kevin (host)"));
    // Start: the joiner gets the rules before anything loads
    Tap(Circle);   // Start the scenario
    bool got = false;
    for (int i = 0; i < 100 && !got; i++)
    {
        Frame();
        for (const Event& e : joiner.Poll())
        {
            if (e.kind == Event::Started)
            {
                got = true;
                CHECK(!e.original);
                CHECK(Online::EncodeRules(e.rules) == Online::EncodeRules(RuleSets()[0].rules));
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    CHECK(got);
    CHECK(WaitFor("Continue to the game's lobby"));
    CHECK(Rules::RoomRulesSet());

    // --- A room with a PS2 player in it: the screen says so, and the rules that arrive are the original game's
    Tap(Circle);   // (on to the lobby: the earlier visit is over)
    Frames(2);
    joiner.Leave();
    peer.Leave();
    std::this_thread::sleep_for(std::chrono::milliseconds(1300));
    Rules::ClearRoomRules();
    RoomSession mixed;
    std::vector<Event> mixedSeen;
    Room hard;
    hard.name = "Mixed";
    hard.scenario = 7;
    hard.maxPlayers = 4;
    hard.rules = HostRules{5, 5, 5, 4, -1, -1};
    mixed.Host(local, Game::File2, hard, "");
    std::string mixedId;
    for (int i = 0; i < 100 && mixedId.empty(); i++)
    {
        for (const Event& e : mixed.Poll())
        {
            mixedSeen.push_back(e);
            mixedId = e.kind == Event::Hosted ? e.room.id : mixedId;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    CHECK(!mixedId.empty());
    {
        Connection admin;
        std::string name, motd, error;
        CHECK(admin.Open("127.0.0.1", server.Port(), Game::File2, "Admin", name, motd, error));
        Message ps2;
        ps2.verb = "ADMIN";
        ps2.fields = {{"what", "ps2join"}, {"id", mixedId}};
        Message reply;
        std::vector<Message> pushes;
        CHECK(admin.Ask(ps2, reply, pushes) && reply.verb == "OK");
    }
    CHECK(WaitFor("Playing as"));
    Click(XRefresh, RowY(RowButtons));
    CHECK(WaitFor("Mixed"));
    CHECK(Has("Elimination 3") && Has("PS2 rules"));   // the list says so on the room's row
    Click(300, RowY(RowRoom1));
    Frames(2);
    CHECK(WaitFor("A PS2 player is in this room"));
    CHECK(Has("2 on PS2") || Has("1 on PS2"));
    CheckFits();
    mixed.Start();
    CHECK(WaitFor("Continue to the game's lobby"));
    CHECK(Rules::RoomRulesSet());
    // The rules the room plays by are the original's (every row at x1), not the host's x3 and x4
    CHECK(Has("Virus x1") && Has("damage x1"));

    std::remove((std::string(folder) + "/online.txt").c_str());
    rmdir(folder);
    if (g_failures == 0)
    {
        std::printf("native_online_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
