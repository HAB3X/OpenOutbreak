// A room directory server on the loopback for trying the Online screens without any real server: online_mock_server [--port N] [--demo] [--ps2]
// --demo makes a few rooms (kept open by their hosts' connections); --ps2 puts a PS2 player in one of them. It prints "port N" and runs until stopped.
#include "online_client.h"
#include "online_server.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>

using namespace Online;

int main(int argc, char** argv)
{
    int port = DirectoryPort;
    bool demo = false, ps2 = false;
    std::string lanTarget;
    int lanPort = 0;
    for (int i = 1; i < argc; i++)
    {
        if (std::strcmp(argv[i], "--port") == 0 && i + 1 < argc)
        {
            port = std::atoi(argv[++i]);
        }
        else if (std::strcmp(argv[i], "--demo") == 0)
        {
            demo = true;
        }
        else if (std::strcmp(argv[i], "--lan") == 0 && i + 2 < argc)
        {
            // --lan TARGET PORT: announce on the local network to this address and port (a test's loopback, not the broadcast address)
            lanTarget = argv[++i];
            lanPort = std::atoi(argv[++i]);
        }
        else if (std::strcmp(argv[i], "--ps2") == 0)
        {
            ps2 = true;
        }
        else
        {
            std::fprintf(stderr, "usage: online_mock_server [--port N] [--demo] [--ps2] [--lan TARGET PORT]\n");
            return 2;
        }
    }
    Server server;
    ServerOptions options;
    options.name = "Mock server";
    options.motd = "A mock for trying the screens";
    options.admin = true;
    if (!lanTarget.empty())
    {
        options.announce = true;
        options.announceTarget = lanTarget;
        options.announcePort = lanPort;
    }
    if (!server.Start(port, true, options))
    {
        std::fprintf(stderr, "online_mock_server: port %d is taken\n", port);
        return 1;
    }
    std::vector<Connection> hosts(4);
    if (demo)
    {
        struct Demo
        {
            const char* host;
            const char* game;
            const char* name;
            int scenario;
            int max;
            const char* password;
            const char* rules;
            const char* ruleSet;
        };
        const Demo rooms[] = {{"Kevin", "file2", "Zoo run", 0, 4, "", "v2,b2,d2,t2", ""},
                              {"Mark", "file2", "Hard night", 2, 3, "", "v3,b3,d3,t3", "Hard night"},
                              {"Cindy", "file2", "Friends only", 3, 4, "pw", "v1,b1,d0,t1", "Gentle"},
                              {"Jim", "file1", "Bar and chill", 0, 4, "", "v2,b2,d2,t2", ""}};
        for (size_t i = 0; i < 4; i++)
        {
            std::string name, motd, error;
            const Game game = std::strcmp(rooms[i].game, "file1") == 0 ? Game::File1 : Game::File2;
            if (!hosts[i].Open("127.0.0.1", server.Port(), game, rooms[i].host, name, motd, error))
            {
                std::fprintf(stderr, "online_mock_server: %s\n", error.c_str());
                return 1;
            }
            Message host;
            host.verb = "HOST";
            host.fields = {{"game", rooms[i].game},
                           {"name", rooms[i].name},
                           {"scenario", std::to_string(rooms[i].scenario)},
                           {"max", std::to_string(rooms[i].max)},
                           {"password", rooms[i].password},
                           {"ruleset", rooms[i].ruleSet},
                           {"rules", rooms[i].rules}};
            Message reply;
            std::vector<Message> pushes;
            hosts[i].Ask(host, reply, pushes);
            if (ps2 && i == 1)
            {
                Message admin;
                admin.verb = "ADMIN";
                admin.fields = {{"what", "ps2join"}, {"id", reply.Get("id")}};
                hosts[i].Ask(admin, reply, pushes);
            }
        }
    }
    std::printf("port %d\n", server.Port());
    std::fflush(stdout);
    while (true)
    {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        for (Connection& c : hosts)
        {
            Message ignore;
            c.Receive(ignore, 10); // the hosts read what the server pushes, so their connections stay quiet
        }
    }
}
