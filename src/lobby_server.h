// A lobby server of our own for the games' own network screens (Area Select, the area's page, the Room List, the Rule screen, the waiting room, chat,
// member data). The discs' network code logs into it as it would into any server of the original network, so the original screens show our rooms.
// Written from the command list (lobby_wire.h) and what the games' screens ask for; one thread for every client (src/online_pump.h) and one lock around the state.
//
// It runs inside the host's game on a port the internet can reach, so every number a client sends is checked before it is used or passed to another player's game:
// areas, rooms and slots must exist, a slot must be free to be made, a scenario must be one the game has, and texts are cut to a length. A session (two numbers of
// four digits, all the PS2 game's login has room for) is tied to the address it logged in from, and a game of ours is given a secret of 128 bits on its control
// connection, which it must show to speak for that session again (and to the game server's relay, when it says it will).
//
// What it keeps: areas, each with six rooms, each with slots (the games' name for a game being made: a title, a scenario, rules, a password, up to
// four players). Everything the screens ask about a slot is answered from here, and what changes is told to the others who look at that slot, room
// or area, as the original servers told them.
#pragma once

#include "game_relay.h"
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
    // A game lets go of its slot (0x6002) to dial the game server and dials as soon as it is answered. The games of a match are answered together: the first to ask waits for the others
    // (or this long, in milliseconds). Their own countdowns end at different times when one game is slow, and a game that dials seconds before its peer takes the peer for a game it has
    // missed and goes on without it (seen: a joiner whose game was four seconds late was left out of the match at the end of the opening movie)
    int startHoldMs = 20000;
    // A shorter wait than the rule's (seconds; 0: the rule's own), for a run that cannot wait minutes
    int waitSeconds = 0;
    // What a stranger meets: connections at once and from one address (a player's game has two: its own and its control connection), the time a connection has to
    // log in or say hello, and how many refused logins an address has before its connections are refused for a while
    int maxConnections = 48;
    int maxPerAddress = 16;
    int loginMs = 10000;
    int failuresAllowed = 5;
    int refuseMs = 60000;
    // A game that started and whose players never dialled the game server is forgotten after this long
    int gameDialMs = 120000;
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

// The hello of a game of ours (an unknown query to the original servers, which the games never send): the player is one of ours. A real game says it on its
// control connection (lobby_wire.h's Cmd::Hello) with its session as the payload; a logged-in connection may say it for itself
constexpr uint16_t HelloCommand = Cmd::Hello;
// What a control connection's hello holds: the session's eight digits, then (a game that keeps its secret) a byte of marks and the secret it was given before, or zeros.
// The answer is 1 and the session's secret; a hello that is refused (another address holds the session, or the secret is wrong) is answered as an error and closed
constexpr size_t SessionDigits = 8;
constexpr uint8_t HelloWillProve = 1;   // the game shows the secret to the relay too (src/relay_link.h): the relay then takes no login for the session without it
Bytes HelloPayload(const std::string& session, uint8_t marks, const Bytes& token);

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
    // The same and what the relay checks a login against (the address the session logged in from, its secret); the session is marked as having dialled the game server
    RelaySeat SeatForSession(const std::string& session);
    // The relay's word that a game's last player has gone: its sessions are forgotten (those whose players are back in the lobby only lose the game's number)
    void ForgetGame(int game);
    // How many sessions and slots are kept (a test's look at what is forgotten)
    int SessionsKept();
    int SlotsKept();

    // The slots that are not free, and how many clients are logged in
    std::vector<SlotView> Slots();
    int Clients();

private:
    struct State;
    std::unique_ptr<State> m_state;
};
}
