// The game server of our own (the games dial TCP 8590 for File 2 and 8690 for File 1 once "get ready" is broadcast). It is a relay: a player logs in with
// the session the lobby knew him by, and from then on every message he sends goes to the other players of his game, unread. Nothing of the match is
// interpreted here, so a game with PS2 players and ours in it relays the same bytes the original servers did.
#pragma once

#include "lobby_wire.h"

#include <functional>
#include <memory>
#include <string>

namespace Lobby
{
// What the lobby knows of a session (the lobby's Server::SeatForSession): the game it was started in (0 or less refuses the login), the address its player logged into
// the lobby from ("" when unknown: any address may log in), and for a game of ours the secret the lobby gave its control connection (`proof`: the login must show it)
struct RelaySeat
{
    int game = 0;
    std::string address;
    Bytes token;
    bool proof = false;
};
using SeatOf = std::function<RelaySeat(const std::string& session)>;
using RelayLog = std::function<void(const std::string& line)>;

struct RelayOptions
{
    // Told when a game connects, logs in and goes, and (with `logChunks`) about every chunk a logged-in player sends (who, how many bytes and the first ones)
    RelayLog log;
    bool logChunks = false;
    // Told when the last player of a game has gone, so the lobby can forget the game (Server::ForgetGame)
    std::function<void(int game)> ended;
    // How long a player of ours whose connection dropped keeps his place (his game dials again and takes up where the bytes stopped: src/relay_link.h)
    int resumeMs = 30000;
    // The limits a stranger meets: connections at once (a match has four players), from one address, the time to log in, failed logins before the address is refused
    int maxConnections = 16;
    int maxPerAddress = 8;
    int loginMs = 10000;
    int failuresAllowed = 5;
    int refuseMs = 60000;
};

class Relay
{
public:
    using SeatOf = Lobby::SeatOf;
    using Options = RelayOptions;

    Relay();
    ~Relay();
    Relay(const Relay&) = delete;
    Relay& operator=(const Relay&) = delete;

    bool Start(int port, bool loopbackOnly, SeatOf seatOf, Options options = {});
    void Stop();
    int Port() const;
    int Players();   // the players logged in
    int Games();     // the games something is still kept for (players, places kept for a player who dropped, an opening held for a late one)
    // What the match has sent through here: bytes received from players after their login, and bytes passed on to others (a receiver of three is counted three times)
    struct Traffic { unsigned long long received = 0, passed = 0; };
    Traffic Moved();

private:
    struct State;
    std::unique_ptr<State> m_state;
};

// The first frame a game server sends (a query, command 0x1031, from 0x28) and the one the game answers with
constexpr uint16_t GameLoginCommand = 0x1031;
// OpenOutbreak's own frame on this connection, which no original game sends. From a game of ours, before its login: the secret the lobby gave it (16 bytes), then 1 when it
// is coming back after a drop, then how many bytes of the match it has received (8 bytes, the high one first). The relay answers a player who comes back with the same
// command: 1 (or 0: his place is gone) and how many bytes it has received from him, and each side then sends the other what it missed
constexpr uint16_t GameProofCommand = 0x1FF1;
constexpr size_t TokenBytes = 16;
Bytes ProofPayload(const Bytes& token, bool resume, uint64_t received);
}
