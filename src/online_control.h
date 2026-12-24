// A game of ours' control connection to a lobby of ours (src/lobby_server.h): a second connection, besides the one the game's own network code makes, on which our
// game says hello with its session (so the lobby knows the game is ours, not a PS2 player's), publishes the host's custom settings, and is told the rules the game
// plays by when it starts. The original lobbies and the games' own network code never see it: with a PS2 server none is opened.
#pragma once

#include "lobby_wire.h"

#include <cstdint>
#include <string>
#include <vector>

namespace OnlineControl
{
// What the lobby tells a game that is starting (lobby_server.h's PlayRulesMode and payload, read)
struct PlayRules
{
    uint8_t mode = 0;
    uint8_t numbers[4] = {2, 2, 2, 2};   // the rule set's choices of the four rows: virus rise, bite, damage, timer speed
    bool aiPartners = false;
    std::vector<int> custom;             // for the host's custom settings: one choice a row of Rules::Snapshot's list
};

// Opens the connection to the lobby at `host`:`port`. It connects in the background, trying again for two minutes if the lobby is not up yet, and says hello with this game's
// session once the game has logged in (see Feed); a connection already open is closed first
void Open(const std::string& host, int port);

// What the game sends to the lobby (LobbyTrace's listener hands each message): its login says which session this game is, as the lobby will decode it (a login's ten digits are
// the portal's key as the game scrambles it, not a text the game could say on its own), so the hello waits for the first login and is said again after each new one
void Feed(bool sent, const Lobby::Frame& frame);
void Close();
bool Connected();   // hello has been answered
// The secret the lobby gave this game's session when it answered the hello (empty before): the lobby and the game server's relay take it as proof that a connection is
// this game's, so a stranger who guesses the session's eight digits cannot speak for it. WillProve says, before Open, that the game will show it to the relay
// (src/relay_link.h): the relay then takes no login for the session without it
Lobby::Bytes Token();
void WillProve(bool on);

// The host's custom settings, sent as soon as the connection is up (and again whenever it has to be made anew)
void Publish(const std::vector<int>& custom);

// The rules told to the game since the last call (false: none)
bool Take(PlayRules& rules);

// The ready marks: this player's own (sent as soon as the connection is up, and again if it is made anew), and the lobby's list of who is in the game's slot and who has marked
// himself ready (empty while the game is in no slot)
struct Mark
{
    int player = 0;
    bool ready = false;
    std::string name;
};
void SetReady(bool ready);
std::vector<Mark> Marks();
}
