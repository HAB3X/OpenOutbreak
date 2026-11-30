// The host's network as AVE-TCP's stand-in uses it (avetcp*.cpp): its sockets, its address and router, its DNS servers.
// hostnet_posix.cpp has macOS's and Linux's (BSD sockets, the resolver's configuration; the default route from
// hostnet_mac.cpp's routing table or hostnet_linux.cpp's /proc/net/route), hostnet_win32.cpp Windows' (Winsock, the IP
// Helper's adapters). Addresses and ports are in network order throughout, as the stack keeps them
#pragma once

#include "ps2/recomp.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace Ps2::AveTcp::Net
{
// The host's network: the default route's interface's address, mask and broadcast address, the router, the DNS servers and
// the domain (zeros where there are none)
struct HostNetwork
{
    u32 address = 0;
    u32 mask = 0;
    u32 broadcast = 0;
    u32 router = 0;
    u32 dns[2] = {};
    std::string domain;
};
HostNetwork ReadHost();

// A socket: macOS's and Linux's descriptor or Windows' SOCKET
using Socket = intptr_t;
constexpr Socket NoSocket = -1;

// Why a socket call failed, by what the stack makes of it, and the host's own error code (for its text)
enum class Failure
{
    None,
    WouldBlock, // a non-blocking socket's call that would wait (and a connect under way)
    TimedOut,
    Reset,
    Refused,
    Other,
};
struct Error
{
    Failure kind;
    int code;
};
// The last failed call's error on this thread; the error a socket's SO_ERROR holds (a connect's outcome)
Error LastError();
Error PendingError(Socket s);
std::string ErrorText(const Error& error);

// A non-blocking TCP socket (a write to a closed peer fails, without a signal), or a blocking UDP one; NoSocket when none
Socket OpenTcp();
Socket OpenUdp();
void Close(Socket s);
// The connection reset when closed (no FIN: SO_LINGER of 0), then closed
void Abort(Socket s);
bool Bind(Socket s, u16 port);
// A connect started: false with LastError when it failed at once (a connect under way is true)
bool Connect(Socket s, u32 address, u16 port);
// Whether the socket can be read from (WRITE false) or written to within MILLISECONDS (-1: waits)
bool Ready(Socket s, bool write, int milliseconds);
// Bytes sent or received, 0 for the peer's end (Receive), or -1 with LastError
long Send(Socket s, const void* data, size_t size);
long Receive(Socket s, void* buffer, size_t size, bool peek);
long SendTo(Socket s, const void* data, size_t size, u32 address, u16 port);
// The bytes waiting to be received, and the room to send without waiting
int BytesWaiting(Socket s);
int SendRoom(Socket s);
void ShutdownSend(Socket s);
u16 LocalPort(Socket s);
// A TCP option set: the name for the log, and whether it was
enum class Option
{
    NoDelay,
    KeepAlive,    // on or off
    KeepIdle,     // seconds idle before the first probe
    KeepInterval, // seconds between probes
    KeepCount,    // probes unanswered before the connection is dropped
};
bool SetOption(Socket s, Option option, int value, const char*& name);
// A blocking listener on ADDRESS at any free port (its port in PORT), and a connection it accepts, blocking: the tests' local
// server (runtime/tests/avetcp)
Socket Listen(u32 address, u16& port);
Socket Accept(Socket listener);
// The host's resolver's IPv4 addresses for a name (none when it has none)
std::vector<u32> LookUp(const std::string& host);

// --- the same on every host
inline u16 HostToNet16(u16 value)
{
    const u8 bytes[2] = {static_cast<u8>(value >> 8), static_cast<u8>(value)};
    u16 out;
    memcpy(&out, bytes, 2);
    return out;
}
inline u16 NetToHost16(u16 value) { return HostToNet16(value); }
// An address as text (a.b.c.d)
inline std::string AddressText(u32 address)
{
    u8 b[4];
    memcpy(b, &address, 4);
    char text[16];
    snprintf(text, sizeof(text), "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
    return text;
}
}
