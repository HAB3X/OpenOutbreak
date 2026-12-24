// What our hooks do to the game's Network Play flow (src/network.cpp), against a made-up guest memory: the console's questions are answered, the screens before the
// connection only when our lobby is the target, an error is never answered, and the portal's pages are stored through the game's own cell function with the cells the
// lobby's login reads. The game's functions are stood in for by ones that record how they were called. No disc.
#include "mod_settings.h"
#include "network.h"

#include "pointer.h"

#include "ps2/recomp.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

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

u8* ps2_mem = nullptr;

// (the guest's hardware registers: nothing here reads or writes any)
u8 ps2_io_read8(u32) { return 0; }
u16 ps2_io_read16(u32) { return 0; }
u32 ps2_io_read32(u32) { return 0; }
u64 ps2_io_read64(u32) { return 0; }
u128 ps2_io_read128(u32) { return u128{}; }
void ps2_io_write8(u32, u8) {}
void ps2_io_write16(u32, u16) {}
void ps2_io_write32(u32, u32) {}
void ps2_io_write64(u32, u64) {}
void ps2_io_write128(u32, u128) {}

// What the runtime would do: a press of the pad, and the answer given for every name looked up
static int g_presses = 0;
static std::string g_nameAnswer = "unset";
extern "C" void ps2_press_buttons(uint32_t buttons, double)
{
    CHECK(buttons == Pointer::Circle);
    g_presses++;
}
extern "C" void ps2_network_set_name_answer(const char* address) { g_nameAnswer = address; }

// The settings stood in for: the one row network.cpp adds ("Reconnect after a drop"), whose choice the test sets
static int g_reconnectChoice = 0;
namespace ModSettings
{
int AddKept(const Row&) { return 0; }
int Choice(int) { return g_reconnectChoice; }
}

// The game's step the hook runs after its answer, and the game's cell functions
static int g_steps = 0;
static void Step(Ps2Cpu*) { g_steps++; }

struct Cell
{
    u32 kind, row;
    std::string text;
};
static std::vector<Cell> g_cells;
static std::vector<std::string> g_split;
static std::string GuestText(u32 at)
{
    std::string text;
    while (ps2_mem[at] != 0)
    {
        text += static_cast<char>(ps2_mem[at++]);
    }
    return text;
}
static void Store(Ps2Cpu* c) { g_cells.push_back({c->r[4].uw[0], c->r[5].uw[0], GuestText(c->r[6].uw[0])}); }
static void Split(Ps2Cpu* c) { g_split.push_back(std::to_string(c->r[4].uw[0]) + ":" + GuestText(c->r[5].uw[0])); }

namespace
{
constexpr u32 Gp = 0x500000, Block = 0x6AE220;

// One frame of the flow with the screen's state set (File 2's layout: the block's address is a word at gp-0x5C0C)
void Frame(const Network::FlowScreen& flow, u32 block, u8 screen, u8 step)
{
    ps2_mem[block] = screen;
    ps2_mem[block + 1] = step;
    Ps2Cpu cpu = {};
    cpu.r[28].uw[0] = Gp;
    Network::FlowStep(&cpu, flow, Step);
}

// Past the gap that keeps two answers apart (20 frames of the game's own: the screen needs time to take a press)
void Wait(const Network::FlowScreen& flow, u32 block)
{
    for (int i = 0; i < 25; i++)
    {
        Frame(flow, block, 9, 0);
    }
}
}

int main()
{
    ps2_mem = static_cast<u8*>(std::calloc(1, 0x800000));
    std::memcpy(ps2_mem + Gp - 0x5C0C, &Block, 4);   // (little endian, as the guest holds it)

    // --- File 2: the NET file's questions are answered with no lobby of ours (the PS2 servers' way too)
    Network::ClearLobby();
    const Network::FlowScreen& f2 = Network::File2Flow;
    ps2_mem[Block + 353] = 20;
    std::memset(ps2_mem + Block + 364, 0, 4);
    ps2_mem[Block + 364] = 5;   // "create the NET file?"
    ps2_mem[Block + 0x29] = 1;  // the cursor on No
    Frame(f2, Block, 2, 0);
    CHECK(g_presses == 1 && ps2_mem[Block + 0x29] == 0 && g_steps == 1);   // Yes, then the circle; the game's own step still ran
    Wait(f2, Block);
    ps2_mem[Block + 364] = 106;   // "format the card?"
    Frame(f2, Block, 2, 0);
    CHECK(g_presses == 2);
    Wait(f2, Block);
    ps2_mem[Block + 353] = 91;
    ps2_mem[Block + 364] = 7;     // "the file is saved by itself" (a notice)
    Frame(f2, Block, 2, 0);
    CHECK(g_presses == 3);
    Wait(f2, Block);
    // An error on the same screen (the card could not be written: message 146 at step 30) is the player's to see, and so is any other screen
    ps2_mem[Block + 353] = 30;
    ps2_mem[Block + 364] = 146;
    Frame(f2, Block, 2, 0);
    CHECK(g_presses == 3);
    Wait(f2, Block);

    // --- The caution, the connection type and the manners are the PS2 servers' own until our lobby is the target
    Frame(f2, Block, 1, 2);
    Frame(f2, Block, 4, 2);
    CHECK(g_presses == 3);
    CHECK(Network::UseLobby("127.0.0.1:18200:18590") && Network::LobbyRedirected() && g_nameAnswer == "127.0.0.1" && Network::LobbyAddressText() == "127.0.0.1:18200");
    Wait(f2, Block);
    Frame(f2, Block, 1, 2);   // the caution, waiting
    CHECK(g_presses == 4);
    Wait(f2, Block);
    Frame(f2, Block, 1, 1);   // the caution still coming up: not answered
    CHECK(g_presses == 4);
    Wait(f2, Block);
    ps2_mem[Block + 8] = 3;   // a menu's cursor that is not on its first row
    Frame(f2, Block, 4, 2);
    CHECK(g_presses == 5 && ps2_mem[Block + 8] == 0);
    Wait(f2, Block);
    Frame(f2, Block, 5, 2);
    CHECK(g_presses == 6);
    Wait(f2, Block);
    Frame(f2, Block, 7, 2);   // the connection screen: nothing to answer
    CHECK(g_presses == 6);

    // --- The PS2 servers' way again: no lobby, the names asked of the DNS, the caution left to the player
    Network::ClearLobby();
    CHECK(!Network::LobbyRedirected() && g_nameAnswer.empty() && Network::LobbyAddressText().empty());
    Wait(f2, Block);
    Frame(f2, Block, 1, 2);
    CHECK(g_presses == 6);

    // --- File 1: its block is fixed and its questions are steps of the screen's own byte
    const Network::FlowScreen& f1 = Network::File1Flow;
    const u32 block1 = f1.fixedBlock;
    Wait(f1, block1);
    Frame(f1, block1, 2, 21);   // create the file
    CHECK(g_presses == 7);
    Wait(f1, block1);
    Frame(f1, block1, 2, 23);   // format the card
    CHECK(g_presses == 8);
    Wait(f1, block1);
    Frame(f1, block1, 2, 22);   // some other step of the screen
    CHECK(g_presses == 8);
    CHECK(Network::UseLobby("10.1.2.3:8300:8690"));
    Wait(f1, block1);
    Frame(f1, block1, 1, 1);    // File 1's caution waits at step 1
    CHECK(g_presses == 9);

    // --- The portal's pages: the cells the lobby's login reads, stored through the game's function
    for (const unsigned port : {8200u, 8300u})
    {
        g_cells.clear();
        g_split.clear();
        const Network::Portal portal{Store, Split, -23460, port};
        Ps2Cpu cpu = {};
        cpu.r[28].uw[0] = Gp;
        cpu.r[29].uw[0] = 0x7F0000;
        ps2_mem[Gp - 23460] = 0;
        Network::PortalStep(&cpu, portal, Step);
        CHECK(cpu.r[2].sd[0] == 1 && ps2_mem[Gp - 23460] == 1 && cpu.r[29].uw[0] == 0x7F0000);   // done at once, one server, the caller's stack as it was
        auto cell = [&](u32 kind) -> const Cell* {
            for (const Cell& c : g_cells)
            {
                if (c.kind == kind)
                {
                    return &c;
                }
            }
            return nullptr;
        };
        CHECK(cell(2) != nullptr && cell(2)->text.size() == 10 && cell(2)->row == 0);                       // the session's key: ten characters
        CHECK(cell(6) != nullptr && cell(6)->text == "OK");                                                 // the page's status
        CHECK(cell(7) != nullptr && cell(7)->text == "www01.kddi-mmbb.jp:" + std::to_string(port));         // the lobby's host and the port the disc dials
        CHECK(cell(8) != nullptr && cell(8)->text == "0ad601082008,OpenOutbreak" && g_split.size() == 1 && g_split[0] == "0:0ad601082008,OpenOutbreak");
        CHECK(cell(9) != nullptr && cell(10) != nullptr && cell(12) != nullptr && cell(13) != nullptr);
    }

    // With no lobby of ours the portal's step is the game's own
    Network::ClearLobby();
    g_steps = 0;
    Ps2Cpu cpu = {};
    cpu.r[28].uw[0] = Gp;
    Network::PortalStep(&cpu, Network::Portal{Store, Split, -23460, 8200}, Step);
    CHECK(g_steps == 1 && g_cells.size() == 8);   // (the second run's eight cells, nothing new)

    // The game server's connection. The game dials port 8590 (as the guest holds it, the high byte first); with a lobby of ours it is sent to that lobby's game
    // server. With "Reconnect after a drop" on (read when the lobby is chosen) it is sent to the keeper on this machine instead, which dials the game server
    {
        Network::AddReconnectSetting();
        auto dialled = [](u32& address, unsigned& port) {
            u16 wire = 0x8E21;   // 8590
            address = 0;
            Network::RedirectLobby(address, wire);
            port = static_cast<unsigned>(((wire & 0xFF) << 8) | (wire >> 8));
        };
        const u8 server[4] = {10, 1, 2, 3}, loopback[4] = {127, 0, 0, 1};
        u32 address = 0;
        unsigned port = 0;
        g_reconnectChoice = 0;
        CHECK(Network::UseLobby("10.1.2.3:18200:18590"));
        dialled(address, port);
        CHECK(std::memcmp(&address, server, 4) == 0 && port == 18590);
        g_reconnectChoice = 1;
        dialled(address, port);
        CHECK(std::memcmp(&address, server, 4) == 0 && port == 18590);   // (changed after the lobby was chosen: this lobby's matches stay as they began)
        CHECK(Network::UseLobby("10.1.2.3:18200:18590"));
        dialled(address, port);
        CHECK(std::memcmp(&address, loopback, 4) == 0 && port != 18590 && port != 0);
        const unsigned keeper = port;
        dialled(address, port);
        CHECK(port == keeper);                                            // the next match dials the same keeper
        Network::ClearLobby();
        dialled(address, port);
        CHECK(address == 0 && port == 8590);                              // a PS2 server: the game's own dial, untouched
        g_reconnectChoice = 0;
    }

    std::free(ps2_mem);
    std::printf(g_failures == 0 ? "network_flow_test: ok\n" : "network_flow_test: FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
