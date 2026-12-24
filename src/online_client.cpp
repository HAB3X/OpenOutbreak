// A connection to an OpenOutbreak server's room directory (online_client.h)
#include "online_client.h"

#include <chrono>

namespace Online
{
bool Connection::Open(const std::string& host, int port, Game game, const std::string& username, std::string& server, std::string& motd,
                      std::string& error)
{
    Close();
    m_socket = Connect(host, port, 2500, error);
    if (m_socket == NoSocket)
    {
        return false;
    }
    Message hello;
    hello.verb = "HELLO";
    hello.fields = {{"version", std::to_string(ProtocolVersion)}, {"game", GameName(game)}, {"name", username}};
    Message reply;
    std::vector<Message> pushes;
    if (!Ask(hello, reply, pushes))
    {
        error = "The server at " + host + " does not answer like an OpenOutbreak server";
        Close();
        return false;
    }
    if (reply.verb != "SERVER")
    {
        error = ReasonText(reply.Get("reason"));
        Close();
        return false;
    }
    server = reply.Get("name");
    motd = reply.Get("motd");
    return true;
}

void Connection::Close()
{
    ::Online::Close(m_socket);
    m_socket = NoSocket;
    m_buffer.clear();
}

bool Connection::Send(const Message& message) { return m_socket != NoSocket && SendAll(m_socket, Encode(message)); }

bool Connection::Receive(Message& message, int milliseconds, bool* closed)
{
    if (closed != nullptr)
    {
        *closed = false;
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (m_socket != NoSocket)
    {
        const size_t newline = m_buffer.find('\n');
        if (newline != std::string::npos)
        {
            const std::string line = m_buffer.substr(0, newline);
            m_buffer.erase(0, newline + 1);
            if (Decode(line, message))
            {
                return true;
            }
            continue; // a malformed line is skipped
        }
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        if (left <= 0)
        {
            return false;
        }
        if (Online::Receive(m_socket, m_buffer, static_cast<int>(left)) == Wait::Closed || m_buffer.size() > MaxLineBytes + 4096)
        {
            // (the server went, or sent a line longer than any message: the connection is given up)
            if (closed != nullptr)
            {
                *closed = true;
            }
            Close();
            return false;
        }
    }
    if (closed != nullptr)
    {
        *closed = true;
    }
    return false;
}

bool Connection::Ask(const Message& request, Message& reply, std::vector<Message>& pushes, int milliseconds)
{
    if (!Send(request))
    {
        return false;
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (true)
    {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        Message m;
        if (left <= 0 || !Receive(m, static_cast<int>(left)))
        {
            return false;
        }
        // The replies: OK, ERR, SERVER, PONG, END (a list's end); anything else is the server telling the room something
        if (m.verb == "OK" || m.verb == "ERR" || m.verb == "SERVER" || m.verb == "PONG" || m.verb == "END")
        {
            reply = m;
            return true;
        }
        pushes.push_back(m);
    }
}

bool Connection::SubmitResult(RunResult result, const std::string& replay, Message& reply, int milliseconds)
{
    if (replay.size() > MaxReplayBytes || m_socket == NoSocket)
    {
        return false;
    }
    result.replayBytes = static_cast<uint32_t>(replay.size());
    if (!SendAll(m_socket, Encode(ResultMessage(result)) + replay))
    {
        return false;
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (true)
    {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        Message m;
        if (left <= 0 || !Receive(m, static_cast<int>(left)))
        {
            return false;
        }
        if (m.verb == "OK" || m.verb == "ERR")
        {
            reply = m;
            return true;
        }
    }
}

bool ListRooms(const std::string& host, int port, Game game, const std::string& username, std::vector<Room>& rooms, std::string& serverName,
               std::string& motd, std::string& error)
{
    Connection connection;
    if (!connection.Open(host, port, game, username, serverName, motd, error))
    {
        return false;
    }
    Message list;
    list.verb = "LIST";
    list.fields = {{"game", GameName(game)}};
    Message reply;
    std::vector<Message> rows;
    if (!connection.Ask(list, reply, rows) || reply.verb != "END")
    {
        error = "The room list did not come";
        return false;
    }
    rooms.clear();
    for (const Message& row : rows)
    {
        Room room;
        if (ParseRoom(row, room))
        {
            rooms.push_back(room);
        }
        else
        {
            error = "A room the server listed was not understood and is left out";
        }
    }
    return true;
}

std::string ReasonText(const std::string& reason)
{
    if (reason == "version") return "The server is another version of OpenOutbreak";
    if (reason == "name") return "The server does not take that name";
    if (reason == "full") return "The room is full";
    if (reason == "gone") return "The room is gone";
    if (reason == "started") return "The scenario has started";
    if (reason == "password") return "The password is wrong";
    if (reason == "inroom") return "Already in a room";
    if (reason == "samename") return "A player with your name is already in the room";
    if (reason == "host") return "Only the host can do that";
    if (reason == "rules") return "The rules were not accepted";
    if (reason == "room") return "The room's settings were not accepted";
    return "The server said no (" + reason + ")";
}
}
