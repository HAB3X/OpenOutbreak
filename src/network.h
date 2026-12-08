// Online play on the Mac (src/network.cpp): the revived servers' DNS, and the network configuration as the Mac's
#pragma once

#include "ps2/recomp.h"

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

// Our own lobby (src/lobby_server.h) in place of the original network, for testing on this machine: the environment's BH_LOBBY=HOST:LOBBY_PORT[:GAME_PORT]
// (for example 127.0.0.1:18200) points the game's connections to the lobby's port 8200 (and the game server's 8590) at it. While it is set the DNAS step
// is answered as passed, since nothing of ours stands behind Sony's DNAS. Unset, the game's own path is untouched
bool LobbyRedirected();
// A connection about to be opened (the address as the guest holds it, the port in network order): redirected when it is the lobby's or the game server's
void RedirectLobby(u32& address, u16& port);
// netwk's DNAS state machine (File 2's 0x591670, File 1's 0x593740): 1 is "authenticated", 0 "still going", -1 "failed"
void DnasStep(Ps2Cpu* c, void (*original)(Ps2Cpu*));
}
