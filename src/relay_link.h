// A game of ours' connection to the game server's relay (src/game_relay.h), kept up across a drop. The game's own network code knows one thing to do when its
// connection to the game server ends: stop the match. So the game does not dial the relay itself: it dials this keeper on its own machine, and the keeper holds
// the real connection. When that one drops (a router that restarts, Wi-Fi that blinks) the keeper dials the relay again, shows the secret the lobby gave this game
// (so nobody else can take the player's place), and the two sides tell each other how many bytes of the match they have received and send what the other
// missed. The game sees a pause of a moment, not a lost connection. When the relay cannot be reached again in time, or the place is gone, the keeper closes the
// game's connection and the game shows its own lost-connection message, as it always did.
//
// With no secret (a lobby that gave none, or a PS2 server) the keeper passes bytes through and does nothing else.
#pragma once

#include "lobby_wire.h"

#include <atomic>
#include <functional>
#include <string>
#include <thread>

namespace RelayLink
{
struct Options
{
    // The secret to show the relay (OnlineControl::Token), asked for as each match's connection is made; empty: bytes are only passed through
    std::function<Lobby::Bytes()> token;
    // How long the relay is dialled again after a drop before the game is told (the relay keeps the place for 30 seconds: game_relay.h's resumeMs)
    int tryForMs = 20000;
    int connectMs = 3000;
    std::function<void(const std::string& line)> log;
};

class Keeper
{
public:
    Keeper() = default;
    ~Keeper();
    Keeper(const Keeper&) = delete;
    Keeper& operator=(const Keeper&) = delete;

    // Listens on a free port of this machine only (Port) for the game, and takes what dials it to the relay at `host`:`port`. False when it cannot listen
    bool Start(const std::string& host, int port, Options options);
    void Stop();
    int Port() const { return m_port; }
    const std::string& Host() const { return m_host; }
    int RelayPort() const { return m_relayPort; }
    int Resumed() const { return m_resumed; }   // how many drops were made good
    // For a test: the connection to the relay is cut as a network failure would cut it
    void CutForTest() { m_cut = true; }

private:
    void Run();
    void Serve(intptr_t game);

    std::string m_host;
    int m_relayPort = 0, m_port = 0;
    Options m_options;
    intptr_t m_listener = -1;
    std::thread m_thread;
    std::atomic<bool> m_stop{false}, m_cut{false};
    std::atomic<int> m_resumed{0};
};
}
