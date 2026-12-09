// A lobby server of our own for the games' own network screens (Area Select, the area's page, the Room List, the Rule screen, the waiting room, chat,
// member data). The discs' network code logs into it as it would into any server of the original network, so the original screens show our rooms.
// Written from the command list (lobby_wire.h) and what the games' screens ask for; one thread a client and one lock around the state.
//
// What it keeps: areas, each with six rooms, each with slots (the games' name for a game being made: a title, a scenario, rules, a password, up to
// four players). Everything the screens ask about a slot is answered from here, and what changes is told to the others who look at that slot, room
// or area, as the original servers told them.
#pragma once

#include "lobby_wire.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Lobby
{
struct Settings
{
    std::string motd;                   // the message of the day (the games' own markup, or plain text)
    std::string gameHost = "127.0.0.1"; // where the game server (port 8590) is, as the players are told when a game starts
    int gamePort = 0;                   // 0: the edition's own (File 2 8590, File 1 8690)
    // File 1's lobby is not File 2's: two areas (East Town, West Town), ten rooms, a different list of start-up data, and a game that starts by itself
    // in East Town when its wait ends (the commands that differ are listed in docs/research/lobby-file1-differences.md)
    bool file1 = false;
    // OpenOutbreak's additions to the game's own Rule screen: two more entries in the slot's rule list (a named rule set that stands for the four Difficulty numbers, partner AI): the Rule screen has room for no more.
    // A game with a player who did not say he is ours (a PS2 player: he sends no hello) keeps the original rules and shows these as fixed
    bool extras = false;
    // For runs with two games on one memory card (the test card has one character, which the room's first player takes): every player is told another's character
    // record with a character of the other's own, so that the second game can take a place. Never for players
    bool distinctCharacters = false;
    // A shorter wait than the rule's (seconds; 0: the rule's own), for a run that cannot wait minutes
    int waitSeconds = 0;
    // Told what the server is doing, one line at a time, for a run that wants to see (null: nothing is said)
    std::function<void(const std::string&)> log;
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
    // The additions (Settings::extras): what the slot's rule list holds, and what applies
    bool custom = false;              // the host chose a rule set other than the original
    int numbers[4] = {2, 2, 2, 2};    // the rule set's choice numbers of virus rise, bite, damage and timer speed (src/rules.cpp's rows)
    bool aiPartners = false;          // AI partners fill empty places
    bool legacyPlayer = false;        // a player who is not ours is in: the original rules apply and the additions are fixed
    bool customActive() const { return custom && !legacyPlayer; }
};

// The session text of a login's ten digits (two groups of five, each the session's four digits plus the frame's id): "%04d%04d" of the two values
// less the id. The lobby and the game server send the same session, each in a frame of its own id
std::string DecodeSession(const uint8_t* digits, unsigned id);

// The hello of a game of ours (an unknown query to the original servers, which the games never send): the player is one of ours. A real game says it on its
// control connection (lobby_wire.h's Cmd::Hello) with its session as the payload; a logged-in connection may say it for itself
constexpr uint16_t HelloCommand = Cmd::Hello;

// What PlayRules (lobby_wire.h) says, as the payload: the mode (below), the four numbers of the rule set (virus rise, bite, damage, timer speed: the choices of src/rules.cpp's
// rows), whether AI partners fill the empty places, and for PlayCustom the host's custom settings (a count, then one byte a row of Rules::Snapshot's list)
enum PlayRulesMode : uint8_t { PlayOriginal = 0, PlayRuleSet = 1, PlayCustom = 2 };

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

    // The game a player's session was started in (0: none yet), kept after he has left the lobby: the game server's relay (src/game_relay.h) asks this of a player who logs into it
    int GameForSession(const std::string& session);

    // The slots that are not free, and how many clients are logged in
    std::vector<SlotView> Slots();
    int Clients();

private:
    struct State;
    std::unique_ptr<State> m_state;
};
}
