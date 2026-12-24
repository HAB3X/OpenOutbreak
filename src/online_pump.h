// Many connections served by one thread: what the lobby (src/lobby_server.h), the game server's relay (src/game_relay.h) and the room directory (src/online_server.h)
// listen with. Every server here runs inside the host's game, on ports the internet can reach, so nothing a stranger does may cost the game a thread, a file handle it
// needs or a wait:
// - one thread for all connections (none is made per connection), and it never waits on a peer: sockets do not block, and what is sent is queued and goes when
//   the peer takes it;
// - a limit on connections, on connections from one address, and on how long a connection may take to log in;
// - a peer that stops reading is dropped (too much queued for it, or nothing taken for too long), as is one that goes silent when `idleMs` is set;
// - Stop() returns within moments whatever the peers do.
#pragma once

#include "online_socket.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace Online
{
struct PumpLimits
{
    int maxConnections = 32;           // one more is closed as it arrives
    int maxPerAddress = 8;
    int loginMs = 10000;               // a connection not admitted (Pump::Admit) in this time is closed
    int idleMs = 0;                    // an admitted connection that says nothing for this long is closed (0: it may stay silent)
    size_t maxQueued = 256 * 1024;     // bytes waiting to be sent to one connection; more, and it is too slow to keep
    int stallMs = 10000;               // bytes waiting and none taken for this long: the peer has stopped reading
    size_t maxUnread = 128 * 1024;     // bytes received that the server has not made a message of; more is no message of ours
};

class Pump
{
public:
    using Id = int;   // a connection's number, from 1, never used twice
    // Why a connection ended, for the server's log
    enum class End { Peer, Server, LoginTime, Silent, Slow, Stopped };
    // All called on the pump's own thread, one at a time, with no lock of the pump's held (so each may call Send, Admit and Close)
    struct Handlers
    {
        std::function<void(Id, const std::string& address)> opened;
        // Bytes came: the server takes every whole message off the front of `unread` and leaves the rest. False closes the connection
        std::function<bool(Id, std::string& unread)> received;
        std::function<void(Id, End)> closed;
        std::function<void()> tick;   // about ten times a second
    };

    Pump();
    ~Pump();
    Pump(const Pump&) = delete;
    Pump& operator=(const Pump&) = delete;

    // Starts listening (port 0: any free one); false when the port is taken or the thread cannot be made
    bool Start(int port, bool loopbackOnly, const PumpLimits& limits, Handlers handlers);
    // Every connection is closed (each is told to `closed`) and the thread ends. Not to be called from a handler
    void Stop();
    int Port() const { return m_port; }
    bool Running() const { return m_running; }

    // From any thread. Queues bytes for a connection (nothing is sent in the call); false when it is gone or was too slow to keep
    bool Send(Id id, const std::string& data);
    void Admit(Id id);
    // What is queued is sent (for a second at most), then the connection is closed
    void Close(Id id);
    // Connections from this address are closed as they arrive for `milliseconds` (an address that keeps failing a login)
    void Refuse(const std::string& address, int milliseconds);
    int Connections();

private:
    struct Link;
    void Run();
    void TakeNew(int64_t now);
    void Drop(const std::shared_ptr<Link>& link, End why);

    PumpLimits m_limits;
    Handlers m_handlers;
    SocketHandle m_listener = NoSocket;
    int m_port = 0;
    std::atomic<bool> m_running{false};
    std::thread m_thread;
    std::mutex m_lock;                               // the links' queues and marks, and the refused addresses: never held across a send or a handler
    std::map<Id, std::shared_ptr<Link>> m_links;
    std::map<std::string, int64_t> m_refusedUntil;
    Id m_nextId = 1;
};

const char* EndText(Pump::End why);
}
