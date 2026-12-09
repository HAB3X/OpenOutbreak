// Plain TCP sockets for the room directory (macOS, Linux, Windows): blocking, with a time limit on every wait. The runtime has its own for the
// game's guest network (ps2-native-runtime's hostnet), which is internal to it and non-blocking; the directory needs the simple kind.
#pragma once

#include <cstdint>
#include <string>

namespace Online
{
using SocketHandle = intptr_t;
constexpr SocketHandle NoSocket = -1;

// A listening socket on a port (0: any free one, said back through `port`), on the loopback only or on every address
SocketHandle Listen(int& port, bool loopbackOnly);
// The next connection, or NoSocket after `milliseconds` without one
SocketHandle Accept(SocketHandle listener, int milliseconds);
// A connection to a host (a dotted address or a name), NoSocket with `error` set when it fails or takes longer than `milliseconds`
SocketHandle Connect(const std::string& host, int port, int milliseconds, std::string& error);
// The dotted IPv4 address of a host name or address ("" with `error` when it cannot be found)
std::string ResolveAddress(const std::string& host, std::string& error);
void Close(SocketHandle socket);
// Bytes sent; false when the peer is gone
bool SendAll(SocketHandle socket, const std::string& data);
enum class Wait { Data, Timeout, Closed };
// Waits up to `milliseconds` for bytes and takes what is there (at most `max`) into `out`
Wait Receive(SocketHandle socket, std::string& out, int milliseconds, size_t max = 4096);

// --- UDP, for the games found on the local network ---
// A UDP socket bound to a port (0: any free one, said back through `port`); `shared` lets several programs on this machine hear the same broadcasts
SocketHandle ListenUdp(int& port, bool loopbackOnly, bool shared);
// A datagram to a dotted address and port; `broadcast` allows the broadcast address
bool SendUdp(const std::string& address, int port, const std::string& data, bool broadcast);
// Waits up to `milliseconds` for a datagram: its text into `out` and the sender's dotted address into `from` (and its port into `fromPort`)
Wait ReceiveUdp(SocketHandle socket, std::string& out, std::string& from, int milliseconds, int* fromPort = nullptr);
// The address this computer has on the network a packet to the internet would leave by ("" with no network); nothing is sent
std::string OwnAddress();
// A datagram sent from an open UDP socket (so an answer comes back to it), and the same to a dotted address
bool SendUdpFrom(SocketHandle socket, const std::string& address, int port, const std::string& data);
}
