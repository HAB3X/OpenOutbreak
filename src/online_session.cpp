// The Online screens' state apart from drawing (online_session.h)
#include "online_session.h"

#include "online_code.h"

#include "online_client.h"

#include <algorithm>
#include <ctime>
#include <cstdlib>
#include <fstream>

namespace Online
{
namespace
{
std::string g_folder;
std::string g_username;
std::vector<ServerEntry> g_saved;
std::vector<RuleSet> g_ruleSets;
std::mutex g_settings;

std::string File() { return g_folder + "/online.txt"; }

// username=NAME, server=NAME|ADDRESS|PORT|FAVOURITE|LAST_SEEN|LOBBY_PORT|GAME_PORT (the last four optional)
void Save()
{
    std::ofstream out(File());
    out << "username=" << g_username << "\n";
    for (const ServerEntry& server : g_saved)
    {
        out << "server=" << server.name << "|" << server.address << "|" << server.port << "|" << (server.favourite ? 1 : 0) << "|" << server.lastSeen << "|" << server.lobbyPort << "|"
            << server.gamePort << "\n";
    }
    for (const RuleSet& set : g_ruleSets)
    {
        out << "ruleset=" << set.name << "|" << EncodeRules(set.rules) << "\n";
    }
}

bool PlainAddress(const std::string& host)
{
    if (host.empty() || host.size() > 100)
    {
        return false;
    }
    for (const char ch : host)
    {
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '-'))
        {
            return false;
        }
    }
    return host.front() != '.' && host.front() != '-' && host.back() != '.' && host.back() != '-';
}
}

ServerEntry Ps2Server()
{
    ServerEntry server;
    server.name = "obsrv.org (PS2 Outbreak)";
    server.address = "208.72.237.31";
    server.port = 0;
    server.directory = false;
    return server;
}

void UseFolder(const std::string& folder)
{
    std::lock_guard<std::mutex> lock(g_settings);
    g_folder = folder;
    g_username.clear();
    g_saved.clear();
    g_ruleSets.clear();
    std::ifstream in(File());
    std::string line;
    while (std::getline(in, line))
    {
        const size_t equals = line.find('=');
        if (equals == std::string::npos)
        {
            continue;
        }
        const std::string key = line.substr(0, equals), value = line.substr(equals + 1);
        if (key == "username" && CheckName(value).empty())
        {
            g_username = value;
        }
        else if (key == "ruleset")
        {
            const size_t bar = value.rfind('|');
            RuleSet set;
            if (bar != std::string::npos && CheckRuleSetName(value.substr(0, bar)).empty() && ParseRules(value.substr(bar + 1), set.rules))
            {
                set.name = value.substr(0, bar);
                g_ruleSets.push_back(set);
            }
        }
        else if (key == "server")
        {
            const size_t a = value.find('|'), b = value.find('|', a == std::string::npos ? 0 : a + 1);
            if (a == std::string::npos || b == std::string::npos)
            {
                continue;
            }
            ServerEntry server;
            server.name = value.substr(0, a);
            server.address = value.substr(a + 1, b - a - 1);
            server.port = std::atoi(value.c_str() + b + 1);
            const size_t c = value.find('|', b + 1), d = c == std::string::npos ? c : value.find('|', c + 1);
            const size_t e = d == std::string::npos ? d : value.find('|', d + 1), f = e == std::string::npos ? e : value.find('|', e + 1);
            if (c != std::string::npos)
            {
                server.favourite = std::atoi(value.c_str() + c + 1) != 0;
                server.lastSeen = d == std::string::npos ? 0 : std::atoll(value.c_str() + d + 1);
            }
            server.lobbyPort = e == std::string::npos ? 0 : std::atoi(value.c_str() + e + 1);
            server.gamePort = f == std::string::npos ? 0 : std::atoi(value.c_str() + f + 1);
            server.saved = true;
            if (PlainAddress(server.address) && server.port > 0 && server.port < 65536 && !server.name.empty())
            {
                g_saved.push_back(server);
            }
        }
    }
}

const std::string& Username() { return g_username; }

std::string CheckRuleSetName(const std::string& name)
{
    if (name.empty())
    {
        return "A rule set needs a name";
    }
    if (name.size() > 16)
    {
        return "At most 16 letters";
    }
    for (const char ch : name)
    {
        if (ch < 0x20 || ch > 0x7E || ch == '|' || ch == '=')
        {
            return "Letters, digits and ordinary signs only";
        }
    }
    return name.front() == ' ' || name.back() == ' ' ? "No space at either end" : "";
}

std::vector<RuleSet> RuleSets()
{
    std::lock_guard<std::mutex> lock(g_settings);
    return g_ruleSets;
}

bool SaveRuleSet(const std::string& name, const HostRules& rules, std::string& problem)
{
    problem = CheckRuleSetName(name);
    if (!problem.empty())
    {
        return false;
    }
    std::lock_guard<std::mutex> lock(g_settings);
    for (RuleSet& set : g_ruleSets)
    {
        if (set.name == name)
        {
            set.rules = rules;
            Save();
            return true;
        }
    }
    g_ruleSets.push_back({name, rules});
    Save();
    return true;
}

void DeleteRuleSet(const std::string& name)
{
    std::lock_guard<std::mutex> lock(g_settings);
    g_ruleSets.erase(std::remove_if(g_ruleSets.begin(), g_ruleSets.end(), [&](const RuleSet& set) { return set.name == name; }), g_ruleSets.end());
    Save();
}

bool SetUsername(const std::string& name, std::string& problem)
{
    problem = CheckName(name);
    if (!problem.empty())
    {
        return false;
    }
    std::lock_guard<std::mutex> lock(g_settings);
    g_username = name;
    Save();
    return true;
}

std::vector<ServerEntry> Servers()
{
    std::lock_guard<std::mutex> lock(g_settings);
    std::vector<ServerEntry> all = {Ps2Server()};
    std::vector<ServerEntry> mine = g_saved;
    std::stable_sort(mine.begin(), mine.end(), [](const ServerEntry& a, const ServerEntry& b) {
        return a.favourite != b.favourite ? a.favourite : a.lastSeen > b.lastSeen;
    });
    all.insert(all.end(), mine.begin(), mine.end());
    return all;
}

bool ResolveJoinText(const std::string& text, ServerEntry& server, std::string& problem)
{
    std::string host;
    int port = 0;
    if (LooksLikeRoomCode(text))
    {
        if (!ParseRoomCode(text, host, port, problem))
        {
            return false;
        }
    }
    else
    {
        // "host" or "host:port", as AddServer reads it, without saving
        std::string trimmed;
        for (const char ch : text)
        {
            if (ch != ' ')
            {
                trimmed += ch;
            }
        }
        host = trimmed;
        port = DirectoryPort;
        const size_t colon = trimmed.rfind(':');
        if (colon != std::string::npos)
        {
            host = trimmed.substr(0, colon);
            char* end = nullptr;
            const long value = std::strtol(trimmed.c_str() + colon + 1, &end, 10);
            if (*end != '\0' || trimmed.size() == colon + 1 || value < 1 || value > 65535)
            {
                problem = "The port is a number from 1 to 65535";
                return false;
            }
            port = static_cast<int>(value);
        }
        if (!PlainAddress(host))
        {
            problem = host.empty() ? "Type an address or a room code" : "That is not an address or a room code";
            return false;
        }
    }
    server = ServerEntry();
    server.name = host;
    server.address = host;
    server.port = port;
    return true;
}

void NoteVisit(const ServerEntry& visited)
{
    std::lock_guard<std::mutex> lock(g_settings);
    auto it = std::find(g_saved.begin(), g_saved.end(), visited);
    if (it == g_saved.end())
    {
        ServerEntry entry = visited;
        entry.saved = true;
        entry.lan = false;
        g_saved.push_back(entry);
        it = g_saved.end() - 1;
    }
    it->lastSeen = static_cast<long long>(std::time(nullptr));
    // The history keeps twenty: the oldest that is not a favourite goes
    int plain = 0;
    for (const ServerEntry& e : g_saved)
    {
        plain += e.favourite ? 0 : 1;
    }
    while (plain > 20)
    {
        auto oldest = g_saved.end();
        for (auto e = g_saved.begin(); e != g_saved.end(); ++e)
        {
            if (!e->favourite && (oldest == g_saved.end() || e->lastSeen < oldest->lastSeen))
            {
                oldest = e;
            }
        }
        g_saved.erase(oldest);
        plain--;
    }
    Save();
}

void SetFavourite(const ServerEntry& server, bool favourite)
{
    std::lock_guard<std::mutex> lock(g_settings);
    auto it = std::find(g_saved.begin(), g_saved.end(), server);
    if (it != g_saved.end())
    {
        it->favourite = favourite;
        Save();
    }
}

bool AddServer(const std::string& text, ServerEntry& added, std::string& problem)
{
    std::string host = text;
    int port = DirectoryPort;
    const size_t colon = text.rfind(':');
    if (colon != std::string::npos)
    {
        host = text.substr(0, colon);
        char* end = nullptr;
        const long value = std::strtol(text.c_str() + colon + 1, &end, 10);
        if (*end != '\0' || text.size() == colon + 1 || value < 1 || value > 65535)
        {
            problem = "The port is a number from 1 to 65535";
            return false;
        }
        port = static_cast<int>(value);
    }
    if (!PlainAddress(host))
    {
        problem = host.empty() ? "Type the server's address" : "That is not an address";
        return false;
    }
    ServerEntry server;
    server.name = host;
    server.address = host;
    server.port = port;
    server.saved = true;
    std::lock_guard<std::mutex> lock(g_settings);
    if (std::find(g_saved.begin(), g_saved.end(), server) == g_saved.end())
    {
        g_saved.push_back(server);
        Save();
    }
    added = server;
    return true;
}

void RemoveServer(const ServerEntry& server)
{
    std::lock_guard<std::mutex> lock(g_settings);
    g_saved.erase(std::remove(g_saved.begin(), g_saved.end(), server), g_saved.end());
    Save();
}

// --- the browser ---

// One server's rooms asked for, on a thread of its own; the answer goes into its entry unless a newer refresh has replaced the lists
void Browser::Ask(const std::shared_ptr<Shared>& shared, int generation, const ServerEntry& server, Game game, const std::string& username)
{
    std::thread([shared, generation, server, game, username] {
        std::vector<Room> rooms;
        std::string name, motd, error;
        const bool ok = ListRooms(server.address, server.port, game, username, rooms, name, motd, error);
        std::lock_guard<std::mutex> lock(shared->mutex);
        if (shared->generation != generation)
        {
            return;
        }
        for (ServerRooms& list : shared->lists)
        {
            if (list.server == server)
            {
                list.state = ok ? Load::Loaded : Load::Failed;
                list.refreshing = false;
                list.error = error;
                if (ok)
                {
                    list.rooms = rooms;
                    list.serverName = name;
                    list.motd = motd;
                }
            }
        }
        shared->pending--;
    }).detach();
}

void Browser::Refresh(Game game, const std::vector<ServerEntry>& servers, int lanPort)
{
    const std::shared_ptr<Shared> shared = m_shared;
    // Looking at rooms needs no name of the player's: the servers take a guest's
    const std::string username = Username().empty() ? "Guest" : Username();
    int generation;
    {
        std::lock_guard<std::mutex> lock(shared->mutex);
        generation = ++shared->generation;
        const std::vector<ServerRooms> before = shared->lists;   // (a server asked again keeps its last answer on show)
        shared->lists.clear();
        shared->pending = 0;
        shared->listening = lanPort >= 0;
        for (const ServerEntry& server : servers)
        {
            ServerRooms list;
            list.server = server;
            list.state = server.directory ? Load::Waiting : Load::Loaded;
            list.serverName = server.name;
            for (const ServerRooms& earlier : before)
            {
                if (earlier.server == server && earlier.state == Load::Loaded && server.directory)
                {
                    list = earlier;
                    list.refreshing = true;
                }
            }
            shared->lists.push_back(list);
            shared->pending += server.directory ? 1 : 0;
        }
    }
    for (const ServerEntry& server : servers)
    {
        if (server.directory)
        {
            Ask(shared, generation, server, game, username);
        }
    }
    if (lanPort < 0)
    {
        return;
    }
    std::thread([shared, generation, game, username, lanPort] {
        const std::vector<LanServer> heard = Discover(1500, lanPort);
        std::vector<ServerEntry> added;
        {
            std::lock_guard<std::mutex> lock(shared->mutex);
            if (shared->generation != generation)
            {
                return;
            }
            for (const LanServer& found : heard)
            {
                ServerEntry server;
                server.name = found.name;
                server.address = found.address;
                server.port = found.port;
                server.lan = true;
                bool known = false;
                for (const ServerRooms& list : shared->lists)
                {
                    known = known || list.server == server;
                }
                if (known)
                {
                    continue;
                }
                ServerRooms list;
                list.server = server;
                list.serverName = server.name;
                shared->lists.push_back(list);
                shared->pending++;
                added.push_back(server);
            }
            shared->listening = false;
        }
        for (const ServerEntry& server : added)
        {
            Ask(shared, generation, server, game, username);
        }
    }).detach();
}

std::vector<ServerRooms> Browser::Snapshot()
{
    std::lock_guard<std::mutex> lock(m_shared->mutex);
    return m_shared->lists;
}

bool Browser::Busy()
{
    std::lock_guard<std::mutex> lock(m_shared->mutex);
    return m_shared->pending > 0 || m_shared->listening;
}

// --- a room's session ---

RoomSession::~RoomSession() { Stop(); }

void RoomSession::Stop()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stop = true;
    }
    if (m_thread.joinable())
    {
        m_thread.join();
    }
    // Nothing of the room that was left goes on to the next one: what was still to be sent (a START pressed as the connection failed would start the next room the
    // moment it is made) and what was still to be read (a CLOSED would close the next room's screen)
    std::lock_guard<std::mutex> lock(m_mutex);
    m_outgoing.clear();
    m_events.clear();
    m_stop = false;
    m_active = false;
}

void RoomSession::Queue(const Message& message)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_outgoing.push_back(message);
}

void RoomSession::Host(const ServerEntry& server, Game game, const Room& room, const std::string& password)
{
    Stop();
    Message host;
    host.verb = "HOST";
    host.fields = {{"game", GameName(game)},
                   {"name", room.name},
                   {"scenario", std::to_string(room.scenario)},
                   {"max", std::to_string(room.maxPlayers)},
                   {"password", password},
                   {"ruleset", room.ruleSet},
                   {"rules", EncodeRules(room.rules)},
                   {"diff", std::to_string(room.difficulty)},
                   {"inf", room.infinity ? "1" : "0"},
                   {"night", room.nightmare ? "1" : "0"},
                   {"tone", std::to_string(room.tone)},
                   {"mode", std::to_string(room.mode)}};
    m_active = true;
    m_thread = std::thread([this, server, game, host] { Run(server, game, host); });
}

void RoomSession::Join(const ServerEntry& server, Game game, const std::string& roomId, const std::string& password)
{
    Stop();
    Message join;
    join.verb = "JOIN";
    join.fields = {{"id", roomId}, {"password", password}};
    m_active = true;
    m_thread = std::thread([this, server, game, join] { Run(server, game, join); });
}

void RoomSession::SetRules(const HostRules& rules, const std::string& ruleSet)
{
    Message m;
    m.verb = "SETRULES";
    m.fields = {{"rules", EncodeRules(rules)}, {"ruleset", ruleSet}};
    Queue(m);
}

void RoomSession::Say(const std::string& text)
{
    Message m;
    m.verb = "CHAT";
    m.fields = {{"text", text}};
    Queue(m);
}

void RoomSession::Ready(bool on) { Queue({"READY", {{"on", on ? "1" : "0"}}}); }
void RoomSession::Vote(int scenario) { Queue({"VOTE", {{"scenario", std::to_string(scenario)}}}); }
void RoomSession::LockMap(int scenario) { Queue({"LOCKMAP", {{"scenario", std::to_string(scenario)}}}); }
void RoomSession::UnlockMap() { Queue({"LOCKMAP", {{"off", "1"}}}); }
void RoomSession::Kick(const std::string& name) { Queue({"KICK", {{"name", name}}}); }
void RoomSession::Mute(const std::string& name, bool on) { Queue({"MUTE", {{"name", name}, {"on", on ? "1" : "0"}}}); }

void RoomSession::SetRoom(int difficulty, int mode, int infinity, int nightmare, long long seed)
{
    Message m;
    m.verb = "SETROOM";
    auto put = [&](const char* key, long long value) {
        if (value >= 0)
        {
            m.fields.emplace_back(key, std::to_string(value));
        }
    };
    put("diff", difficulty);
    put("mode", mode);
    put("inf", infinity);
    put("night", nightmare);
    put("seed", seed);
    Queue(m);
}

void RoomSession::Start()
{
    Message m;
    m.verb = "START";
    Queue(m);
}

void RoomSession::Leave() { Stop(); }

std::vector<Event> RoomSession::Poll()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<Event> out;
    out.swap(m_events);
    return out;
}

// The worker: connects, makes the first request (host or join), then passes the screen's requests on and the server's pushes back
void RoomSession::Run(ServerEntry server, Game game, Message first)
{
    auto push = [this](const Event& event) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_events.push_back(event);
    };
    // A message from the server as an event (false when it is none)
    auto convert = [&](const Message& m, Event& event) {
        if (m.verb == "ROOM")
        {
            event.kind = Event::Updated;
            return ParseRoom(m, event.room);
        }
        if (m.verb == "CHAT")
        {
            event.kind = Event::Chat;
            event.from = m.Get("from");
            event.text = m.Get("text");
            return true;
        }
        if (m.verb == "START")
        {
            event.kind = Event::Started;
            event.original = m.Get("original") == "1";
            event.room.scenario = m.GetInt("scenario");
            event.room.seed = static_cast<uint32_t>(std::strtoul(m.Get("seed", "0").c_str(), nullptr, 10));
            event.room.difficulty = m.GetInt("diff", 1);
            return ParseRules(m.Get("rules"), event.rules);
        }
        if (m.verb == "CLOSED")
        {
            event.kind = Event::Closed;
            return true;
        }
        if (m.verb == "KICKED")
        {
            event.kind = Event::Kicked;
            return true;
        }
        if (m.verb == "DROPPED")
        {
            event.kind = Event::Dropped;
            event.from = m.Get("name");
            return true;
        }
        if (m.verb == "LOBBY")
        {
            event.kind = Event::Lobby;
            event.locked = m.Get("locked") == "1";
            auto split = [](const std::string& list) {
                std::vector<std::string> parts;
                size_t from = 0;
                while (from <= list.size() && !list.empty())
                {
                    const size_t comma = list.find(',', from);
                    parts.push_back(list.substr(from, comma == std::string::npos ? std::string::npos : comma - from));
                    if (comma == std::string::npos)
                    {
                        break;
                    }
                    from = comma + 1;
                }
                return parts;
            };
            for (const std::string& name : split(m.Get("ready")))
            {
                std::string plain;
                if (UnescapeText(name, plain))
                {
                    event.ready.push_back(plain);
                }
            }
            for (const std::string& vote : split(m.Get("votes")))
            {
                const size_t equals = vote.rfind('=');
                std::string plain;
                if (equals != std::string::npos && UnescapeText(vote.substr(0, equals), plain))
                {
                    event.votes.emplace_back(plain, std::atoi(vote.c_str() + equals + 1));
                }
            }
            return true;
        }
        return false;
    };
    Connection connection;
    std::string serverName, motd, error;
    if (!connection.Open(server.address, server.port, game, Username(), serverName, motd, error))
    {
        Event failed;
        failed.kind = Event::Failed;
        failed.text = error;
        push(failed);
        m_active = false;
        return;
    }
    const bool hosting = first.verb == "HOST";
    Message reply;
    std::vector<Message> pushes;
    if (!connection.Ask(first, reply, pushes))
    {
        Event failed;
        failed.kind = Event::Failed;
        failed.text = "The server did not answer";
        push(failed);
        m_active = false;
        return;
    }
    if (reply.verb != "OK")
    {
        Event failed;
        failed.kind = Event::Failed;
        failed.text = ReasonText(reply.Get("reason"));
        push(failed);
        m_active = false;
        return;
    }
    // The room as the server now has it: the first update it sent (a joiner's) or a list's entry (a host's)
    std::string id = hosting ? reply.Get("id") : first.Get("id");
    Message ask;
    ask.verb = "LIST";
    Room mine;
    bool haveRoom = false;
    for (const Message& m : pushes)
    {
        Event event;
        if (convert(m, event) && event.kind == Event::Updated && event.room.id == id)
        {
            mine = event.room;
            haveRoom = true;
        }
    }
    if (!haveRoom)
    {
        std::vector<Message> rows;
        Message end;
        ask.fields = {{"game", GameName(game)}};
        if (connection.Ask(ask, end, rows))
        {
            for (const Message& row : rows)
            {
                Room room;
                if (ParseRoom(row, room) && room.id == id)
                {
                    mine = room;
                    haveRoom = true;
                }
            }
        }
    }
    Event entered;
    entered.kind = hosting ? Event::Hosted : Event::Joined;
    entered.room = mine;
    push(entered);
    if (!haveRoom)
    {
        Event failed;
        failed.kind = Event::Failed;
        failed.text = "The room's details did not come";
        push(failed);
    }
    while (true)
    {
        std::vector<Message> outgoing;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_stop)
            {
                break;
            }
            outgoing.swap(m_outgoing);
        }
        for (const Message& request : outgoing)
        {
            std::vector<Message> got;
            Message answer;
            const bool answered = connection.Ask(request, answer, got);
            for (const Message& m : got)
            {
                Event event;
                if (convert(m, event))
                {
                    push(event);
                }
            }
            if (!answered)
            {
                Event failed;
                failed.kind = Event::Failed;
                failed.text = "The server did not answer";
                push(failed);
                continue;
            }
            if (answer.verb == "ERR")
            {
                Event failed;
                failed.kind = Event::Failed;
                failed.text = ReasonText(answer.Get("reason"));
                push(failed);
            }
        }
        Message m;
        bool closed = false;
        if (connection.Receive(m, 100, &closed))
        {
            Event event;
            if (convert(m, event))
            {
                push(event);
            }
        }
        else if (closed)
        {
            Event event;
            event.kind = Event::Closed;
            push(event);
            break;
        }
    }
    connection.Close();
    m_active = false;
}
}
