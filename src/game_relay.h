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
class Relay
{
public:
    // `gameOf` says which game a session is in (the lobby's Server::GameForSession); 0 or less refuses the login
    using GameOf = std::function<int(const std::string& session)>;

    Relay();
    ~Relay();
    Relay(const Relay&) = delete;
    Relay& operator=(const Relay&) = delete;

    // `log`, when given, is told about every chunk a logged-in player sends (who, how many bytes and the first ones)
    using Log = std::function<void(const std::string& line)>;
    bool Start(int port, bool loopbackOnly, GameOf gameOf, Log log = nullptr);
    void Stop();
    int Port() const;
    int Players();   // the players logged in
    // What the match has sent through here: bytes received from players after their login, and bytes passed on to others (a receiver of three is counted three times)
    struct Traffic { unsigned long long received = 0, passed = 0; };
    Traffic Moved();

private:
    struct State;
    std::unique_ptr<State> m_state;
};

// The first frame a game server sends (a query, command 0x1031, from 0x28) and the one the game answers with
constexpr uint16_t GameLoginCommand = 0x1031;
}
