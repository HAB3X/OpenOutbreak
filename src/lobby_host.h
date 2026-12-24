// This computer's own lobby for the games' own network screens (src/lobby_server.h) and the game server behind it (src/game_relay.h), started from the HOST
// page: the host's game and its friends' games log into it as they would into any server. It listens on every address, so a friend can join by this
// computer's address (the games' own ports: File 2 8200 and 8590, File 1 8300 and 8690, which is what a friend's JOIN dials without being told others).
#pragma once

#include "online_upnp.h"

#include <string>

namespace LobbyHost
{
// Starts it for one of the games (nothing happens when it is up already for that game); false, with `problem` in words, when a port is taken. The ports are the
// edition's own unless given (a test gives free ones)
bool Start(bool file1, std::string& problem, int lobbyPort = 0, int gamePort = 0);
bool Running();
// The ports it listens on (0 while it is not running)
int LobbyPort();
int GamePort();
// Closes it (the games logged into it are cut off) and gives its ports back to the router
void Stop();

// The router asked, by UPnP (src/online_upnp.h), to send the lobby's two ports to this computer: only those two, only while the lobby runs (they are asked for when it
// starts and given back when it stops or the game quits), and with a lease the router ends by itself within the hour if the game is gone without a word.
// `on` before the lobby runs means "when it does"
void OpenPortsWhileHosting(bool on);
bool PortsWanted();
bool PortsBusy();
bool PortsHeld();
std::string PortsStatus();   // one line for the Help page
// For a test: the router is looked for at another address, and the lease is asked for again sooner
void UsePortOptions(const Online::PortLease::Options& options);
}
