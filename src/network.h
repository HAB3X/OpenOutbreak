// Online play on the Mac (src/network.cpp): the revived servers' DNS, and the network configuration as the Mac's
#pragma once

#include "ps2/recomp.h"

#include <string>

namespace Network
{
// The DNS server obsrv.org publishes for the Japanese discs (its DNS answers the names the game looks up with its own servers)
constexpr const char* ObsrvDns = "208.72.237.31";
// Capcom's IOP network modules stood in (src/usbsrch.cpp...): their RPC servers
void RegisterLoadHigh();
void RegisterUsbSearcher();
void RegisterAveWrapper();

// Network Play's connection setup screen (netwk's step, File 2's 0x5BFD40, File 1's 0x5C88C0), where its two state words
// are (offsets from gp: the screen's work area's address, the step's state)
struct SetupScreen
{
    s32 work;
    s32 step;
};
constexpr SetupScreen File2Setup{-0x5C20, -0x5C14};
constexpr SetupScreen File1Setup{-0x5A4C, -0x5A40};
// The step run (`step`, its recompiled body), the configuration list skipped (src/network.cpp)
void SetupStep(Ps2Cpu* c, const SetupScreen& screen, void (*step)(Ps2Cpu*));

// Network Play's flow (netwk's function that runs the screens one after another: File 2 0x5C99F0, File 1 0x596D90): a state block whose byte 0 is the screen
// (1 the caution, 2 the NET file, 4 the connection type, 5 the manners) and byte 1 its step. The block's address is a word at an offset from gp (File 2) or fixed (File 1)
struct FlowScreen
{
    s32 blockWord;                   // the offset from gp of the word that holds the block's address, or 0
    u32 fixedBlock;                  // the block's address when no word holds it
    u8 cautionStep;                  // the step the caution waits for the player at (the connection type and the manners wait at step 2 in both)
    bool (*consoleQuestion)(u32 block);   // the NET file screen is asking to create the file or format the card, or noting that the file saves itself: answered Yes
    u32 nullText;                         // the C library's "(null)" (what a text of no address is printed as), in the executable's data
};
bool File2ConsoleQuestion(u32 block);
bool File1ConsoleQuestion(u32 block);
constexpr FlowScreen File2Flow{-0x5C0C, 0, 2, File2ConsoleQuestion, 0x2203E8};
constexpr FlowScreen File1Flow{0, 0x68C5F0, 1, File1ConsoleQuestion, 0x2197E8};
// The console's questions answered for the player (item 202): the NET file's "create it?", the memory card's "format it?" and the notice that the file is saved
// by itself are always answered (Yes, then confirm). With our own lobby as the target a text of no address prints as nothing instead of "(null)" (the Rule screen's
// "Scenario played" row and the room list put the scenario's name after a text the game has none of for a scenario the card has no data for). With our own lobby as the target the screens before the connection are answered too: the caution, the
// connection type ("Network connection") and the manners ("Next"), as a player of an OpenOutbreak server needs none of them; the PS2 servers keep those screens
void FlowStep(Ps2Cpu* c, const FlowScreen& flow, void (*step)(Ps2Cpu*));

// The KDDI browser's two steps (netwk's 0x58BA80 and 0x5CA6C0 in File 2). While our own lobby is the target there is no portal to log into, so both end at once as a
// login that succeeded. The second step first leaves in the game's page tables what the portal's pages would have: the way the page parser leaves them, by calling the
// game's own function that stores a cell (its kind, its row and its text), so the lobby's login reads them as it reads the portal's
struct Portal
{
    void (*store)(Ps2Cpu*);     // netwk's 0x5719F0 in File 2: a cell of a page's data: a0 the kind, a1 the row, a2 the text
    void (*splitServer)(Ps2Cpu*); // 0x57E2F0: a0 the row, a1 the text "ID,NAME" taken apart into the row's id and name
    s32 serverCount;            // the offset from gp of the byte that holds how many servers the page listed
    unsigned lobbyPort;         // the lobby port the disc dials (8200, 8300)
};
void BrowserStep(Ps2Cpu* c, void (*original)(Ps2Cpu*));
void PortalStep(Ps2Cpu* c, const Portal& portal, void (*original)(Ps2Cpu*));

// File 1's chat log (netwk's 0x5A81D0 appends a line to a ring of fifty: its place is the network work area's address, a word at 0x3065F4 (`blockWord`), plus 0xD7640, and the
// ring's index is a word 3700 bytes in). While File 1 waits in the scenario's first scene (the J's Bar a NEW GAME makes) that index is not a number from 0 to 49: the
// address holds other data (seen in a run: compressed data in the lobby's menus, the same in the bar), and the line would be written through whatever it says (a bus error). CONTAINMENT,
// not the cure: such a line is dropped and said so in the log, once. Why the game's own path has a ring there, and what real servers send a File 1 player who waits in the scene,
// are not known (docs/research/online-original.md)
void ChatLineStep(Ps2Cpu* c, u32 blockWord, void (*original)(Ps2Cpu*));

// Our own lobby (src/lobby_server.h) in place of the original network: chosen when an OpenOutbreak server is chosen in our browser (UseLobby), or for testing on this machine
// by the environment's BH_LOBBY=HOST:LOBBY_PORT[:GAME_PORT] (for example 127.0.0.1:18200). It points the game's connections to the lobby's port 8200 (and the game server's
// 8590) at it. While one is set the DNAS step is answered as passed, since nothing of ours stands behind Sony's DNAS, and every name looked up is the server's. With none the
// game's own path is untouched
bool LobbyRedirected();
// The address of the lobby the game is pointed at as "HOST:PORT" for a friend to join ("" when the game is on the original network)
std::string LobbyAddressText();
// The same, chosen while the game runs (an OpenOutbreak server picked in our browser): "HOST:LOBBY_PORT[:GAME_PORT]" as BH_LOBBY has it; false when the text is not that
bool UseLobby(const std::string& text);
// The game's own network path again (a PS2 server was chosen): no lobby of ours, every name asked of the DNS, the KDDI portal and DNAS as the game has them
void ClearLobby();
// The eight digits our lobby knows this game by (the session its portal answer gave it: see PortalStep): the game's control connection says them (src/online_control.h)
std::string SessionText();
// A connection about to be opened (the address as the guest holds it, the port in network order): redirected when it is the lobby's or the game server's
void RedirectLobby(u32& address, u16& port);
// netwk's DNAS state machine (File 2's 0x591670, File 1's 0x593740): 1 is "authenticated", 0 "still going", -1 "failed"
void DnasStep(Ps2Cpu* c, void (*original)(Ps2Cpu*));
}
