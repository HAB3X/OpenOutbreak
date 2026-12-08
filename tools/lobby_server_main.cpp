// Runs the lobby server (src/lobby_server.h) on its own, for the games to log into: lobby_server_main [port] [--any-address]
// The port is 8200 by default, the one the discs' network code dials. It listens on the loopback unless told otherwise.
#include "lobby_server.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

int main(int argc, char** argv)
{
    int port = 8200;
    bool loopbackOnly = true;
    for (int i = 1; i < argc; i++)
    {
        if (std::strcmp(argv[i], "--any-address") == 0)
        {
            loopbackOnly = false;
        }
        else
        {
            port = std::atoi(argv[i]);
        }
    }
    Lobby::Server server;
    Lobby::Settings settings;
    settings.motd = "<BODY><SIZE=3>OpenOutbreak lobby<END>";
    if (!server.Start(port, loopbackOnly, settings))
    {
        std::fprintf(stderr, "lobby: cannot listen on port %d\n", port);
        return 1;
    }
    std::printf("lobby: listening on port %d (%s)\n", server.Port(), loopbackOnly ? "loopback only" : "every address");
    std::fflush(stdout);
    for (;;)
    {
        std::this_thread::sleep_for(std::chrono::seconds(5));
        std::printf("lobby: %d players, %zu games\n", server.Clients(), server.Slots().size());
        std::fflush(stdout);
    }
}
