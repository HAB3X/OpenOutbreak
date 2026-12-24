// The OpenOutbreak room directory's server: rooms kept in memory, each joined and left over its members' connections (the directory protocol of
// online_protocol.h). The test and the mock server program (tools/online_mock_server.cpp) run it on the loopback; the launcher's server hosting runs
// the same code on a real port.
#pragma once

#include "online_lan.h"
#include "online_protocol.h"
#include "online_pump.h"
#include "online_rankings.h"
#include "online_socket.h"

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace Online
{
struct ServerOptions
{
    std::string name = "OpenOutbreak server";
    std::string motd;
    // The test verbs (ADMIN PS2JOIN: a PS2 player enters a room, as the server's own lobby would tell it), off on a real server
    bool admin = false;
    // Announce this server on the local network (src/online_lan.h): to the broadcast address, or to `announceTarget` for a test
    // Fastest-clear rankings and the Daily Challenge (null: this server keeps none). Its verifier replays runs; without one runs are kept pending
    std::shared_ptr<Rankings> rankings;
    std::function<uint32_t()> today;   // the day number the Daily Challenge is for (null: the clock's, UTC); a test sets it
    bool announce = false;
    std::string announceTarget = "255.255.255.255";
    int announcePort = LanPort;
    // What a stranger meets: connections at once and from one address, and the time a connection has to say HELLO
    int maxConnections = 64;
    int maxPerAddress = 16;
    int helloMs = 10000;
};

class Server
{
public:
    Server();
    ~Server();
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    // Starts listening (port 0: any free one); false when the port is taken
    bool Start(int port, bool loopbackOnly, const ServerOptions& options);
    int Port() const { return m_pump.Port(); }
    void Stop();
    int RoomCount();

private:
    struct Client
    {
        Pump::Id id = 0;
        std::string name;
        std::string game;
        bool hello = false;
        std::string room;   // the room the client is in
        bool ready = false;
        int vote = -1;      // the scenario this player votes for, -1 none
        std::set<std::string> muted;   // the names whose chat this player does not hear
        // A RESULT whose replay is still coming: the line, and the bytes so far of the count it named
        Message result;
        size_t replayLeft = 0;
        std::string replay;
    };
    struct RoomState
    {
        Room room;
        std::string password;
        std::string hostClient;                // the client that made it
        std::vector<Client*> members;
        bool started = false;
        bool mapLocked = false;                // the host fixed the scenario: votes no longer change it
        std::set<std::string> banned;          // kicked out of this room
    };

    bool Take(Client& client, std::string& unread);
    void Handle(Client& client, const Message& message);
    void TakeResult(Client& client, const Message& message, const std::string& replay);
    void Reply(Client& client, const Message& message);
    void Push(const RoomState& room, const Message& message);
    static void Sync(RoomState& room);
    void PushLobby(const RoomState& room);   // who is ready, the votes and whether the map is locked
    static void TallyVotes(RoomState& room); // the voted scenario into the room's unless the host locked it   // the room's names and player count from its members
    void Leave(Client& client);
    static Message Error(const char* reason);
    static Message Ok();
    RoomState* FindRoom(const std::string& id);

    ServerOptions m_options;
    Pump m_pump;                               // one thread for every connection; what is sent is queued, so nothing waits on a peer
    std::mutex m_mutex;                        // the rooms and the clients' states
    std::map<Pump::Id, std::unique_ptr<Client>> m_clients;
    std::map<std::string, RoomState> m_rooms;
    int m_nextRoom = 1;
    Beacon m_beacon;
};
}
