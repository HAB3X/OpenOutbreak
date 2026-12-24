// The Online screens' state apart from drawing (src/online_session.h) against the directory's server on the loopback: no disc needed
#include "online_server.h"
#include "online_session.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <thread>
#include <unistd.h>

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
// Waits up to a few seconds for an event of a kind among what the session reports (the ones before it are kept in `seen`)
bool WaitFor(RoomSession& session, Event::Kind kind, Event& out, std::vector<Event>& seen)
{
    for (int i = 0; i < 100; i++)
    {
        for (const Event& event : session.Poll())
        {
            seen.push_back(event);
        }
        for (size_t n = 0; n < seen.size(); n++)
        {
            if (seen[n].kind == kind)
            {
                out = seen[n];
                seen.erase(seen.begin() + static_cast<long>(n));
                return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}
}

int main()
{
    char folder[] = "/tmp/online_session_test_XXXXXX";
    if (mkdtemp(folder) == nullptr)
    {
        std::printf("no temp folder\n");
        return 2;
    }
    UseFolder(folder);

    // The username: none at first, checked, kept across a restart
    CHECK(Username().empty());
    std::string problem;
    CHECK(!SetUsername("", problem) && !problem.empty());
    CHECK(!SetUsername("NineChars!", problem));
    CHECK(Username().empty());
    CHECK(SetUsername("Kevin", problem) && problem.empty());
    UseFolder(folder);
    CHECK(Username() == "Kevin");

    // Servers: the PS2 one first and always; added ones kept, no duplicates, bad addresses refused
    ServerEntry added;
    CHECK(Servers().size() == 1 && !Servers()[0].directory && Servers()[0].address == "208.72.237.31");
    CHECK(AddServer("play.example.com", added, problem) && added.port == DirectoryPort && added.saved);
    CHECK(AddServer("192.168.1.20:9000", added, problem) && added.port == 9000);
    CHECK(AddServer("192.168.1.20:9000", added, problem));
    CHECK(Servers().size() == 3);
    CHECK(!AddServer("", added, problem) && !problem.empty());
    CHECK(!AddServer("bad address", added, problem));
    CHECK(!AddServer("host:99999", added, problem));
    CHECK(!AddServer("host:", added, problem));
    CHECK(!AddServer("-host", added, problem));
    UseFolder(folder);
    CHECK(Servers().size() == 3 && Servers()[2].port == 9000);
    RemoveServer(Servers()[1]);
    CHECK(Servers().size() == 2);
    RemoveServer(Servers()[1]);
    CHECK(Servers().size() == 1);

    // A server of our own with its own lobby and game ports (the game's own screens log into them): read from the file, kept when the file is saved again,
    // and a line from before the ports existed has the disc's own (0)
    {
        std::ofstream(std::string(folder) + "/online.txt") << "username=Kevin\nserver=Mine|play.example.com|8700|0|0|18200|18590\nserver=Old|old.example.com|8700|0|0\n";
        UseFolder(folder);
        CHECK(Servers().size() == 3 && Servers()[1].lobbyPort == 18200 && Servers()[1].gamePort == 18590 && Servers()[2].lobbyPort == 0 && Servers()[2].gamePort == 0);
        SetFavourite(Servers()[1], true);
        UseFolder(folder);
        CHECK(Servers()[1].lobbyPort == 18200 && Servers()[1].gamePort == 18590);
        RemoveServer(Servers()[2]);
        RemoveServer(Servers()[1]);
        CHECK(Servers().size() == 1);
    }

    // Rule sets: saved by name, replaced, kept across a restart, bad names refused, deleted
    HostRules gentle;
    gentle.virus = 1;
    gentle.damage = 0;
    CHECK(RuleSets().empty());
    CHECK(SaveRuleSet("Gentle", gentle, problem));
    HostRules hard;
    hard.virus = 4;
    hard.time = 4;
    CHECK(SaveRuleSet("Hard night", hard, problem));
    gentle.bite = 0;
    CHECK(SaveRuleSet("Gentle", gentle, problem) && RuleSets().size() == 2);
    CHECK(!SaveRuleSet("", gentle, problem) && !problem.empty());
    CHECK(!SaveRuleSet("a|b", gentle, problem));
    CHECK(!SaveRuleSet("a=b", gentle, problem));
    CHECK(!SaveRuleSet("seventeen letters!", gentle, problem));
    UseFolder(folder);
    CHECK(RuleSets().size() == 2 && RuleSets()[0].name == "Gentle" && RuleSets()[0].rules == gentle && RuleSets()[1].rules == hard);
    CHECK(Username() == "Kevin" && Servers().size() == 1);   // (the rule sets share the file with the name and servers)
    DeleteRuleSet("Gentle");
    CHECK(RuleSets().size() == 1 && RuleSets()[0].name == "Hard night");
    DeleteRuleSet("Hard night");
    CHECK(RuleSets().empty());

    Server server;
    ServerOptions options;
    options.name = "Test server";
    options.admin = true;
    CHECK(server.Start(0, true, options));
    ServerEntry local;
    local.name = "Local";
    local.address = "127.0.0.1";
    local.port = server.Port();
    int deadPort = 0;
    const SocketHandle held = Listen(deadPort, true);
    Close(held);
    ServerEntry dead;
    dead.name = "Dead";
    dead.address = "127.0.0.1";
    dead.port = deadPort;

    // A room by one session, joined by another
    RoomSession host, joiner;
    Room room;
    room.name = "Zoo run";
    room.scenario = 1;
    room.maxPlayers = 3;
    room.rules.virus = 4;
    std::vector<Event> hostSeen, joinSeen;
    host.Host(local, Game::File2, room, "");
    Event event;
    CHECK(WaitFor(host, Event::Hosted, event, hostSeen));
    CHECK(event.room.name == "Zoo run" && event.room.host == "Kevin" && event.room.rules.virus == 4 && event.room.players == 1);

    // The browser lists it, and a dead server fails with words
    Browser browser;
    browser.Refresh(Game::File2, {Ps2Server(), local, dead});
    for (int i = 0; i < 100 && browser.Busy(); i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    const std::vector<ServerRooms> lists = browser.Snapshot();
    CHECK(lists.size() == 3 && lists[0].state == Load::Loaded && lists[0].rooms.empty());
    CHECK(lists[1].state == Load::Loaded && lists[1].serverName == "Test server" && lists[1].rooms.size() == 1);
    CHECK(lists[2].state == Load::Failed && !lists[2].error.empty());

    // A server announcing itself on the local network turns up in the lists without being on the player's list
    {
        int lanPort = 0;
        const SocketHandle probe = ListenUdp(lanPort, true, true);
        Close(probe);
        Server announcing;
        ServerOptions lan;
        lan.name = "Found on the network";
        lan.announce = true;
        lan.announceTarget = "127.0.0.1";
        lan.announcePort = lanPort;
        CHECK(announcing.Start(0, true, lan));
        Browser around;
        around.Refresh(Game::File2, {Ps2Server()}, lanPort);
        for (int i = 0; i < 100 && around.Busy(); i++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        const std::vector<ServerRooms> heard = around.Snapshot();
        CHECK(heard.size() == 2 && heard[1].server.lan && heard[1].state == Load::Loaded && heard[1].serverName == "Found on the network");
        CHECK(heard.size() == 2 && heard[1].server.port == announcing.Port());
    }

    // Joining, the host's rules arriving, chat, start
    SetUsername("Mark", problem);   // (the server keeps two players of one name out of a room)
    joiner.Join(local, Game::File2, lists[1].rooms[0].id, "");
    CHECK(WaitFor(joiner, Event::Joined, event, joinSeen));
    SetUsername("Kevin", problem);
    CHECK(event.room.players == 2 && event.room.rules.virus == 4);
    CHECK(WaitFor(host, Event::Updated, event, hostSeen) && event.room.players == 2);
    HostRules changed;
    changed.virus = 1;
    changed.damage = 5;
    host.SetRules(changed, "Gentle");
    CHECK(WaitFor(joiner, Event::Updated, event, joinSeen));
    for (int i = 0; i < 5 && event.room.rules.virus != 1; i++)
    {
        WaitFor(joiner, Event::Updated, event, joinSeen);
    }
    CHECK(event.room.rules == changed && event.room.ruleSet == "Gentle");
    joiner.Say("ready");
    CHECK(WaitFor(host, Event::Chat, event, hostSeen) && event.text == "ready" && event.from == "Mark");
    host.Start();
    CHECK(WaitFor(joiner, Event::Started, event, joinSeen));
    CHECK(event.rules == changed && !event.original && event.room.scenario == 1);

    // The host leaving closes the room for the joiner
    host.Leave();
    CHECK(WaitFor(joiner, Event::Closed, event, joinSeen));

    // A refused request comes back as words
    RoomSession late;
    std::vector<Event> lateSeen;
    late.Join(local, Game::File2, "r99", "");
    CHECK(WaitFor(late, Event::Failed, event, lateSeen) && event.text == "The room is gone");
    RoomSession nowhere;
    std::vector<Event> nowhereSeen;
    nowhere.Join(dead, Game::File2, "r1", "");
    CHECK(WaitFor(nowhere, Event::Failed, event, nowhereSeen) && !event.text.empty());

    // What was asked of a room that is gone does not reach the next one. A START and a line of chat were asked for after the connection had ended (nothing
    // was there to send them); the next room this session hosts is not started the moment it is made, and nothing of the old room is told to its screen
    late.Start();
    late.Say("for the old room");
    Room next;
    next.name = "Next run";
    next.scenario = 2;
    next.maxPlayers = 2;
    lateSeen.clear();
    late.Host(local, Game::File2, next, "");
    CHECK(WaitFor(late, Event::Hosted, event, lateSeen) && event.room.name == "Next run");
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    for (const Event& seen : late.Poll())
    {
        lateSeen.push_back(seen);
    }
    for (const Event& seen : lateSeen)
    {
        CHECK(seen.kind != Event::Started && seen.kind != Event::Chat && seen.kind != Event::Failed && seen.kind != Event::Closed);
    }
    RoomSession second;
    std::vector<Event> secondSeen;
    SetUsername("Mark", problem);
    second.Join(local, Game::File2, event.room.id, "");
    CHECK(WaitFor(second, Event::Joined, event, secondSeen));   // (a room that had started would refuse him)
    SetUsername("Kevin", problem);

    std::remove((std::string(folder) + "/online.txt").c_str());
    rmdir(folder);
    if (g_failures == 0)
    {
        std::printf("online_session_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
