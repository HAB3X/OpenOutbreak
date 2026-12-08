// The waiting room's verbs on the room directory (src/online_server.h): ready marks, the map vote and its lock, the host changing the room, mute, kick (and the
// kicked player kept out), and the note that a player dropped out of a match. No disc needed.
#include "online_client.h"
#include "online_server.h"

#include <cstdio>

using namespace Online;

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

namespace
{
bool Open(Connection& c, int port, const char* name)
{
    std::string server, motd, error;
    return c.Open("127.0.0.1", port, Game::File2, name, server, motd, error);
}

Message Make(const char* verb, Fields fields = {})
{
    Message m;
    m.verb = verb;
    m.fields = std::move(fields);
    return m;
}

Message Ask(Connection& c, const Message& request)
{
    Message reply;
    std::vector<Message> pushes;
    c.Ask(request, reply, pushes);
    return reply;
}

// The latest push of a verb that arrives within a short time (earlier ones skipped)
bool Latest(Connection& c, const char* verb, Message& out)
{
    bool got = false;
    Message m;
    while (c.Receive(m, 400))
    {
        if (m.verb == verb)
        {
            out = m;
            got = true;
        }
    }
    return got;
}
}

int main()
{
    Server server;
    CHECK(server.Start(0, true, ServerOptions{}));
    const int port = server.Port();
    Connection host, mark, cindy;
    CHECK(Open(host, port, "Kevin") && Open(mark, port, "Mark") && Open(cindy, port, "Cindy"));
    const std::string id = Ask(host, Make("HOST", {{"game", "file2"}, {"name", "Zoo"}, {"scenario", "0"}, {"max", "4"}})).Get("id");
    CHECK(Ask(mark, Make("JOIN", {{"id", id}})).verb == "OK" && Ask(cindy, Make("JOIN", {{"id", id}})).verb == "OK");

    // Ready marks: shown to everyone, taken back by the player
    CHECK(Ask(mark, Make("READY", {{"on", "1"}})).verb == "OK");
    Message lobby;
    CHECK(Latest(host, "LOBBY", lobby) && lobby.Get("ready") == "Mark");
    CHECK(Ask(mark, Make("READY", {{"on", "0"}})).verb == "OK");
    CHECK(Latest(host, "LOBBY", lobby) && lobby.Get("ready").empty());

    // The map vote: the majority decides, a tie goes to the host's vote
    CHECK(Ask(mark, Make("VOTE", {{"scenario", "2"}})).verb == "OK");
    CHECK(Ask(cindy, Make("VOTE", {{"scenario", "2"}})).verb == "OK");
    CHECK(Ask(host, Make("VOTE", {{"scenario", "3"}})).verb == "OK");
    Message room;
    CHECK(Latest(cindy, "ROOM", room) && room.GetInt("scenario") == 2);
    CHECK(Ask(cindy, Make("VOTE", {{"scenario", "3"}})).verb == "OK");   // 2 against 3 each: the host's vote wins
    CHECK(Latest(host, "ROOM", room) && room.GetInt("scenario") == 3);
    CHECK(Ask(mark, Make("VOTE", {{"scenario", "99"}})).Get("reason") == "scenario");
    // Only the host locks the map; locked, votes do not move it
    CHECK(Ask(mark, Make("LOCKMAP", {{"scenario", "1"}})).Get("reason") == "host");
    CHECK(Ask(host, Make("LOCKMAP", {{"scenario", "1"}})).verb == "OK");
    CHECK(Ask(mark, Make("VOTE", {{"scenario", "4"}})).verb == "OK");
    CHECK(Latest(host, "ROOM", room) && room.GetInt("scenario") == 1);
    CHECK(Latest(cindy, "LOBBY", lobby) && lobby.Get("locked") == "1");
    CHECK(Ask(host, Make("LOCKMAP", {{"off", "1"}})).verb == "OK");

    // The host changes the difficulty and the mode; a player cannot; a bad value is refused
    CHECK(Ask(mark, Make("SETROOM", {{"diff", "2"}})).Get("reason") == "host");
    CHECK(Ask(host, Make("SETROOM", {{"diff", "2"}, {"night", "1"}, {"seed", "777"}})).verb == "OK");
    CHECK(Latest(mark, "ROOM", room) && room.GetInt("diff") == 2 && room.GetInt("night") == 1 && room.GetInt("seed") == 777);
    CHECK(Ask(host, Make("SETROOM", {{"diff", "9"}})).Get("reason") == "rules");

    // Mute: Cindy does not hear Mark, Kevin does
    CHECK(Ask(cindy, Make("MUTE", {{"name", "Mark"}, {"on", "1"}})).verb == "OK");
    CHECK(Ask(mark, Make("CHAT", {{"text", "hi all"}})).verb == "OK");
    Message chat;
    CHECK(Latest(host, "CHAT", chat) && chat.Get("text") == "hi all");
    CHECK(!Latest(cindy, "CHAT", chat));
    CHECK(Ask(cindy, Make("MUTE", {{"name", "Cindy"}})).Get("reason") == "name");

    // Kick: only the host; the player is told, is out, and cannot come back
    CHECK(Ask(mark, Make("KICK", {{"name", "Cindy"}})).Get("reason") == "host");
    CHECK(Ask(host, Make("KICK", {{"name", "Kevin"}})).Get("reason") == "name");
    CHECK(Ask(host, Make("KICK", {{"name", "Cindy"}})).verb == "OK");
    Message kicked;
    CHECK(Latest(cindy, "KICKED", kicked));
    CHECK(Ask(cindy, Make("JOIN", {{"id", id}})).Get("reason") == "banned");
    CHECK(Latest(mark, "ROOM", room) && room.GetInt("players") == 2);

    // A player who drops out of a match: the others are told by name, for the AI to take his character
    CHECK(Ask(host, Make("START")).verb == "OK");
    mark.Close();
    Message dropped;
    CHECK(Latest(host, "DROPPED", dropped) && dropped.Get("name") == "Mark");
    server.Stop();
    std::printf(g_failures == 0 ? "online_waiting_room_test: ok\n" : "online_waiting_room_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
