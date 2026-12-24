// A game of ours' control connection (src/online_control.h) against our lobby (src/lobby_server.h): hello makes the game one of ours, the host's custom settings
// reach the lobby, and the rules the game plays by come back when the host starts it
#include "lobby_player.h"
#include "lobby_server.h"
#include "online_control.h"

#include <chrono>
#include <cstdio>
#include <thread>

using namespace Lobby;
using Lobby::Test::Player;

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

static bool WaitFor(bool (*ready)())
{
    for (int i = 0; i < 100 && !ready(); i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return ready();
}

static bool TakeRules(OnlineControl::PlayRules& rules)
{
    for (int i = 0; i < 100; i++)
    {
        if (OnlineControl::Take(rules))
        {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

int main()
{
    Server server;
    Settings settings;
    settings.extras = true;
    CHECK(server.Start(0, true, settings));
    Player host, guest;
    CHECK(host.Login(server.Port(), "Kevin") && guest.Login(server.Port(), "Mark"));

    // The control connection is opened before the lobby is dialled by the game in a real run; here the lobby is up already. It says hello once it has heard of the game's login
    OnlineControl::Open("127.0.0.1", server.Port());
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    CHECK(!OnlineControl::Connected());   // (no login yet: no hello)
    OnlineControl::Feed(true, host.SentLogin());
    CHECK(WaitFor([] { return OnlineControl::Connected(); }));
    const std::vector<int> custom = {4, 2, 2, 2, 6, 3, 2, 3, 5, 3, 2, 1, 7};
    OnlineControl::Publish(custom);

    Frame g;
    CHECK(host.Ask(Cmd::AreaSelect, {0, 2}, g) && guest.Ask(Cmd::AreaSelect, {0, 2}, g));
    CHECK(host.Ask(Cmd::RoomEnter, {0, 1}, g) && guest.Ask(Cmd::RoomEnter, {0, 1}, g));
    CHECK(host.Ask(Cmd::SlotCreate, {0, 4}, g));
    CHECK(host.Ask(Cmd::SetRule, {4, 4}, g));   // the rule set: custom
    CHECK(host.Ask(Cmd::Unknown6504, {1}, g));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));   // (the published settings reach the lobby)
    {
        const uint16_t id = 44;
        Bytes join = {0, 4};
        PutBytes(join, Pack("", id));
        guest.Send(Query, Cmd::SlotJoin, join, id);
        CHECK(guest.Expect(Cmd::SlotJoin, g) && !g.error);
    }
    // The ready marks: the host's mark and who is in the slot reach his control connection
    for (int i = 0; i < 100 && OnlineControl::Marks().size() < 2; i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    {
        std::vector<OnlineControl::Mark> marks = OnlineControl::Marks();
        CHECK(marks.size() == 2 && !marks[0].ready && !marks[1].ready && marks[0].name == "Kevin" && marks[1].name == "Mark");
        OnlineControl::SetReady(true);
        for (int i = 0; i < 100 && !(OnlineControl::Marks().size() == 2 && OnlineControl::Marks()[0].ready); i++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        marks = OnlineControl::Marks();
        CHECK(marks.size() == 2 && marks[0].ready && !marks[1].ready && marks[0].player == 1 && marks[1].player == 2);
        OnlineControl::SetReady(false);
        for (int i = 0; i < 100 && OnlineControl::Marks().size() == 2 && OnlineControl::Marks()[0].ready; i++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        CHECK(!OnlineControl::Marks()[0].ready);
        OnlineControl::SetReady(true);   // (a mark is not kept once the game starts)
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
    // The guest says hello on a logged-in connection (one of ours, but with no control connection of its own here): the host's game is the one told
    CHECK(guest.Ask(HelloCommand, {}, g));
    host.Send(Broadcast, Cmd::StartGame, {});
    OnlineControl::PlayRules rules;
    CHECK(TakeRules(rules));
    CHECK(rules.mode == PlayCustom && rules.custom == custom && !rules.aiPartners);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    CHECK(OnlineControl::Marks().size() == 2 && !OnlineControl::Marks()[0].ready);   // (starting the game clears the marks, and the list is told again)

    // The lobby gave this game's session a secret when it answered the hello: 128 bits of it
    const Bytes token = OnlineControl::Token();
    CHECK(token.size() == TokenBytes && token != Bytes(TokenBytes, 0));
    CHECK(!server.SeatForSession(host.Session()).proof && server.SeatForSession(host.Session()).token == token);
    // Somebody else who says hello for the session (he knows its eight digits) is refused: he has not the secret
    {
        Player stranger;
        Frame q, a;
        CHECK(stranger.Connect(server.Port()) && stranger.Expect(Cmd::Login, q));
        const std::string session = host.Session();
        stranger.Send(Query, Cmd::Hello, Bytes(session.begin(), session.end()));
        CHECK(stranger.Expect(Cmd::Hello, a) && a.error);
        CHECK(OnlineControl::Connected());
    }

    // Item 14: the lobby goes away and comes back (the host's router restarted). The control connection is made again by itself, says hello again, and what was
    // published is sent again: the game's extras work as before without the player doing anything
    {
        const int port = server.Port();
        server.Stop();
        CHECK(WaitFor([] { return !OnlineControl::Connected(); }));
        CHECK(server.Start(port, true, settings));
        Player hostAgain;
        CHECK(hostAgain.LoginAs(server.Port(), "Kevin", host));
        CHECK(WaitFor([] { return OnlineControl::Connected(); }));
        Frame a;
        CHECK(hostAgain.Ask(Cmd::AreaSelect, {0, 2}, a) && hostAgain.Ask(Cmd::RoomEnter, {0, 1}, a) && hostAgain.Ask(Cmd::SlotCreate, {0, 4}, a) &&
              hostAgain.Ask(Cmd::SetRule, {4, 4}, a) && hostAgain.Ask(Cmd::Unknown6504, {1}, a));
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        hostAgain.Send(Broadcast, Cmd::StartGame, {});
        OnlineControl::PlayRules again;
        CHECK(TakeRules(again) && again.mode == PlayCustom && again.custom == custom);
        CHECK(OnlineControl::Token().size() == TokenBytes);
    }

    // Nothing is told twice, and a closed connection says nothing
    CHECK(!OnlineControl::Take(rules));
    OnlineControl::Close();
    CHECK(!OnlineControl::Connected());
    server.Stop();
    std::printf(g_failures == 0 ? "online_control_test: ok\n" : "online_control_test: failed\n");
    return g_failures == 0 ? 0 : 1;
}
