// This computer's own lobby (lobby_host.h)
#include "lobby_host.h"

#include "game_relay.h"
#include "lobby_server.h"

#include <cstdio>
#include <memory>

namespace LobbyHost
{
namespace
{
struct Own
{
    Lobby::Server server;
    Lobby::Relay relay;
    bool file1 = false;
};
std::unique_ptr<Own> g_own;
}

bool Start(bool file1, std::string& problem, int lobbyPort, int gamePort)
{
    if (g_own && g_own->file1 == file1)
    {
        return true;
    }
    Stop();
    auto own = std::make_unique<Own>();
    own->file1 = file1;
    Lobby::Settings settings;
    settings.file1 = file1;
    settings.extras = true;
    const auto say = [](const std::string& line) { std::fprintf(stderr, "%s [lobby] %s\n", Lobby::TimeOfDay().c_str(), line.c_str()); };   // joins, leaves, rules and the game server's comings and goings: a few lines a match
    settings.log = say;
    settings.motd = "<BODY><SIZE=3>OpenOutbreak lobby<END>";
    lobbyPort = lobbyPort != 0 ? lobbyPort : file1 ? 8300 : 8200;
    gamePort = gamePort != 0 ? gamePort : file1 ? 8690 : 8590;
    if (!own->server.Start(lobbyPort, false, settings))
    {
        problem = "Port " + std::to_string(lobbyPort) + " is in use.";
        return false;
    }
    Lobby::Server& server = own->server;
    Lobby::Relay::Options relayOptions;
    relayOptions.log = say;
    relayOptions.ended = [&server](int game) { server.ForgetGame(game); };
    if (!own->relay.Start(gamePort, false, [&server](const std::string& session) { return server.SeatForSession(session); }, relayOptions))
    {
        problem = "Port " + std::to_string(gamePort) + " is in use.";
        return false;
    }
    g_own = std::move(own);
    return true;
}

bool Running() { return g_own != nullptr; }
int LobbyPort() { return g_own ? g_own->server.Port() : 0; }
int GamePort() { return g_own ? g_own->relay.Port() : 0; }

void Stop() { g_own.reset(); }
}
