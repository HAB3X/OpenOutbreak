// This computer's own lobby (src/lobby_host.h): started on free ports, a game's own login works against it, the game server answers, and it stops
#include "lobby_host.h"
#include "lobby_player.h"
#include "online_socket.h"

#include <cstdio>

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);              \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

// A port nothing listens on (found by binding one and letting it go)
static int FreePort()
{
    int port = 0;
    const Online::SocketHandle socket = Online::Listen(port, true);
    Online::Close(socket);
    return port;
}

int main()
{
    const int lobbyPort = FreePort(), gamePort = FreePort(), otherLobby = FreePort(), otherGame = FreePort();
    CHECK(!LobbyHost::Running() && LobbyHost::LobbyPort() == 0);
    std::string problem;
    CHECK(LobbyHost::Start(false, problem, lobbyPort, gamePort));
    if (!LobbyHost::Running())
    {
        std::printf("lobby_host_test: could not start: %s\n", problem.c_str());
        return 1;
    }
    CHECK(LobbyHost::LobbyPort() == lobbyPort && LobbyHost::GamePort() == gamePort);
    CHECK(LobbyHost::Start(false, problem, 1, 2));   // (up already for this game: nothing changes)
    CHECK(LobbyHost::LobbyPort() == lobbyPort);

    // A game logs in as one does, and the game server asks for its login at once
    Lobby::Test::Player player;
    CHECK(player.Login(LobbyHost::LobbyPort(), "Kevin"));
    std::string error;
    const Online::SocketHandle game = Online::Connect("127.0.0.1", LobbyHost::GamePort(), 2000, error);
    CHECK(game != Online::NoSocket);
    std::string chunk;
    CHECK(Online::Receive(game, chunk, 2000) == Online::Wait::Data && !chunk.empty());
    Online::Close(game);

    // The other edition's lobby replaces it
    CHECK(LobbyHost::Start(true, problem, otherLobby, otherGame));
    CHECK(LobbyHost::LobbyPort() == otherLobby);
    LobbyHost::Stop();
    CHECK(!LobbyHost::Running());
    std::printf(g_failures == 0 ? "lobby_host_test: ok\n" : "lobby_host_test: failed\n");
    return g_failures == 0 ? 0 : 1;
}
