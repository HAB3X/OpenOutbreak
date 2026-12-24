// The network configuration on the Mac. The game looks for "Your Network Configuration" on a memory card (the BWNETCNF
// directory a network setup tool writes) before it asks netcnf for the configurations in it. On the Mac the network is
// the Mac's, which the runtime's netcnf presents as the one configuration, so no card holds one: the card's check is
// replaced by "there", and the list, its entry and its settings come from the runtime (iop/netcnf.cpp there).
#include "network.h"

#include "mod_settings.h"
#include "online_control.h"
#include "relay_link.h"

#include "pointer.h"

#include "ps2/recomp.h"
#include "ps2/runtime.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

// netwk's check of the chosen card for the BWNETCNF directory (File 2's 0x5C84F0, called in state 4 of the Network Play
// setup's step, 0x5C0410; File 1's 0x5D0C00, the same code): -2 while libmc2 is asked, -1 when the directory is there (the
// setup goes on to read the configurations), any other value an error of the card's
extern "C" void netwk_card_has_netcnf(Ps2Cpu* c) { c->r[2].sd[0] = -1; }

namespace Network
{
namespace
{
// The setup screen's step (0x5BFD40 in File 2): its state, as the step numbers them
enum Step : u32
{
    StepOpen = 0,         // the screen made, then 1 (the list's way) or 2 ("same connection as last time")
    StepList = 5,         // the configuration list (0x5C0970) with its own state, below
    StepQuitDialog = 7,   // "stop connecting?": yes leaves Network Play, no goes back to the list
};
// The work area's bytes the list uses (0x5C0970)
constexpr u32 ListCursor = 0x10;     // the row: 0 edit the network settings, 1 the proxy, 2 on the configurations
constexpr u32 ListChoice = 0x13;     // the configuration (the row - 2), and the first one shown
constexpr u32 ListScroll = 0x14;
constexpr u32 DialogChoice = 0x1F;   // a yes/no dialog's choice
constexpr u32 ListState = 0x20;      // 0 made, 1 choosing, 0x12 connecting with the chosen configuration
constexpr u32 ListCount = 0x24;      // the configurations read (0x5C0410)
constexpr u32 Message = 0x4E;        // the message shown
constexpr u8 ListMade = 0, ListChoosing = 1, ListConnect = 0x12;
constexpr u8 QuitMessage = 0x1A;     // the list's own "stop connecting?" (its Back, the step's state 7)

// A connection tried from this screen since it opened
bool g_tried = false;
}

// The connection list skipped. On the console the list offers the network settings' editor (Sony's setup program, which the
// game starts with LoadExecPS2 after shutting its own pads and sound down: a program the Mac doesn't have, where the game
// stops), the proxy's, and the card's configurations; on the Mac there's one, the Mac's network (the runtime's netcnf). So
// when the list would come up the game is put where choosing that configuration puts it (the list's state 0x12, which
// connects, saves it as the last connection and leaves the screen), as if it had been chosen. If that connection fails the
// game's error is shown and the list would come back: the list's own "stop connecting?" dialog is shown instead (yes leaves
// Network Play, no tries again), so the editor is never reached.
void SetupStep(Ps2Cpu* c, const SetupScreen& screen, void (*step)(Ps2Cpu*))
{
    const u32 gp = c->r[28].uw[0];
    const u32 stepAt = gp + static_cast<u32>(screen.step);
    const u32 before = rd32(stepAt);
    if (before == StepOpen)
    {
        g_tried = false;
    }
    step(c);
    const u32 work = rd32(gp + static_cast<u32>(screen.work));
    const u8 list = rd8(work + ListState);
    if (rd32(stepAt) != StepList || (list != ListMade && list != ListChoosing) || static_cast<s8>(rd8(work + ListCount)) < 1)
    {
        return;
    }
    if (!g_tried || before == StepQuitDialog)
    {
        g_tried = true;
        wr8(work + ListCursor, 2);
        wr8(work + ListChoice, 0);
        wr8(work + ListScroll, 0);
        wr8(work + ListState, ListConnect);
        return;
    }
    // As the list's Back does (0x5C0970 returning -1 to the step)
    wr32(stepAt, StepQuitDialog);
    wr8(work + ListState, ListMade);
    wr8(work + Message, QuitMessage);
    wr8(work + ListCursor, 0);
    wr8(work + DialogChoice, 0);
}

namespace
{
// The flow's screens, and the steps and messages the console's questions come up in (read from runs)
enum Screen : u8 { Caution = 1, NetFile = 2, ConnectionType = 4, Manners = 5 };
constexpr u32 ScreenStep = 1;          // the block's byte 1: the screen's own step
constexpr u8 MenuStep = 2;             // the step the connection type and the manners wait for the player at
constexpr u32 FlowChoice = 0x29;       // the yes/no dialogs' cursor in the flow block, 0 the first row (Yes)
constexpr u32 MenuWord8 = 8, MenuWord10 = 10;   // the other menus' cursors (16 bits), 0 the first row
// File 2's NET file code keeps its own step at +353 and its message at +364: the step 20 asks (message 5 to create the file, 106 to format the card), step 91 notes
// with message 7 that the file saves itself
constexpr u32 NetFileStep = 353, NetFileMessage = 364;
constexpr u8 QuestionStep = 20, NoticeStep = 91;
constexpr u32 CreateQuestion = 5, FormatQuestion = 106, SavedNotice = 7;
// File 1 has the same questions as steps of the screen's own byte 1: 21 asks to create the file, 23 to format the card
constexpr u8 File1CreateStep = 21, File1FormatStep = 23;
// Frames between two answers: a screen takes a press a few frames after it came up, and the next screen must not be answered by the same press
constexpr int AnswerGap = 20;
}

bool File2ConsoleQuestion(u32 block)
{
    if (rd8(block) != NetFile)
    {
        return false;
    }
    const u8 step = rd8(block + NetFileStep);
    const u32 message = rd32(block + NetFileMessage);
    return (step == QuestionStep && (message == CreateQuestion || message == FormatQuestion)) || (step == NoticeStep && message == SavedNotice);
}

bool File1ConsoleQuestion(u32 block)
{
    const u8 step = rd8(block + ScreenStep);
    return rd8(block) == NetFile && (step == File1CreateStep || step == File1FormatStep);
}

void FlowStep(Ps2Cpu* c, const FlowScreen& flow, void (*step)(Ps2Cpu*))
{
    static int wait = 0;
    if (LobbyRedirected())
    {
        wr8(flow.nullText, 0);
    }
    const u32 block = flow.blockWord != 0 ? rd32(c->r[28].uw[0] + static_cast<u32>(flow.blockWord)) : flow.fixedBlock;
    if (block != 0 && wait-- <= 0)
    {
        const u8 screen = rd8(block);
        bool answer = false;
        if (flow.consoleQuestion(block))
        {
            wr8(block + FlowChoice, 0);
            answer = true;
        }
        else if (LobbyRedirected() && ((screen == Caution && rd8(block + ScreenStep) == flow.cautionStep) ||
                                       ((screen == ConnectionType || screen == Manners) && rd8(block + ScreenStep) == MenuStep)))
        {
            wr8(block + FlowChoice, 0);
            wr16(block + MenuWord8, 0);
            wr16(block + MenuWord10, 0);
            answer = true;
        }
        if (answer)
        {
            ps2_press_buttons(Pointer::Circle, 0.05);
            wait = AnswerGap;
        }
    }
    step(c);
}

namespace
{
struct LobbyTarget
{
    bool set = false;
    u32 address = 0;
    u16 lobbyPort = 0, gamePort = 0; // in network order
    bool keep = false;               // the game server is dialled through the keeper (src/relay_link.h), decided when the lobby is chosen
};

// The guest holds an address with its first number in the first byte, and a port with its high byte first
LobbyTarget MakeTarget(unsigned a, unsigned b, unsigned c, unsigned d, unsigned lobby, unsigned game)
{
    LobbyTarget t;
    const u8 bytes[4] = {static_cast<u8>(a), static_cast<u8>(b), static_cast<u8>(c), static_cast<u8>(d)};
    std::memcpy(&t.address, bytes, 4);
    auto network = [](unsigned port) { return static_cast<u16>(((port & 0xFF) << 8) | (port >> 8)); };
    t.lobbyPort = network(lobby);
    t.gamePort = network(game);
    t.set = true;
    return t;
}

bool ParseTarget(const char* text, LobbyTarget& t)
{
    unsigned a = 0, b = 0, c = 0, d = 0, lobby = 0, game = 8590;
    if (std::sscanf(text, "%u.%u.%u.%u:%u:%u", &a, &b, &c, &d, &lobby, &game) < 5 || a > 255 || b > 255 || c > 255 || d > 255 || lobby == 0 || lobby > 65535 ||
        game > 65535)
    {
        return false;
    }
    t = MakeTarget(a, b, c, d, lobby, game);
    // Every name the game looks up (Sony's DNAS, the KDDI portal, the lobby's own name) is this server's: nothing is asked of any server outside it
    char address[20];
    std::snprintf(address, sizeof address, "%u.%u.%u.%u", a, b, c, d);
    ps2_network_set_name_answer(address);
    return true;
}

LobbyTarget ReadLobbyTarget()
{
    LobbyTarget t;
    const char* text = std::getenv("BH_LOBBY");
    if (text != nullptr && *text != 0 && !ParseTarget(text, t))
    {
        std::fprintf(stderr, "[network] BH_LOBBY=%s is not HOST:LOBBY_PORT[:GAME_PORT] (a dotted address): ignored\n", text);
    }
    return t;
}

LobbyTarget& Target()
{
    static LobbyTarget target = ReadLobbyTarget();
    return target;
}

u16 OnTheWire(unsigned port) { return static_cast<u16>(((port & 0xFF) << 8) | (port >> 8)); }
unsigned OffTheWire(u16 port) { return static_cast<unsigned>(((port & 0xFF) << 8) | (port >> 8)); }

// "Reconnect after a drop": the game's connection to the game server is held by a keeper on this machine, which dials the server again when the line drops.
// Off until it has been played between two computers (the game's own behaviour is the default); the Original gate leaves it alone, as it does all of online play
int g_reconnectRow = -1;
RelayLink::Keeper g_keeper;
// The ports in network order as the guest holds them: File 2's lobby 8200 (0x2008) and game server 8590 (0x218E), File 1's 8300 (0x206C) and 8690 (0x21F2)
constexpr u16 LobbyPortOnTheWire = 0x0820, Lobby1PortOnTheWire = 0x6C20;
constexpr u16 GamePortOnTheWire = 0x8E21, Game1PortOnTheWire = 0xF221;
}

bool LobbyRedirected() { return Target().set; }

std::string LobbyAddressText()
{
    const LobbyTarget& t = Target();
    if (!t.set)
    {
        return "";
    }
    u8 bytes[4];
    std::memcpy(bytes, &t.address, 4);
    const unsigned port = static_cast<unsigned>(((t.lobbyPort & 0xFF) << 8) | (t.lobbyPort >> 8));
    char text[40];
    std::snprintf(text, sizeof text, "%u.%u.%u.%u:%u", bytes[0], bytes[1], bytes[2], bytes[3], port);
    return text;
}

void AddReconnectSetting()
{
    static const char* const Choices[] = {"Off", "On", nullptr};
    g_reconnectRow = ModSettings::AddKept({"Gameplay", nullptr, "Reconnect after a drop", "Network Play: the game dials the host again if the line drops.", Choices, 0});
}

void ClearLobby()
{
    g_keeper.Stop();
    OnlineControl::WillProve(false);
    Target() = LobbyTarget{};
    ps2_network_set_name_answer("");
}

bool UseLobby(const std::string& text)
{
    LobbyTarget t;
    if (!ParseTarget(text.c_str(), t))
    {
        return false;
    }
    g_keeper.Stop();
    t.keep = g_reconnectRow >= 0 && ModSettings::Choice(g_reconnectRow) == 1;
    OnlineControl::WillProve(t.keep);   // (said before the control connection's hello: the relay then takes this game's login only with its secret)
    Target() = t;
    return true;
}

void RedirectLobby(u32& address, u16& port)
{
    const LobbyTarget& t = Target();
    if (!t.set)
    {
        return;
    }
    if (port == LobbyPortOnTheWire || port == Lobby1PortOnTheWire)
    {
        address = t.address;
        port = t.lobbyPort;
    }
    else if (port == GamePortOnTheWire || port == Game1PortOnTheWire)
    {
        address = t.address;
        port = t.gamePort;
        if (!t.keep)
        {
            return;
        }
        // The keeper is dialled in the server's place, and it dials the server (started at the first match, and kept for the next)
        u8 bytes[4];
        std::memcpy(bytes, &t.address, 4);
        char host[20];
        std::snprintf(host, sizeof host, "%u.%u.%u.%u", bytes[0], bytes[1], bytes[2], bytes[3]);
        if (g_keeper.Port() == 0 || g_keeper.Host() != host || g_keeper.RelayPort() != static_cast<int>(OffTheWire(t.gamePort)))
        {
            RelayLink::Options options;
            options.token = [] { return OnlineControl::Token(); };
            options.log = [](const std::string& line) { std::fprintf(stderr, "[network] %s\n", line.c_str()); };
            if (!g_keeper.Start(host, static_cast<int>(OffTheWire(t.gamePort)), options))
            {
                // (the game's login would be refused without the keeper's proof: said, and the game shows its own message)
                std::fprintf(stderr, "[network] the keeper of the game server's connection could not listen: the match cannot be joined\n");
                return;
            }
        }
        const u8 loopback[4] = {127, 0, 0, 1};
        std::memcpy(&address, loopback, 4);
        port = OnTheWire(static_cast<unsigned>(g_keeper.Port()));
    }
}

void BrowserStep(Ps2Cpu* c, void (*original)(Ps2Cpu*))
{
    if (!Target().set)
    {
        original(c);
        return;
    }
    static bool said = false;
    if (!said)
    {
        said = true;
        std::fprintf(stderr, "[network] the KDDI browser answered as a login that succeeded (our lobby is the target)\n");
    }
    c->r[2].sd[0] = 1;
}

namespace
{
// The kinds of cell the page parser stores (netwk's 0x5719F0; the CSV pages' handler 0x57E460 stores them in this order)
enum Cell : u8 { SessionKey = 2, Status = 6, ServerHost = 7, ServerId = 8, ServerNotice = 9, ServerSpare = 10, ServerPlayers = 12, ServerLimit = 13 };

// One of the game's own functions called from a hook with up to three arguments: on a stack of its own below the caller's, the caller's registers kept
void CallGuest(Ps2Cpu* c, void (*function)(Ps2Cpu*), u32 a0, u32 a1, u32 a2)
{
    const Ps2Cpu saved = *c;
    c->r[29].uw[0] -= 4096;
    c->r[4].uw[0] = a0;
    c->r[5].uw[0] = a1;
    c->r[6].uw[0] = a2;
    function(c);
    *c = saved;
}

// A text put in the caller's stack space (below its stack pointer, above what the called function uses) for the game's functions to read
u32 Text(Ps2Cpu* c, const char* text)
{
    const u32 at = c->r[29].uw[0] - 1024;
    u32 n = 0;
    for (; text[n] != 0 && n < 255; n++)
    {
        wr8(at + n, static_cast<u8>(text[n]));
    }
    wr8(at + n, 0);
    return at;
}
}

namespace
{
// This game's session: the key the portal's login page would give it (ten characters, of which the game's login uses the first eight as two numbers of four digits, adding
// its frame's id to each). Every game that logs in has a key of its own, made once; our lobby accepts any
const std::string& ThisSessionKey()
{
    static const std::string session = [] {
        std::random_device random;
        const unsigned a = 1000 + random() % 8000, b = 1000 + random() % 8000;
        // Ten characters, as the portal's page gives them. The game's login makes the session from the first eight (two numbers of four digits: seen, a key of two groups
        // of five made sessions that were the first eight characters, so two games could share one); what the last two are for is not known, "00" is a placeholder
        char key[16];
        std::snprintf(key, sizeof key, "%04u%04u00", a, b);
        return std::string(key);
    }();
    return session;
}
}

void PortalStep(Ps2Cpu* c, const Portal& portal, void (*original)(Ps2Cpu*))
{
    if (!Target().set)
    {
        original(c);
        return;
    }
    // The startsession page's key, and the server list the enterareas page gives: one server, ours (its id is a made-up address and port, as the list's own are)
    char host[64];
    std::snprintf(host, sizeof host, "www01.kddi-mmbb.jp:%u", portal.lobbyPort);
    CallGuest(c, portal.store, SessionKey, 0, Text(c, ThisSessionKey().c_str()));
    CallGuest(c, portal.store, Status, 0, Text(c, "OK"));
    CallGuest(c, portal.store, ServerHost, 0, Text(c, host));
    CallGuest(c, portal.store, ServerPlayers, 0, Text(c, "0"));
    CallGuest(c, portal.store, ServerLimit, 0, Text(c, "999"));
    CallGuest(c, portal.store, ServerId, 0, Text(c, "0ad601082008,OpenOutbreak"));
    CallGuest(c, portal.splitServer, 0, Text(c, "0ad601082008,OpenOutbreak"), 0);
    CallGuest(c, portal.store, ServerNotice, 0, Text(c, "<BODY>OpenOutbreak lobby<END>"));
    CallGuest(c, portal.store, ServerSpare, 0, Text(c, "  "));
    wr8(c->r[28].uw[0] + static_cast<u32>(portal.serverCount), 1);
    static bool said = false;
    if (!said)
    {
        said = true;
        std::fprintf(stderr, "[network] the portal's pages answered with one server, %s (our lobby is the target)\n", host);
    }
    c->r[2].sd[0] = 1;
}

void ChatLineStep(Ps2Cpu* c, u32 blockWord, void (*original)(Ps2Cpu*))
{
    constexpr u32 RingAt = 0xD7640, IndexAt = 3700;
    constexpr u32 Lines = 50;
    const u32 block = rd32(blockWord);
    const u32 index = block != 0 ? rd32(block + RingAt + IndexAt) : ~0u;
    if (index < Lines)
    {
        original(c);
        return;
    }
    static bool said = false;
    if (!said)
    {
        said = true;
        std::fprintf(stderr, "[network] a chat line dropped: the chat ring's index at %08x is %08x, not a line number (containment, see docs/research/online-original.md)\n",
                     block + RingAt + IndexAt, index);
    }
}

void DnasStep(Ps2Cpu* c, void (*original)(Ps2Cpu*))
{
    if (!Target().set)
    {
        original(c);
        return;
    }
    static bool said = false;
    if (!said)
    {
        said = true;
        std::fprintf(stderr, "[network] DNAS answered as passed (our lobby is the target)\n");
    }
    c->r[2].sd[0] = 1;
}
}
