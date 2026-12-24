// The OpenOutbreak room directory's server (online_server.h)
#include "online_server.h"

#include <algorithm>
#include <random>

namespace Online
{
Server::Server() = default;
Server::~Server() { Stop(); }

bool Server::Start(int port, bool loopbackOnly, const ServerOptions& options)
{
    m_options = options;
    PumpLimits limits;
    limits.maxConnections = options.maxConnections;
    limits.maxPerAddress = options.maxPerAddress;
    limits.loginMs = options.helloMs;
    Pump::Handlers handlers;
    handlers.opened = [this](Pump::Id id, const std::string&) {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto client = std::make_unique<Client>();
        client->id = id;
        m_clients[id] = std::move(client);
    };
    handlers.received = [this](Pump::Id id, std::string& unread) {
        std::lock_guard<std::mutex> lock(m_mutex);
        const auto found = m_clients.find(id);
        return found != m_clients.end() && Take(*found->second, unread);
    };
    handlers.closed = [this](Pump::Id id, Pump::End) {
        std::lock_guard<std::mutex> lock(m_mutex);
        const auto found = m_clients.find(id);
        if (found != m_clients.end())
        {
            Leave(*found->second);
            m_clients.erase(found);
        }
    };
    if (!m_pump.Start(port, loopbackOnly, limits, std::move(handlers)))
    {
        return false;
    }
    if (options.announce)
    {
        m_beacon.Start(options.name, m_pump.Port(), options.announceTarget, options.announcePort);
    }
    return true;
}

void Server::Stop()
{
    m_beacon.Stop();
    m_pump.Stop();
}

int Server::RoomCount()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return static_cast<int>(m_rooms.size());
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

void Server::Reply(Client& client, const Message& message) { m_pump.Send(client.id, Encode(message)); }

void Server::Push(const RoomState& room, const Message& message)
{
    for (Client* member : room.members)
    {
        m_pump.Send(member->id, Encode(message));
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

// What a connection sent: whole lines, each a message, and behind a RESULT line the bytes of its replay. False closes the connection
bool Server::Take(Client& client, std::string& unread)
{
    while (true)
    {
        if (client.replayLeft > 0)
        {
            const size_t take = std::min(client.replayLeft, unread.size());
            if (!client.result.verb.empty())
            {
                client.replay.append(unread, 0, take);
            }
            unread.erase(0, take);
            client.replayLeft -= take;
            if (client.replayLeft > 0)
            {
                return true;
            }
            if (!client.result.verb.empty())
            {
                TakeResult(client, client.result, client.replay);
            }
            client.replay.clear();
            client.replay.shrink_to_fit();
        }
        const size_t newline = unread.find('\n');
        if (newline == std::string::npos)
        {
            return unread.size() <= MaxLineBytes;   // no line is longer
        }
        if (newline > MaxLineBytes)
        {
            return false;
        }
        const std::string line = unread.substr(0, newline);
        unread.erase(0, newline + 1);
        Message message;
        if (!Decode(line, message))
        {
            Reply(client, Error("malformed"));
            continue;
        }
        if (message.verb == "RESULT")
        {
            // The line names how many bytes of replay follow it: they are taken as they come, and the result is judged when all are here
            const unsigned long long bytes = std::strtoull(message.Get("replaybytes", "0").c_str(), nullptr, 10);
            if (bytes > MaxReplayBytes)
            {
                Reply(client, Error("replaysize"));
                m_pump.Close(client.id);   // (what follows is a replay this server will not read: the connection cannot be followed any further)
                return true;
            }
            // (a result this server does not take is answered now, and its replay's bytes are passed over)
            const bool taken = client.hello && m_options.rankings != nullptr;
            if (!taken)
            {
                Reply(client, Error(client.hello ? "norankings" : "hello"));
            }
            client.result = taken ? message : Message();
            client.replayLeft = static_cast<size_t>(bytes);
            if (bytes == 0 && taken)
            {
                TakeResult(client, message, "");
            }
            continue;
        }
        Handle(client, message);
    }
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
    if (room->started)
    {
        // A player dropped out of a match: the others are told, and the game turns his character over to the AI
        Message dropped;
        dropped.verb = "DROPPED";
        dropped.fields = {{"name", client.name}};
        Push(*room, dropped);
    }
    client.ready = false;
    client.vote = -1;
    Sync(*room);
    TallyVotes(*room);
    Message update = RoomMessage(room->room);
    Push(*room, update);
    PushLobby(*room);
}

void Server::PushLobby(const RoomState& room)
{
    Message m;
    m.verb = "LOBBY";
    std::string ready, votes;
    for (const Client* member : room.members)
    {
        if (member->ready)
        {
            ready += (ready.empty() ? "" : ",") + EscapeText(member->name);
        }
        if (member->vote >= 0)
        {
            votes += (votes.empty() ? "" : ",") + EscapeText(member->name) + "=" + std::to_string(member->vote);
        }
    }
    m.fields = {{"id", room.room.id}, {"ready", ready}, {"votes", votes}, {"locked", room.mapLocked ? "1" : "0"}};
    Push(room, m);
}

// The scenario with most votes; a tie goes to the host's vote, else the lowest number. With no votes, or after the host locked it, the room keeps its own
void Server::TallyVotes(RoomState& room)
{
    if (room.mapLocked)
    {
        return;
    }
    std::map<int, int> count;
    int hostVote = -1;
    for (const Client* member : room.members)
    {
        if (member->vote >= 0)
        {
            count[member->vote]++;
            if (member->name == room.hostClient)
            {
                hostVote = member->vote;
            }
        }
    }
    int best = -1, bestCount = 0;
    for (const auto& entry : count)
    {
        if (entry.second > bestCount || (entry.second == bestCount && entry.first == hostVote))
        {
            best = entry.first;
            bestCount = entry.second;
        }
    }
    if (best >= 0)
    {
        room.room.scenario = best;
    }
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
        m_pump.Admit(client.id);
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
        else if (room->banned.count(client.name) != 0)
        {
            Reply(client, Error("banned"));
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
    else if (m.verb == "TOP" || m.verb == "DAILY")
    {
        if (!m_options.rankings)
        {
            Reply(client, Error("norankings"));
            return;
        }
        Game game;
        if (!ParseGame(m.Get("game"), game))
        {
            Reply(client, Error("game"));
            return;
        }
        auto list = [](const std::vector<Entry>& entries) {
            std::string text;
            for (const Entry& e : entries)
            {
                text += (text.empty() ? "" : ",") + EscapeText(e.player) + "=" + std::to_string(e.frames);
            }
            return text;
        };
        Message reply = Ok();
        if (m.verb == "TOP")
        {
            reply.fields.emplace_back("top", list(m_options.rankings->Top(game, m.GetInt("scenario", 0), m.GetInt("diff", 1))));
        }
        else
        {
            const Daily daily = DailyFor(m_options.today ? m_options.today() : TodayNumber(), game);
            reply.fields.emplace_back("day", std::to_string(daily.day));
            reply.fields.emplace_back("scenario", std::to_string(daily.scenario));
            reply.fields.emplace_back("diff", std::to_string(daily.difficulty));
            reply.fields.emplace_back("rules", EncodeRules(daily.rules));
            reply.fields.emplace_back("seed", std::to_string(daily.seed));
            reply.fields.emplace_back("top", list(m_options.rankings->DailyTop(daily.day, game)));
        }
        Reply(client, reply);
    }
    else if (m.verb == "LEAVE")
    {
        Leave(client);
        Reply(client, Ok());
    }
    else if (m.verb == "SETRULES" || m.verb == "START" || m.verb == "CHAT" || m.verb == "ADMIN" || m.verb == "READY" || m.verb == "VOTE" || m.verb == "MUTE" ||
             m.verb == "KICK" || m.verb == "LOCKMAP" || m.verb == "SETROOM")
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
            for (Client* member : room->members)
            {
                if (member->muted.count(client.name) == 0)   // a player who muted the sender does not hear him
                {
                    m_pump.Send(member->id, Encode(chat));
                }
            }
            Reply(client, Ok());
        }
        else if (m.verb == "READY" || m.verb == "VOTE" || m.verb == "MUTE")
        {
            if (client.room != room->room.id || room->started)
            {
                Reply(client, Error("noroom"));
                return;
            }
            if (m.verb == "READY")
            {
                client.ready = m.GetInt("on", 1) != 0;
            }
            else if (m.verb == "VOTE")
            {
                const int scenario = m.GetInt("scenario", -1);
                if (scenario < 0 || scenario >= ScenarioCount(room->room.game))
                {
                    Reply(client, Error("scenario"));
                    return;
                }
                client.vote = scenario;
                TallyVotes(*room);
                Push(*room, RoomMessage(room->room));
            }
            else
            {
                const std::string who = m.Get("name");
                if (who.empty() || who == client.name)
                {
                    Reply(client, Error("name"));
                    return;
                }
                if (m.GetInt("on", 1) != 0)
                {
                    client.muted.insert(who);
                }
                else
                {
                    client.muted.erase(who);
                }
            }
            PushLobby(*room);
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
        else if (m.verb == "KICK")
        {
            const std::string who = m.Get("name");
            auto it = std::find_if(room->members.begin(), room->members.end(), [&](const Client* member) { return member->name == who; });
            if (it == room->members.end() || who == client.name || room->started)
            {
                Reply(client, Error("name"));
                return;
            }
            Client* gone = *it;
            Message kicked;
            kicked.verb = "KICKED";
            kicked.fields = {{"id", room->room.id}};
            m_pump.Send(gone->id, Encode(kicked));
            room->banned.insert(who);
            room->members.erase(it);
            gone->room.clear();
            gone->ready = false;
            gone->vote = -1;
            Sync(*room);
            TallyVotes(*room);
            Push(*room, RoomMessage(room->room));
            PushLobby(*room);
            Reply(client, Ok());
        }
        else if (m.verb == "LOCKMAP")
        {
            // The host fixes the scenario (or gives the choice back to the votes)
            if (room->started)
            {
                Reply(client, Error("rules"));
                return;
            }
            if (m.GetInt("off", 0) != 0)
            {
                room->mapLocked = false;
                TallyVotes(*room);
            }
            else
            {
                const int scenario = m.GetInt("scenario", room->room.scenario);
                if (scenario < 0 || scenario >= ScenarioCount(room->room.game))
                {
                    Reply(client, Error("scenario"));
                    return;
                }
                room->room.scenario = scenario;
                room->mapLocked = true;
            }
            Push(*room, RoomMessage(room->room));
            PushLobby(*room);
            Reply(client, Ok());
        }
        else if (m.verb == "SETROOM")
        {
            // The host changes the mode and the difficulty while waiting: everyone sees the room's new card
            Room changed = room->room;
            changed.difficulty = m.GetInt("diff", changed.difficulty);
            changed.mode = m.GetInt("mode", changed.mode);
            changed.infinity = m.GetInt("inf", changed.infinity ? 1 : 0) != 0;
            changed.nightmare = m.GetInt("night", changed.nightmare ? 1 : 0) != 0;
            changed.seed = static_cast<uint32_t>(m.GetInt("seed", static_cast<int>(changed.seed)));
            Message check = RoomMessage(changed);
            Room parsed;
            if (room->started || !ParseRoom(check, parsed))
            {
                Reply(client, Error("rules"));
                return;
            }
            room->room = changed;
            Push(*room, RoomMessage(room->room));
            Reply(client, Ok());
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
            if (room->room.seed == 0)
            {
                // One seed for everyone's game (the random start of the scenario, and what a replay of the run starts from)
                std::random_device device;
                room->room.seed = (static_cast<uint32_t>(device()) & 0x7FFFFFFFu) | 1u;
            }
            Message start;
            start.verb = "START";
            start.fields = {{"id", room->room.id},
                            {"scenario", std::to_string(room->room.scenario)},
                            {"rules", EncodeRules(EffectiveRules(room->room))},
                            {"seed", std::to_string(room->room.seed)},
                            {"diff", std::to_string(room->room.difficulty)},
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

// A clear and its replay. The player is the one logged in here, whatever the message says; the replay must be the one the hash names
void Server::TakeResult(Client& client, const Message& m, const std::string& replay)
{
    Message named = m;
    for (auto& field : named.fields)
    {
        if (field.first == "player")
        {
            field.second = client.name;
        }
    }
    if (named.Find("player") == nullptr)
    {
        named.fields.emplace_back("player", client.name);
    }
    RunResult result;
    if (!ParseResult(named, result))
    {
        Reply(client, Error("result"));
        return;
    }
    const Outcome outcome = m_options.rankings->Submit(result, replay);
    Message reply = outcome.verdict == Verdict::Rejected ? Error("rejected") : Ok();
    reply.fields.emplace_back("verdict", outcome.verdict == Verdict::Verified ? "verified" : outcome.verdict == Verdict::Pending ? "pending" : "rejected");
    reply.fields.emplace_back("why", outcome.reason);
    reply.fields.emplace_back("rank", std::to_string(outcome.rank));
    Reply(client, reply);
}
}
