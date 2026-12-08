// The lobby's and game server's messages in the log (src/lobbytrace.cpp), so a run's log shows what was said
#pragma once

#include "lobby_wire.h"

#include "ps2/recomp.h"

namespace LobbyTrace
{
// Who is told of each whole message the game sends (`sent`) or gets, with its payload (src/online_room.cpp keeps what the screens drawn on the game's own show)
using Listener = void (*)(bool sent, const Lobby::Frame& frame);
void SetListener(Listener listener);

// A connection opened (its handle, the remote port in network order), its data sent or received, and closed
void Opened(s32 handle, u16 remotePort);
void Sent(s32 handle, const u8* data, u32 size);
void Received(s32 handle, const u8* data, u32 size);
void Closed(s32 handle);
}
