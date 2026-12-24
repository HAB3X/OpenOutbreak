// Runs the lobby server (src/lobby_server.h) and the game server behind it (src/game_relay.h) on their own, for the games to log into and play through:
// lobby_server_main [port] [--any-address] [--file1] [--extras] [--game-port N] [--wait-seconds N] [--verbose]
// The port is 8200 by default, the one File 2's network code dials (--file1: File 1's lobby, port 8300). The game server listens on --game-port (the edition's own,
// 8590 or File 1's 8690, by default): the lobby tells a starting game to dial it. Both listen on the loopback unless told otherwise. For test runs only: --wait-seconds is how
// long a File 1 game waits to start by itself (not the room's own wait limit), --verbose says what the lobby learns (the players' character records).
#include "game_relay.h"
#include "lobby_server.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

// A line of the log, with the time of day in front (as the games log with PS2_LOG_TIME), so a run's logs lay side by side
static void Say(const std::string& line)
{
    std::printf("%s %s\n", Lobby::TimeOfDay().c_str(), line.c_str());
    std::fflush(stdout);
}

int main(int argc, char** argv)
{
    int port = 0;
    bool loopbackOnly = true;
    int gamePort = 0, waitSeconds = 0;
    bool file1 = false, extras = false, verbose = false;
    for (int i = 1; i < argc; i++)
    {
        if (std::strcmp(argv[i], "--any-address") == 0)
        {
            loopbackOnly = false;
        }
        else if (std::strcmp(argv[i], "--extras") == 0)
        {
            extras = true;
        }
        else if (std::strcmp(argv[i], "--file1") == 0)
        {
            file1 = true;
        }
        else if (std::strcmp(argv[i], "--verbose") == 0)
        {
            verbose = true;
        }
        else if (std::strcmp(argv[i], "--wait-seconds") == 0 && i + 1 < argc)
        {
            waitSeconds = std::atoi(argv[++i]);
        }
        else if (std::strcmp(argv[i], "--game-port") == 0 && i + 1 < argc)
        {
            gamePort = std::atoi(argv[++i]);
        }
        else
        {
            port = std::atoi(argv[i]);
        }
    }
    if (port == 0)
    {
        port = file1 ? 8300 : 8200;
    }
    Lobby::Server server;
    Lobby::Settings settings;
    settings.file1 = file1;
    settings.extras = extras;
    settings.gamePort = gamePort;
    settings.waitSeconds = waitSeconds;
    if (verbose)
    {
        settings.log = [](const std::string& line) {
            Say("lobby: " + line);
        };
    }
    settings.motd = "<BODY><SIZE=3>OpenOutbreak lobby<END>";
    if (!server.Start(port, loopbackOnly, settings))
    {
        std::fprintf(stderr, "lobby: cannot listen on port %d\n", port);
        return 1;
    }
    Lobby::Relay relay;
    Lobby::Relay::Options relayOptions;
    relayOptions.ended = [&server](int game) { server.ForgetGame(game); };
    if (verbose)
    {
        relayOptions.log = [](const std::string& line) { Say("game server: " + line); };
        relayOptions.logChunks = true;
    }
    if (!relay.Start(gamePort != 0 ? gamePort : file1 ? 8690 : 8590, loopbackOnly, [&server](const std::string& session) { return server.SeatForSession(session); }, relayOptions))
    {
        std::fprintf(stderr, "lobby: cannot listen for the game server on port %d\n", gamePort != 0 ? gamePort : file1 ? 8690 : 8590);
        return 1;
    }
    std::printf("lobby: game server listening on port %d\n", relay.Port());
    std::printf("lobby: listening on port %d (%s)\n", server.Port(), loopbackOnly ? "loopback only" : "every address");
    std::fflush(stdout);
    for (;;)
    {
        std::this_thread::sleep_for(std::chrono::seconds(5));
        const Lobby::Relay::Traffic traffic = relay.Moved();
        std::printf("%s lobby: %d players, %zu games, %d on the game server (%llu bytes in, %llu passed on)\n", Lobby::TimeOfDay().c_str(), server.Clients(), server.Slots().size(), relay.Players(),
                    traffic.received, traffic.passed);
        for (const Lobby::SlotView& slot : server.Slots())
        {
            std::printf("lobby:   area %d room %d slot %d status %d, %d of %d players, \"%s\"\n", slot.area, slot.room, slot.slot, slot.status, slot.players, slot.maxPlayers,
                        slot.title.c_str());
        }
        std::fflush(stdout);
    }
}
