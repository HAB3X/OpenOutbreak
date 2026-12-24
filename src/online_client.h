// A connection to an OpenOutbreak server's room directory (online_protocol.h): one line out, replies and pushes in. Blocking, with a time limit on every
// wait; the screens run it on a worker thread (src/native_online.cpp).
#pragma once

#include "online_protocol.h"
#include "online_socket.h"

#include <string>
#include <utility>
#include <vector>

namespace Online
{
class Connection
{
public:
    Connection() = default;
    ~Connection() { Close(); }
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    Connection(Connection&& other) noexcept : m_socket(other.m_socket), m_buffer(std::move(other.m_buffer))
    {
        other.m_socket = NoSocket;
    }
    Connection& operator=(Connection&& other) noexcept
    {
        if (this != &other)
        {
            Close();
            m_socket = other.m_socket;
            m_buffer = std::move(other.m_buffer);
            other.m_socket = NoSocket;
        }
        return *this;
    }
    // Connects and says HELLO; on failure `error` says why (in words for the screen)
    bool Open(const std::string& host, int port, Game game, const std::string& username, std::string& server, std::string& motd, std::string& error);
    void Close();
    bool IsOpen() const { return m_socket != NoSocket; }
    bool Send(const Message& message);
    // The next message from the server (a reply or a push), false after `milliseconds` without one or when the connection ends (`closed` set)
    bool Receive(Message& message, int milliseconds, bool* closed = nullptr);
    // Sends a request and waits for its reply (an OK, an ERR, or the verb `until`); messages that arrive first are kept in `pushes`
    bool Ask(const Message& request, Message& reply, std::vector<Message>& pushes, int milliseconds = 3000);
    // Hands in a clear for the rankings: the RESULT line (which says how long the replay is), then the replay's bytes as they are. False when the replay is over
    // MaxReplayBytes or the server does not answer; `reply` is its verdict
    bool SubmitResult(RunResult result, const std::string& replay, Message& reply, int milliseconds = 10000);

private:
    SocketHandle m_socket = NoSocket;
    std::string m_buffer;
};

// The rooms of one server, from a fresh connection (the screens' Refresh); `error` is set when it fails
bool ListRooms(const std::string& host, int port, Game game, const std::string& username, std::vector<Room>& rooms, std::string& serverName,
               std::string& motd, std::string& error);

// What a refused request says, in words for the screen
std::string ReasonText(const std::string& reason);
}
