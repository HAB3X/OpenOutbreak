// A scripted second player for the real-game runs against our lobby server (src/lobby_server.h): logs in as a game does, goes to an area's room, joins the game
// in a slot (the one the game being tested made) and stays, saying what it is told. The game under test is the host; this is who joins it.
//   lobby_peer PORT NAME [--area N] [--room N] [--slot N] [--password TEXT] [--chat TEXT] [--seconds S]
// --slot 0 (the default) joins the first game that is open in the room, whichever slot the game under test made it in
// Prints one line a thing that happened ("joined slot 1", "told 6910") and exits after S seconds (60) or when the server closes.
#include "lobby_player.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

using namespace Lobby;

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: lobby_peer PORT NAME [--area N] [--room N] [--slot N] [--password TEXT] [--chat TEXT] [--seconds S]\n");
        return 2;
    }
    const int port = std::atoi(argv[1]);
    const std::string name = argv[2];
    int area = 1, room = 1, slot = 0, seconds = 60;
    std::string password, chat;
    for (int i = 3; i + 1 < argc; i += 2)
    {
        const std::string option = argv[i];
        const char* value = argv[i + 1];
        if (option == "--area")
        {
            area = std::atoi(value);
        }
        else if (option == "--room")
        {
            room = std::atoi(value);
        }
        else if (option == "--slot")
        {
            slot = std::atoi(value);
        }
        else if (option == "--password")
        {
            password = value;
        }
        else if (option == "--chat")
        {
            chat = value;
        }
        else if (option == "--seconds")
        {
            seconds = std::atoi(value);
        }
        else
        {
            std::fprintf(stderr, "lobby_peer: unknown option %s\n", option.c_str());
            return 2;
        }
    }
    Test::Player player;
    if (!player.Login(port, name))
    {
        std::fprintf(stderr, "lobby_peer: could not log in on port %d\n", port);
        return 1;
    }
    std::printf("logged in as %s\n", name.c_str());
    std::fflush(stdout);
    Frame f;
    if (!player.Ask(Cmd::AreaSelect, {0, static_cast<uint8_t>(area)}, f) || !player.Ask(Cmd::RoomEnter, {0, static_cast<uint8_t>(room)}, f))
    {
        std::fprintf(stderr, "lobby_peer: could not enter area %d room %d\n", area, room);
        return 1;
    }
    // The game being tested makes its slot some time after this starts: ask until the slot is open (status 3), then join
    const auto start = std::chrono::steady_clock::now();
    bool joined = false;
    while (std::chrono::steady_clock::now() - start < std::chrono::seconds(seconds))
    {
        if (!joined)
        {
            // The slot asked for, or the first open one of the room's twenty
            int found = 0;
            for (int candidate = slot != 0 ? slot : 1; candidate <= (slot != 0 ? slot : 20) && found == 0; candidate++)
            {
                if (player.Ask(Cmd::SlotStatus, {0, static_cast<uint8_t>(candidate)}, f) && f.payload.size() > 2 && f.payload[2] == 3)
                {
                    found = candidate;
                }
            }
            if (found != 0)
            {
                slot = found;
                const uint16_t id = 700;
                Bytes join = {0, static_cast<uint8_t>(slot)};
                PutBytes(join, Pack(password, id));
                player.Send(Query, Cmd::SlotJoin, join, id);
                if (player.Expect(Cmd::SlotJoin, f) && !f.error)
                {
                    joined = true;
                    std::printf("joined slot %d\n", slot);
                    if (!chat.empty())
                    {
                        player.Send(Broadcast, Cmd::ChatIn, Pack(chat, 900), 900);
                        std::printf("said: %s\n", chat.c_str());
                    }
                }
                else
                {
                    std::printf("the server refused the join\n");
                }
                std::fflush(stdout);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }
        if (!player.Next(f))
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        std::printf("told %04x\n", f.cmd);
        std::fflush(stdout);
    }
    return joined ? 0 : 1;
}
