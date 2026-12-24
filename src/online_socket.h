// Plain TCP sockets for the room directory (macOS, Linux, Windows): blocking, with a time limit on every wait. The runtime has its own for the
// game's guest network (ps2-native-runtime's hostnet), which is internal to it and non-blocking; the directory needs the simple kind.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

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
// Bytes sent; false when the peer is gone, or takes none of them for `SendTimeoutMs` (a peer that has stopped reading)
constexpr int SendTimeoutMs = 5000;
bool SendAll(SocketHandle socket, const std::string& data);
enum class Wait { Data, Timeout, Closed };
// Waits up to `milliseconds` for bytes and takes what is there (at most `max`) into `out`
Wait Receive(SocketHandle socket, std::string& out, int milliseconds, size_t max = 4096);

// --- many connections on one thread (src/online_pump.h): nothing here waits ---
// The next connection waiting on a listener, NoSocket when there is none (or none can be taken); its sockets never wait. `address` is the peer's dotted address
SocketHandle AcceptNow(SocketHandle listener, std::string& address);
void SetNonBlocking(SocketHandle socket);
// The peer's dotted address ("" when it cannot be told)
std::string PeerAddress(SocketHandle socket);
// What could be sent or taken now. Some: the count is in `count`; None: nothing now (try when the socket is ready again); Gone: the peer is gone
enum class Now { Some, None, Gone };
Now SendSome(SocketHandle socket, const char* data, size_t size, size_t& count);
Now ReceiveSome(SocketHandle socket, std::string& out, size_t max, size_t& count);
// Waits up to `milliseconds` for any of the sockets: `read` and `write` say what is waited for, `readable`, `writable` and `gone` what was found
struct PollItem
{
    SocketHandle socket = NoSocket;
    bool read = false, write = false;
    bool readable = false, writable = false, gone = false;
};
void PollMany(std::vector<PollItem>& items, int milliseconds);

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
