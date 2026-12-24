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
// The ports on the router. It outlives the lobby so that a stop need not wait for the router's answer; when the game quits its destructor waits (a few seconds at
// most) until the ports are given back
Online::PortLease g_lease;
Online::PortLease::Options g_leaseOptions;
bool g_portsWanted = false;

void OpenPortsNow()
{
    g_lease.Open({{g_own->server.Port(), "TCP"}, {g_own->relay.Port(), "TCP"}}, g_leaseOptions);
}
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
    if (g_portsWanted)
    {
        OpenPortsNow();
    }
    return true;
}

bool Running() { return g_own != nullptr; }
int LobbyPort() { return g_own ? g_own->server.Port() : 0; }
int GamePort() { return g_own ? g_own->relay.Port() : 0; }

void Stop()
{
    if (g_own)
    {
        g_lease.Close();
    }
    g_own.reset();
}

void OpenPortsWhileHosting(bool on)
{
    if (on == g_portsWanted)
    {
        return;
    }
    g_portsWanted = on;
    if (!on)
    {
        g_lease.Close();
    }
    else if (g_own)
    {
        OpenPortsNow();
    }
}

bool PortsWanted() { return g_portsWanted; }
bool PortsBusy() { return g_lease.Busy(); }
bool PortsHeld() { return g_lease.Held(); }
void UsePortOptions(const Online::PortLease::Options& options) { g_leaseOptions = options; }

std::string PortsStatus()
{
    if (g_portsWanted && !g_own && !g_lease.Busy())
    {
        return "The ports open when you host a game";
    }
    return g_lease.Status();
}
}
