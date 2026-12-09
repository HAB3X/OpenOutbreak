// What the Online screens (src/native_online.cpp) work with, apart from drawing: the player's username and saved servers (a file in the settings
// folder), the servers' room lists refreshed in the background, and one room's session (host, join, rules, chat, start). No game memory: the screens
// ask, and poll each frame for what has come in.
#pragma once

#include "online_lan.h"
#include "online_protocol.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace Online
{
// A server the player can play on. A PS2 server has no directory: its rooms are the game's own lobby's
struct ServerEntry
{
    std::string name;
    std::string address;      // the DNS the game's network code is pointed at, and the host of the directory
    int port = DirectoryPort;
    int lobbyPort = 0;        // the port of the game's own lobby on this server, and of its game server: 0, the ones the disc dials (File 2 8200 and 8590, File 1 8300 and 8690)
    int gamePort = 0;
    bool directory = true;    // false: a PS2 server (obsrv.org)
    bool saved = false;       // kept in the settings file (the player's own list), and removable
    bool lan = false;         // found on the local network, not on the list
    bool favourite = false;   // pinned to the top of the browser's list
    long long lastSeen = 0;   // seconds since 1970 of the last time the player played on it (history), 0 never
    bool operator==(const ServerEntry& other) const { return address == other.address && port == other.port; }
};

// The old PS2 Outbreak servers' network (obsrv.org's revived one): the DNS the port always used
ServerEntry Ps2Server();

// --- the settings file: online.txt in the settings folder ---
void UseFolder(const std::string& folder);                    // before anything else; the file is read now
const std::string& Username();                                // "" until the player has set one
// Sets and saves a name; false (with `problem`) when the games' lobbies would not take it
bool SetUsername(const std::string& name, std::string& problem);
std::vector<ServerEntry> Servers();                           // the PS2 server, the favourites, then the saved ones by the last time played (newest first)
// Adds a server by "host" or "host:port" (the name a short form of the address); false with `problem` when the text is no address
bool AddServer(const std::string& text, ServerEntry& added, std::string& problem);
void RemoveServer(const ServerEntry& server);
// What the player typed to join: a room code, "host" or "host:port"; the server it names (not saved) or false with `problem`
bool ResolveJoinText(const std::string& text, ServerEntry& server, std::string& problem);
// The player has played on a server: it goes into the list (named by its address if new) with the time, and the history keeps the last twenty that are not favourites
void NoteVisit(const ServerEntry& server);
void SetFavourite(const ServerEntry& server, bool favourite);

// Named rule sets, the player's own (kept in the same file): the host picks one for a room, and the room's card shows its name
struct RuleSet
{
    std::string name;
    HostRules rules;
};
// A name a rule set can have: 1 to 16 printable characters without | or = ; empty text when it is fine
std::string CheckRuleSetName(const std::string& name);
std::vector<RuleSet> RuleSets();
// Saves the rules under a name (replacing one of the same name); false with `problem` when the name is no good
bool SaveRuleSet(const std::string& name, const HostRules& rules, std::string& problem);
void DeleteRuleSet(const std::string& name);

// --- the browser's room lists ---
enum class Load { Waiting, Loaded, Failed };
struct ServerRooms
{
    ServerEntry server;
    Load state = Load::Waiting;
    bool refreshing = false;  // asked again: the rooms above are the last answer's until the new one comes
    std::string serverName;   // as the server calls itself
    std::string motd;
    std::string error;
    std::vector<Room> rooms;
};
class Browser
{
public:
    // Asks every OpenOutbreak server for its rooms (`game`'s), in the background; a PS2 server is Loaded at once with no rooms. Servers announcing
    // themselves on the local network (on `lanPort`; -1: not listened for) are added to the lists as they are heard
    void Refresh(Game game, const std::vector<ServerEntry>& servers, int lanPort = LanPort);
    // The lists as they stand (a copy, safe to keep for the frame)
    std::vector<ServerRooms> Snapshot();
    bool Busy();   // a server still to answer, or the local network still listened to

private:
    struct Shared
    {
        std::mutex mutex;
        std::vector<ServerRooms> lists;
        int generation = 0;
        int pending = 0;
        bool listening = false;   // the local network is being listened to
    };
    static void Ask(const std::shared_ptr<Shared>& shared, int generation, const ServerEntry& server, Game game, const std::string& username);
    std::shared_ptr<Shared> m_shared = std::make_shared<Shared>();
};

// --- one room's session ---
struct Event
{
    enum Kind
    {
        Hosted,    // the room was made: `room`
        Joined,    // the room was entered: `room`
        Updated,   // the room changed (players, rules): `room`
        Chat,      // `from` said `text`
        Started,   // the host started the scenario: `rules` are what to play by, `original` says a PS2 player made them the original's
        Closed,    // the room was closed (the host left, or the server went away)
        Failed,    // a request was refused: `text` says why
        Lobby,     // the waiting room's marks: `ready` (names), `votes` (name, scenario), `locked` (the host fixed the map)
        Kicked,    // the host removed this player from the room
        Dropped,   // `from` dropped out of a match: the game turns his character over to the AI
    };
    Kind kind;
    Room room;
    std::string from, text;
    HostRules rules;
    bool original = false;
    std::vector<std::string> ready;
    std::vector<std::pair<std::string, int>> votes;
    bool locked = false;
};

class RoomSession
{
public:
    ~RoomSession();
    // Each starts the work in the background and returns at once; what comes of it is an Event
    void Host(const ServerEntry& server, Game game, const Room& room, const std::string& password);
    void Join(const ServerEntry& server, Game game, const std::string& roomId, const std::string& password);
    void SetRules(const HostRules& rules, const std::string& ruleSet);
    void Say(const std::string& text);
    void Start();
    // The waiting room: a ready mark, a vote for the scenario, the host fixing it (or giving it back to the votes), kicking, muting, and the host changing the
    // room's difficulty, mode, Infinity, Nightmare and seed (-1 leaves one as it is)
    void Ready(bool on);
    void Vote(int scenario);
    void LockMap(int scenario);
    void UnlockMap();
    void Kick(const std::string& name);
    void Mute(const std::string& name, bool on);
    void SetRoom(int difficulty, int mode, int infinity, int nightmare, long long seed);
    void Leave();
    // The events since the last call
    std::vector<Event> Poll();
    bool Active() const { return m_active; }

private:
    void Run(ServerEntry server, Game game, Message first);
    void Stop();
    void Queue(const Message& message);

    std::mutex m_mutex;
    std::vector<Event> m_events;
    std::vector<Message> m_outgoing;
    std::thread m_thread;
    bool m_stop = false;
    std::atomic<bool> m_active{false};
};
}
