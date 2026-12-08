// A lobby server of our own for the games' own network screens (Area Select, the area's page, the Room List, the Rule screen, the waiting room, chat,
// member data). The discs' network code logs into it as it would into any server of the original network, so the original screens show our rooms.
// Written from the command list (lobby_wire.h) and what the games' screens ask for; one thread a client and one lock around the state.
//
// What it keeps: areas, each with six rooms, each with slots (the games' name for a game being made: a title, a scenario, rules, a password, up to
// four players). Everything the screens ask about a slot is answered from here, and what changes is told to the others who look at that slot, room
// or area, as the original servers told them.
#pragma once

#include "lobby_wire.h"

#include <memory>
#include <string>
#include <vector>

namespace Lobby
{
struct Settings
{
    std::string motd;                   // the message of the day (the games' own markup, or plain text)
    std::string gameHost = "127.0.0.1"; // where the game server (port 8590) is, as the players are told when a game starts
    int gamePort = 8590;
};

// What a test or a screen of ours may look at
struct SlotView
{
    int area = 0, room = 0, slot = 0;
    std::string title;
    int status = 0;     // the games' own numbers: 1 free, 2 being made, 3 open, 4 full or started
    int scenario = 0;
    int players = 0;
    int maxPlayers = 0;
    int difficulty = 0;
    std::vector<std::string> members; // handles
};

class Server
{
public:
    Server();
    ~Server();
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    // Starts listening (port 0: any free one); false when the port is taken
    bool Start(int port, bool loopbackOnly, const Settings& settings);
    void Stop();
    int Port() const;

    // The slots that are not free, and how many clients are logged in
    std::vector<SlotView> Slots();
    int Clients();

private:
    struct State;
    std::unique_ptr<State> m_state;
};
}
