// The OpenOutbreak room directory's server (online_server.h)
#include "online_server.h"

#include <algorithm>

namespace Online
{
Server::~Server() { Stop(); }

bool Server::Start(int port, bool loopbackOnly, const ServerOptions& options)
{
    m_options = options;
    m_listener = Listen(port, loopbackOnly);
    if (m_listener == NoSocket)
    {
        return false;
    }
    m_port = port;
    m_stop = false;
    m_accept = std::thread([this] { AcceptLoop(); });
    if (options.announce)
    {
        m_beacon.Start(options.name, m_port, options.announceTarget, options.announcePort);
    }
    return true;
}

void Server::Stop()
{
    m_beacon.Stop();
    m_stop = true;
    if (m_accept.joinable())
    {
        m_accept.join();
    }
    {
        std::lock_guard<std::mutex> lock(m_threadsMutex);
        for (std::thread& t : m_threads)
        {
            if (t.joinable())
            {
                t.join();
            }
        }
        m_threads.clear();
    }
    Close(m_listener);
    m_listener = NoSocket;
}

int Server::RoomCount()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return static_cast<int>(m_rooms.size());
}

void Server::AcceptLoop()
{
    while (!m_stop)
    {
        const SocketHandle s = Accept(m_listener, 100);
        if (s == NoSocket)
        {
            continue;
        }
        auto client = std::make_shared<Client>();
        client->socket = s;
        std::lock_guard<std::mutex> lock(m_threadsMutex);
        m_threads.emplace_back([this, client] { Serve(client); });
    }
}

Message Server::Error(const char* reason)
{
    Message m;
    m.verb = "ERR";
    m.fields = {{"reason", reason}};
    return m;
}

Message Server::Ok()
{
    Message m;
    m.verb = "OK";
    return m;
}

void Server::Reply(Client& client, const Message& message) { SendAll(client.socket, Encode(message)); }

void Server::Push(const RoomState& room, const Message& message)
{
    for (Client* member : room.members)
    {
        SendAll(member->socket, Encode(message));
    }
}

void Server::Sync(RoomState& room)
{
    room.room.members.clear();
    for (const Client* member : room.members)
    {
        room.room.members.push_back(member->name);
    }
    room.room.players = static_cast<int>(room.members.size()) + room.room.ps2Players;
}

Server::RoomState* Server::FindRoom(const std::string& id)
{
    const auto found = m_rooms.find(id);
    return found == m_rooms.end() ? nullptr : &found->second;
}

void Server::Serve(std::shared_ptr<Client> client)
{
    std::string buffer;
    while (!m_stop)
    {
        const Wait w = Receive(client->socket, buffer, 100);
        if (w == Wait::Closed)
        {
            break;
        }
        size_t newline;
        while ((newline = buffer.find('\n')) != std::string::npos)
        {
            const std::string line = buffer.substr(0, newline);
            buffer.erase(0, newline + 1);
            Message message;
            if (!Decode(line, message))
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                Reply(*client, Error("malformed"));
                continue;
            }
            std::lock_guard<std::mutex> lock(m_mutex);
            Handle(*client, message);
        }
        if (buffer.size() > 8192)
        {
            break; // no line is this long
        }
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        Leave(*client);
    }
    Close(client->socket);
}

// The client leaves its room: a host's leaving closes it for everyone
void Server::Leave(Client& client)
{
    if (client.room.empty())
    {
        return;
    }
    RoomState* room = FindRoom(client.room);
    client.room.clear();
    if (room == nullptr)
    {
        return;
    }
    auto& members = room->members;
    members.erase(std::remove(members.begin(), members.end(), &client), members.end());
    if (room->hostClient == client.name)
    {
        Message closed;
        closed.verb = "CLOSED";
        closed.fields = {{"id", room->room.id}};
        Push(*room, closed);
        for (Client* member : members)
        {
            member->room.clear();
        }
        m_rooms.erase(room->room.id);
        return;
    }
    Sync(*room);
    Message update = RoomMessage(room->room);
    Push(*room, update);
}

void Server::Handle(Client& client, const Message& m)
{
    if (m.verb == "HELLO")
    {
        if (m.GetInt("version", 0) != ProtocolVersion)
        {
            Reply(client, Error("version"));
            return;
        }
        Game game;
        if (!m.Get("game").empty() && !ParseGame(m.Get("game"), game))
        {
            Reply(client, Error("game"));
            return;
        }
        if (!CheckName(m.Get("name")).empty())
        {
            Reply(client, Error("name"));
            return;
        }
        client.name = m.Get("name");
        client.game = m.Get("game");
        client.hello = true;
        Message server;
        server.verb = "SERVER";
        server.fields = {{"name", m_options.name},
                         {"version", std::to_string(ProtocolVersion)},
                         {"rooms", std::to_string(m_rooms.size())},
                         {"motd", m_options.motd}};
        Reply(client, server);
        return;
    }
    if (m.verb == "PING")
    {
        Message pong;
        pong.verb = "PONG";
        Reply(client, pong);
        return;
    }
    if (!client.hello)
    {
        Reply(client, Error("hello"));
        return;
    }
    if (m.verb == "LIST")
    {
        const std::string only = m.Get("game");
        for (const auto& entry : m_rooms)
        {
            if (only.empty() || only == GameName(entry.second.room.game))
            {
                Reply(client, RoomMessage(entry.second.room));
            }
        }
        Message end;
        end.verb = "END";
        Reply(client, end);
    }
    else if (m.verb == "HOST")
    {
        if (!client.room.empty())
        {
            Reply(client, Error("inroom"));
            return;
        }
        Room room;
        room.id = "r" + std::to_string(m_nextRoom);
        room.name = m.Get("name");
        room.host = client.name;
        room.players = 1;
        room.maxPlayers = m.GetInt("max", 4);
        room.scenario = m.GetInt("scenario", 0);
        room.locked = !m.Get("password").empty();
        room.ruleSet = m.Get("ruleset");
        Game game;
        // The rooms are checked as they will be sent out: a room that could not be listed is not made
        Message probe = RoomMessage(room);
        for (auto& field : probe.fields)
        {
            if (field.first == "game")
            {
                field.second = m.Get("game");
            }
            if (field.first == "rules")
            {
                field.second = m.Get("rules", EncodeRules(OriginalRules()));
            }
            for (const char* key : {"diff", "inf", "night", "tone", "mode"})
            {
                if (field.first == key && m.Find(key) != nullptr)
                {
                    field.second = m.Get(key);
                }
            }
        }
        if (room.name.empty() || !ParseGame(m.Get("game"), game) || !ParseRoom(probe, room))
        {
            Reply(client, Error("room"));
            return;
        }
        m_nextRoom++;
        RoomState state;
        state.room = room;
        state.password = m.Get("password");
        state.hostClient = client.name;
        state.members.push_back(&client);
        Sync(state);
        client.room = room.id;
        m_rooms[room.id] = state;
        Message ok = Ok();
        ok.fields = {{"id", room.id}};
        Reply(client, ok);
    }
    else if (m.verb == "JOIN")
    {
        RoomState* room = FindRoom(m.Get("id"));
        if (!client.room.empty())
        {
            Reply(client, Error("inroom"));
        }
        else if (room == nullptr)
        {
            Reply(client, Error("gone"));
        }
        else if (room->started)
        {
            Reply(client, Error("started"));
        }
        else if (room->room.players >= room->room.maxPlayers)
        {
            Reply(client, Error("full"));
        }
        else if (std::any_of(room->members.begin(), room->members.end(), [&](const Client* member) { return member->name == client.name; }))
        {
            Reply(client, Error("samename"));
        }
        else if (room->room.locked && m.Get("password") != room->password)
        {
            Reply(client, Error("password"));
        }
        else
        {
            room->members.push_back(&client);
            client.room = room->room.id;
            Sync(*room);
            Push(*room, RoomMessage(room->room));
            Reply(client, Ok());
        }
    }
    else if (m.verb == "LEAVE")
    {
        Leave(client);
        Reply(client, Ok());
    }
    else if (m.verb == "SETRULES" || m.verb == "START" || m.verb == "CHAT" || m.verb == "ADMIN")
    {
        RoomState* room = FindRoom(m.verb == "ADMIN" ? m.Get("id") : client.room);
        if (room == nullptr)
        {
            Reply(client, Error("noroom"));
            return;
        }
        const bool host = room->hostClient == client.name && client.room == room->room.id;
        if (m.verb == "CHAT")
        {
            Message chat;
            chat.verb = "CHAT";
            chat.fields = {{"from", client.name}, {"text", m.Get("text")}};
            Push(*room, chat);
            Reply(client, Ok());
        }
        else if (m.verb == "ADMIN")
        {
            if (!m_options.admin || m.Get("what") != "ps2join" || room->room.players >= room->room.maxPlayers)
            {
                Reply(client, Error("admin"));
                return;
            }
            room->room.ps2Players++;
            Sync(*room);
            Push(*room, RoomMessage(room->room));
            Reply(client, Ok());
        }
        else if (!host)
        {
            Reply(client, Error("host"));
        }
        else if (m.verb == "SETRULES")
        {
            HostRules rules;
            if (room->started || !ParseRules(m.Get("rules"), rules))
            {
                Reply(client, Error("rules"));
                return;
            }
            room->room.rules = rules;
            room->room.ruleSet = m.Get("ruleset");
            Push(*room, RoomMessage(room->room));
            Reply(client, Ok());
        }
        else
        {
            // START: every OpenOutbreak player gets the rules the room plays by before the scenario loads
            room->started = true;
            Message start;
            start.verb = "START";
            start.fields = {{"id", room->room.id},
                            {"scenario", std::to_string(room->room.scenario)},
                            {"rules", EncodeRules(EffectiveRules(room->room))},
                            {"original", room->room.ps2Players > 0 ? "1" : "0"}};
            Push(*room, start);
            Reply(client, Ok());
        }
    }
    else
    {
        Reply(client, Error("verb"));
    }
}
}
