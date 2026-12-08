// The room directory's server and client against each other on the loopback (src/online_server.h, src/online_client.h): no disc needed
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
bool Open(Connection& c, int port, const char* name, Game game = Game::File2)
{
    std::string server, motd, error;
    return c.Open("127.0.0.1", port, game, name, server, motd, error);
}

Message Make(const char* verb, Fields fields = {})
{
    Message m;
    m.verb = verb;
    m.fields = std::move(fields);
    return m;
}

// The reply to a request, or an ERR-less empty message
Message Ask(Connection& c, const Message& request, std::vector<Message>* pushes = nullptr)
{
    Message reply;
    std::vector<Message> mine;
    c.Ask(request, reply, pushes != nullptr ? *pushes : mine);
    return reply;
}

// The next push of a verb (other pushes before it are skipped)
bool Next(Connection& c, const char* verb, Message& out, int ms = 2000)
{
    for (int i = 0; i < 20; i++)
    {
        if (!c.Receive(out, ms))
        {
            return false;
        }
        if (out.verb == verb)
        {
            return true;
        }
    }
    return false;
}
}

int main()
{
    Server server;
    ServerOptions options;
    options.name = "Test server";
    options.motd = "Welcome in";
    options.admin = true;
    CHECK(server.Start(0, true, options));
    const int port = server.Port();
    CHECK(port > 0);

    // Hello: the server and its message of the day; a bad name or version is refused
    {
        Connection c;
        std::string name, motd, error;
        CHECK(c.Open("127.0.0.1", port, Game::File2, "Kevin", name, motd, error));
        CHECK(name == "Test server" && motd == "Welcome in");
        Connection bad;
        CHECK(!bad.Open("127.0.0.1", port, Game::File2, "TooLongName", name, motd, error));
        CHECK(error.find("name") != std::string::npos);
        // A closed port says so, in words
        Connection none;
        int closed = 0;
        const SocketHandle held = Listen(closed, true);
        Close(held);
        CHECK(!none.Open("127.0.0.1", closed, Game::File2, "Kevin", name, motd, error));
        CHECK(!error.empty());
    }

    Connection host, joiner, third;
    CHECK(Open(host, port, "Kevin"));
    CHECK(Open(joiner, port, "Mark"));
    CHECK(Open(third, port, "Cindy"));

    // Before a room, the list is empty
    std::vector<Room> rooms;
    std::string serverName, motd, error;
    CHECK(ListRooms("127.0.0.1", port, Game::File2, "Lister", rooms, serverName, motd, error));
    CHECK(rooms.empty());

    // The host makes a room with rules; it is listed with them (File 1's list does not show File 2's room)
    HostRules rules;
    rules.virus = 4;
    rules.damage = 3;
    Message made = Ask(host, Make("HOST", {{"game", "file2"}, {"name", "Zoo run"}, {"scenario", "0"}, {"max", "3"}, {"password", "pw"},
                                           {"ruleset", "Hard night"}, {"rules", EncodeRules(rules)}}));
    CHECK(made.verb == "OK");
    const std::string id = made.Get("id");
    CHECK(!id.empty());
    CHECK(ListRooms("127.0.0.1", port, Game::File2, "Lister", rooms, serverName, motd, error));
    CHECK(rooms.size() == 1 && rooms[0].name == "Zoo run" && rooms[0].locked && rooms[0].players == 1 && rooms[0].maxPlayers == 3);
    CHECK(rooms[0].rules == rules && rooms[0].ruleSet == "Hard night" && rooms[0].host == "Kevin");
    CHECK(rooms[0].members.size() == 1 && rooms[0].members[0] == "Kevin");
    CHECK(ListRooms("127.0.0.1", port, Game::File1, "Lister", rooms, serverName, motd, error));
    CHECK(rooms.empty());
    CHECK(Ask(host, Make("HOST", {{"game", "file2"}, {"name", "Second"}})).Get("reason") == "inroom");
    CHECK(Ask(joiner, Make("HOST", {{"game", "file2"}, {"name", ""}})).Get("reason") == "room");
    CHECK(Ask(joiner, Make("HOST", {{"game", "file2"}, {"name", "Bad"}, {"scenario", "99"}})).Get("reason") == "room");

    // Joining: a wrong password, then the right one; the host is told of the new player
    CHECK(Ask(joiner, Make("JOIN", {{"id", id}, {"password", "nope"}})).Get("reason") == "password");
    CHECK(Ask(joiner, Make("JOIN", {{"id", "r99"}})).Get("reason") == "gone");
    CHECK(Ask(joiner, Make("JOIN", {{"id", id}, {"password", "pw"}})).verb == "OK");
    Message update;
    CHECK(Next(host, "ROOM", update));
    CHECK(update.GetInt("players") == 2);
    Room joined;
    CHECK(ParseRoom(update, joined) && joined.members.size() == 2 && joined.members[1] == "Mark");
    CHECK(Ask(third, Make("JOIN", {{"id", id}, {"password", "pw"}})).verb == "OK");
    Connection fourth;
    CHECK(Open(fourth, port, "Linda"));
    CHECK(Ask(fourth, Make("JOIN", {{"id", id}, {"password", "pw"}})).Get("reason") == "full");

    // Only the host sets the rules; the others see them change
    CHECK(Ask(joiner, Make("SETRULES", {{"rules", "v0,b0,d0,t0"}})).Get("reason") == "host");
    CHECK(Ask(host, Make("SETRULES", {{"rules", "v9,b0,d0,t0"}})).Get("reason") == "rules");
    CHECK(Ask(host, Make("SETRULES", {{"rules", "v1,b2,d3,t4"}, {"ruleset", "Mine"}})).verb == "OK");
    Message changed;
    CHECK(Next(joiner, "ROOM", changed) && changed.Get("rules") == "v1,b2,d3,t4");
    while (Next(joiner, "ROOM", changed, 200)) {}   // (the earlier joins' updates)
    CHECK(Ask(joiner, Make("CHAT", {{"text", "hello there"}})).verb == "OK");

    // Chat reaches every member
    Message chat;
    CHECK(Next(third, "CHAT", chat) && chat.Get("from") == "Mark" && chat.Get("text") == "hello there");

    // Start: every player gets the rules before the scenario loads, the ones the room plays by
    std::vector<Message> hostPushes;
    CHECK(Ask(host, Make("START"), &hostPushes).verb == "OK");
    Message start;
    CHECK(Next(joiner, "START", start));
    CHECK(start.Get("rules") == "v1,b2,d3,t4" && start.Get("original") == "0" && start.Get("scenario") == "0");
    CHECK(Next(third, "START", start) && start.Get("rules") == "v1,b2,d3,t4");
    bool hostGotStart = false;  // the host's own copy arrived before its OK (after the room updates still waiting)
    for (const Message& push : hostPushes)
    {
        hostGotStart = hostGotStart || (push.verb == "START" && push.Get("rules") == "v1,b2,d3,t4");
    }
    CHECK(hostGotStart);
    CHECK(Ask(host, Make("SETRULES", {{"rules", "v1,b2,d3,t4"}})).Get("reason") == "rules");  // too late

    // A room with a PS2 player: the original rules go out, and the screen is told
    Connection host2, joiner2;
    CHECK(Open(host2, port, "Edgar"));
    CHECK(Open(joiner2, port, "Alyssa"));
    Message second = Ask(host2, Make("HOST", {{"game", "file2"}, {"name", "Mixed"}, {"rules", "v5,b5,d5,t4"}}));
    CHECK(second.verb == "OK");
    const std::string id2 = second.Get("id");
    CHECK(Ask(joiner2, Make("JOIN", {{"id", id2}})).verb == "OK");
    CHECK(Ask(host2, Make("ADMIN", {{"what", "ps2join"}, {"id", id2}})).verb == "OK");
    CHECK(ListRooms("127.0.0.1", port, Game::File2, "Lister", rooms, serverName, motd, error));
    bool found = false;
    for (const Room& room : rooms)
    {
        if (room.id == id2)
        {
            found = true;
            CHECK(room.ps2Players == 1 && room.players == 3 && EffectiveRules(room) == OriginalRules());
        }
    }
    CHECK(found);
    CHECK(Ask(host2, Make("START")).verb == "OK");
    CHECK(Next(joiner2, "START", start) && start.Get("rules") == "v2,b2,d2,t2" && start.Get("original") == "1");

    // A joiner leaving shrinks the room; the host leaving closes it for the rest
    CHECK(Ask(joiner2, Make("LEAVE")).verb == "OK");
    host2.Close();
    for (int i = 0; i < 40 && server.RoomCount() > 1; i++)
    {
        Message ignore;
        third.Receive(ignore, 50);
    }
    CHECK(server.RoomCount() == 1);
    host.Close();
    Message closed;
    CHECK(Next(joiner, "CLOSED", closed) && closed.Get("id") == id);
    for (int i = 0; i < 40 && server.RoomCount() > 0; i++)
    {
        Message ignore;
        third.Receive(ignore, 50);
    }
    CHECK(server.RoomCount() == 0);

    // Test verbs are off on a real server
    Server real;
    CHECK(real.Start(0, true, ServerOptions{}));
    Connection c;
    CHECK(Open(c, real.Port(), "Kevin"));
    Message r = Ask(c, Make("HOST", {{"game", "file2"}, {"name", "x"}}));
    CHECK(Ask(c, Make("ADMIN", {{"what", "ps2join"}, {"id", r.Get("id")}})).Get("reason") == "admin");

    if (g_failures == 0)
    {
        std::printf("online_directory_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
