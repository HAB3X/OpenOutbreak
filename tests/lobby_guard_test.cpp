// What the lobby (src/lobby_server.h) does with clients that do not play fair: a slot that is taken, numbers that do not exist, a scenario no game has, texts far
// too long, a session's eight digits used by someone without its secret, connections that never log in, a player who stops reading, a player who comes back after a
// drop, and what is forgotten when a match is over. No disc needed.
#include "lobby_player.h"

#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

using namespace Lobby;
using Lobby::Test::Player;
using Lobby::Test::Text;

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
using Clock = std::chrono::steady_clock;
long long Since(Clock::time_point start) { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count(); }

template <typename Ready> bool WaitFor(Ready ready, int milliseconds = 3000)
{
    const auto start = Clock::now();
    while (!ready() && Since(start) < milliseconds)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return ready();
}

// A player logged in and standing in room 1 of area 1
bool Enter(Player& p, int port, const char* name)
{
    Frame f;
    return p.Login(port, name) && p.Ask(Cmd::AreaSelect, {0, 1}, f) && !f.error && p.Ask(Cmd::RoomEnter, {0, 1}, f) && !f.error;
}

bool Join(Player& p, uint8_t slot, Frame& f)
{
    const uint16_t id = 900;
    Bytes join = {0, slot};
    PutBytes(join, Pack("", id));
    p.Send(Query, Cmd::SlotJoin, join, id);
    return p.Expect(Cmd::SlotJoin, f) && !f.error;
}

// A control connection's hello for a session, with the secret it has (or none); the answer in `answer`. False when the lobby closed the connection instead
bool Hello(Player& control, int port, const std::string& session, const Bytes& token, Frame& answer, bool bare = false)
{
    Frame login;
    if (!control.Connect(port) || !control.Expect(Cmd::Login, login))
    {
        return false;
    }
    control.Send(Query, Cmd::Hello, bare ? Bytes(session.begin(), session.end()) : HelloPayload(session, 0, token));
    return control.Expect(Cmd::Hello, answer);
}

bool Closed(Player& p)
{
    for (int n = 0; n < 40; n++)
    {
        if (p.Gone())
        {
            return true;
        }
    }
    return false;
}
}

int main()
{
    Settings settings;
    settings.extras = true;
    settings.loginMs = 600;

    // --- a slot belongs to the player who made it; numbers that do not exist are refused and make nothing; a scenario no game has is not passed on ---
    {
        Server server;
        CHECK(server.Start(0, true, settings));
        Player host, thief, guest;
        CHECK(Enter(host, server.Port(), "Kevin") && Enter(thief, server.Port(), "Thief") && Enter(guest, server.Port(), "Mark"));
        Frame f;
        CHECK(host.Ask(Cmd::SlotCreate, {0, 3}, f) && !f.error);
        CHECK(host.Ask(Cmd::SelectScenario, {0, 0x11, 0, 2}, f));
        CHECK(host.Ask(Cmd::Unknown6504, {1}, f));

        // M1: the slot is the host's while he makes it, has it open or plays in it
        CHECK(thief.Ask(Cmd::SlotCreate, {0, 3}, f) && f.error && Text(f, 0).find("slot is in use") != std::string::npos);
        CHECK(thief.Ask(Cmd::SetRule, {2, 3}, f));        // (he is in no slot: nothing changes)
        CHECK(host.Ask(Cmd::RuleValue, {0, 3, 2}, f) && f.payload[1] == 1);
        {
            const std::vector<SlotView> slots = server.Slots();
            CHECK(slots.size() == 1 && slots[0].slot == 3 && slots[0].players == 1 && slots[0].members[0] == host.m_handle);
        }
        // A player who makes a second game leaves his first: no slot is left listed with nobody in it
        CHECK(thief.Ask(Cmd::SlotCreate, {0, 5}, f) && !f.error);
        CHECK(thief.Ask(Cmd::SlotCreate, {0, 6}, f) && !f.error);
        {
            const std::vector<SlotView> slots = server.Slots();
            CHECK(slots.size() == 2 && slots[0].slot == 3 && slots[1].slot == 6);
        }
        CHECK(thief.Ask(Cmd::SlotCancel, {}, f));

        // M2: areas, rooms and slots that do not exist. Slot 150 of room 1 is not slot 50 of room 2, and asking about sixty thousand slots keeps none
        CHECK(thief.Ask(Cmd::SlotCreate, {0, 150}, f) && f.error);
        CHECK(thief.Ask(Cmd::SlotCreate, {0, 0}, f) && f.error);
        CHECK(thief.Ask(Cmd::SlotCreate, {0, 21}, f) && f.error);
        CHECK(!Join(thief, 150, f) && f.error);
        const int kept = server.SlotsKept();
        for (int n = 0; n < 65536; n += 97)
        {
            CHECK(thief.Ask(Cmd::SlotStatus, {static_cast<uint8_t>(n >> 8), static_cast<uint8_t>(n)}, f) && (n >= 1 && n <= 20 ? true : f.payload[2] == 1));
            thief.Ask(Cmd::RuleCount, {static_cast<uint8_t>(n >> 8), static_cast<uint8_t>(n)}, f);
            thief.Ask(Cmd::SlotTimer, {static_cast<uint8_t>(n >> 8), static_cast<uint8_t>(n)}, f);
        }
        CHECK(server.SlotsKept() <= kept + 1 && server.SlotsKept() <= 20);
        {
            Player lost;
            CHECK(lost.Login(server.Port(), "Lost"));
            CHECK(lost.Ask(Cmd::AreaSelect, {0, 99}, f) && f.error);
            CHECK(lost.Ask(Cmd::AreaSelect, {0, 0}, f) && f.error);
            CHECK(lost.Ask(Cmd::RoomEnter, {0, 1}, f) && f.error);   // (in no area)
            CHECK(lost.Ask(Cmd::AreaSelect, {0, 1}, f) && !f.error);
            CHECK(lost.Ask(Cmd::RoomEnter, {0, 77}, f) && f.error);
            CHECK(lost.Ask(Cmd::RoomEnter, {0xFF, 0xFF}, f) && f.error);
            CHECK(lost.Ask(Cmd::SlotCreate, {0, 3}, f) && f.error);  // (in no room)
        }

        // M3: the scenario and type are numbers every joiner's game looks its tables up by. One no game has is not kept, and the joiner is told the last good one
        CHECK(guest.Ask(Cmd::SlotScenario, {0, 3}, f) && f.payload[3] == 0x11 && f.payload[5] == 2);
        CHECK(host.Ask(Cmd::SelectScenario, {0, 0x11, 0, 200}, f) && f.payload[5] == 2);
        CHECK(host.Ask(Cmd::SelectScenario, {0, 0xFF, 0, 3}, f) && f.payload[3] == 0x11 && f.payload[5] == 2);
        CHECK(host.Ask(Cmd::SelectScenario, {0, 0x11, 0, 12}, f) && f.payload[5] == 2);
        CHECK(guest.Ask(Cmd::SlotScenario, {0, 3}, f) && f.payload[3] == 0x11 && f.payload[5] == 2);
        CHECK(host.Ask(Cmd::SelectScenario, {0, 0x11, 0, 11}, f) && f.payload[5] == 11);
        CHECK(Join(guest, 3, f));
        CHECK(guest.Ask(Cmd::PlayerScore, {1}, f) && f.payload[2] == 11);
        CHECK(server.Slots()[0].scenario == 11);

        // Texts far longer than any screen types are cut before they are kept or told to another player's game; a rule's choice outside its list is not taken
        {
            const uint16_t id = 600;
            host.Send(Query, Cmd::SlotName, Pack(std::string(5000, 'A'), id), id);
            CHECK(host.Expect(Cmd::SlotName, f));
            CHECK(guest.Ask(Cmd::SlotTitle, {0, 3}, f) && Text(f, 0) == std::string(64, 'A'));
            host.Send(Broadcast, Cmd::ChatIn, Pack(std::string(9000, 'c'), id + 1), id + 1);
            Frame chat;
            CHECK(guest.Expect(Cmd::ChatOut, chat) && chat.payload.size() < 700);
            CHECK(host.Ask(Cmd::SetRule, {2, 99}, f));
            CHECK(host.Ask(Cmd::SetRule, {99, 1}, f));
            CHECK(guest.Ask(Cmd::RuleValue, {0, 3, 2}, f) && f.payload[1] == 1);
        }
        // A handle another player has is not given to a second one
        {
            Player twin;
            Frame h;
            CHECK(twin.Login(server.Port(), "Twin"));
            const uint16_t id = 650;
            Bytes choice;
            PutBytes(choice, Pack(host.m_handle, id));
            PutBytes(choice, Pack(std::string(300, 'n'), id));
            twin.Send(Query, Cmd::SelectHandle, choice, id);
            CHECK(twin.Expect(Cmd::SelectHandle, h) && std::string(h.payload.begin() + 2, h.payload.end()) == twin.m_handle && twin.m_handle != host.m_handle);
        }
        // Frames that are no frames close the connection and nothing else
        {
            Player junk;
            CHECK(junk.Connect(server.Port()));
            junk.SendRaw(std::string(64, '\x7F'));
            CHECK(Closed(junk));
            Player half;
            Frame q;
            CHECK(half.Connect(server.Port()) && half.Expect(Cmd::Login, q));
            half.SendRaw(std::string("\x81\x02\x61\x01\x00", 5));   // five bytes of a login, and no more
            const auto start = Clock::now();
            CHECK(Closed(half) && Since(start) >= 300);              // closed when its time to log in is up
        }
        CHECK(server.Clients() == 3 || server.Clients() == 4);
        CHECK(host.Ask(Cmd::SlotPlayers, {0, 3}, f) && f.payload[3] == 2);   // (the room went on through all of it)
        server.Stop();
    }

    // --- M4: a session's eight digits are not enough to speak for it ---
    {
        Server server;
        CHECK(server.Start(0, true, settings));
        Player host;
        CHECK(Enter(host, server.Port(), "Kevin"));
        const std::string session = host.Session();
        Frame a;
        // The game's own control connection is given the session's secret
        Player control;
        CHECK(Hello(control, server.Port(), session, {}, a) && !a.error && a.payload.size() == 1 + TokenBytes && a.payload[0] == 1);
        const Bytes token(a.payload.begin() + 1, a.payload.end());
        CHECK(token != Bytes(TokenBytes, 0));
        // Someone who knows (or guessed) the digits says hello for it: refused, with or without a made-up secret, and he can publish no rules for it
        Player guesser, liar, old;
        CHECK(Hello(guesser, server.Port(), session, {}, a) && a.error);
        CHECK(Hello(liar, server.Port(), session, Bytes(TokenBytes, 7), a) && a.error);
        CHECK(Hello(old, server.Port(), session, {}, a, true) && a.error);   // (the hello of an older build: the digits alone)
        CHECK(Closed(guesser) && Closed(liar));
        guesser.Send(Query, Cmd::PublishRules, {9, 9, 9});
        // The real control connection still speaks for it
        CHECK(control.Ask(Cmd::PublishRules, {1, 2, 3}, a) && a.payload == Bytes{1});
        // The game's control connection drops and comes back with the secret: it is taken, and the one it had is closed
        Player back;
        CHECK(Hello(back, server.Port(), session, token, a) && !a.error && Bytes(a.payload.begin() + 1, a.payload.end()) == token);
        CHECK(Closed(control));
        CHECK(back.Ask(Cmd::ReadyMark, {1}, a));
        // A hello that names no session, or is no hello
        Player nonsense, wrongSize;
        CHECK(!Hello(nonsense, server.Port(), "12ab56!8", {}, a) || a.error);
        CHECK(!Hello(wrongSize, server.Port(), "123", {}, a, true) || a.error);
        // What the relay is told of the session: nothing before its game starts
        CHECK(server.SeatForSession(session).game == 0);
        CHECK(server.SeatForSession("99999999").game == 0);
        server.Stop();
    }

    // --- an address that keeps being refused is not listened to for a while ---
    {
        Settings strict = settings;
        strict.failuresAllowed = 3;
        strict.refuseMs = 800;
        Server server;
        CHECK(server.Start(0, true, strict));
        Player host, control;
        Frame a;
        CHECK(Enter(host, server.Port(), "Kevin") && Hello(control, server.Port(), host.Session(), {}, a) && !a.error);
        for (int n = 0; n < 3; n++)
        {
            Player guesser;
            CHECK(Hello(guesser, server.Port(), host.Session(), Bytes(TokenBytes, static_cast<uint8_t>(n)), a) && a.error);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        Player refused;
        CHECK(!Hello(refused, server.Port(), host.Session(), {}, a));   // closed on arrival: not even the lobby's first question comes
        CHECK(host.Ask(Cmd::AreaCount, {}, a));                          // (those already in are not touched)
        std::this_thread::sleep_for(std::chrono::milliseconds(900));
        Player later;
        CHECK(later.Login(server.Port(), "Later"));
        server.Stop();
    }

    // --- H1: connections that never log in. No more than the limit stand, each is closed when its time is up, and players get in and are answered meanwhile ---
    {
        Settings small = settings;
        small.maxConnections = 12;
        small.maxPerAddress = 12;
        small.loginMs = 500;
        Server server;
        CHECK(server.Start(0, true, small));
        Player early;
        CHECK(Enter(early, server.Port(), "Early"));
        std::vector<Online::SocketHandle> flood;
        for (int n = 0; n < 300; n++)
        {
            std::string error;
            flood.push_back(Online::Connect("127.0.0.1", server.Port(), 1000, error));
        }
        Frame f;
        const auto asked = Clock::now();
        CHECK(early.Ask(Cmd::AreaCount, {}, f) && Since(asked) < 500);
        CHECK(server.Clients() == 1);
        std::this_thread::sleep_for(std::chrono::milliseconds(900));   // (the flood's time to log in is up)
        Player late;
        CHECK(Enter(late, server.Port(), "Late"));
        CHECK(server.Clients() == 2);
        for (const Online::SocketHandle s : flood)
        {
            Online::Close(s);
        }
        const auto stopping = Clock::now();
        server.Stop();
        CHECK(Since(stopping) < 1000);
    }

    // --- H2: a player who stops reading. The others are answered as before, he is dropped, and the stop does not wait for anybody ---
    {
        Server server;
        CHECK(server.Start(0, true, settings));
        Player talker, listener, stuck;
        CHECK(Enter(talker, server.Port(), "Talker") && Enter(listener, server.Port(), "Listener") && Enter(stuck, server.Port(), "Stuck"));
        Frame f;
        CHECK(talker.Ask(Cmd::SlotLeaveList, {}, f) && listener.Ask(Cmd::SlotLeaveList, {}, f) && stuck.Ask(Cmd::SlotLeaveList, {}, f));   // all three in the area's chat
        // `stuck` reads nothing from here on. The talker's chat goes to everyone in the area: megabytes of it
        const auto start = Clock::now();
        long long slowest = 0;
        for (int n = 0; n < 60000 && server.Clients() == 3; n++)
        {
            const uint16_t id = static_cast<uint16_t>(1000 + n);
            talker.Send(Broadcast, Cmd::ChatIn, Pack(std::string(500, 'c'), id), id);
            if (n % 100 == 0)
            {
                const auto asked = Clock::now();
                CHECK(listener.Ask(Cmd::AreaCount, {}, f));
                slowest = std::max(slowest, Since(asked));
                listener.m_seen.clear();
                talker.Drain();
            }
        }
        CHECK(WaitFor([&] { return server.Clients() == 2; }, 15000));
        CHECK(slowest < 1000);
        // (it was he who was dropped: once what was already on its way to him is read, his connection is found closed)
        bool gone = false;
        for (int n = 0; n < 5000 && !gone; n++)
        {
            gone = stuck.Gone();
        }
        CHECK(gone);
        CHECK(talker.Ask(Cmd::AreaCount, {}, f));
        std::printf("a player who stopped reading was dropped after %lld ms; the slowest answer to another player meanwhile took %lld ms\n", Since(start), slowest);
        CHECK(listener.Ask(Cmd::AreaCount, {}, f));
        const auto stopping = Clock::now();
        server.Stop();
        CHECK(Since(stopping) < 1000);
    }

    // --- item 14: a player who comes back after a drop. His old connection is closed in his favour at once, and he is in the lobby again ---
    {
        Server server;
        CHECK(server.Start(0, true, settings));
        Player first, other;
        CHECK(Enter(first, server.Port(), "Kevin") && Enter(other, server.Port(), "Mark"));
        Frame f;
        CHECK(first.Ask(Cmd::SlotCreate, {0, 2}, f) && first.Ask(Cmd::Unknown6504, {1}, f));
        CHECK(server.Clients() == 2 && server.Slots().size() == 1);
        // (his line died without a word: the old connection still stands on the server's side. The game logs in again with the session it has)
        Player again;
        CHECK(again.LoginAs(server.Port(), "Kevin", first));
        CHECK(server.Clients() == 2);
        CHECK(Closed(first));
        CHECK(server.Slots().empty());            // the game he was making went with the old connection, as when a host leaves
        CHECK(other.Expect(Cmd::SlotStatus, f));  // and the room was told
        CHECK(again.Ask(Cmd::AreaSelect, {0, 1}, f) && again.Ask(Cmd::RoomEnter, {0, 1}, f) && again.Ask(Cmd::SlotCreate, {0, 2}, f) && !f.error);
        server.Stop();
    }

    // --- M10: a match that is over is forgotten ---
    {
        Settings quick = settings;
        quick.gameDialMs = 300;
        quick.startHoldMs = 200;
        Server server;
        CHECK(server.Start(0, true, quick));
        CHECK(server.SessionsKept() == 0);
        std::string hostSession;
        for (int round = 0; round < 3; round++)
        {
            Player host, guest;
            CHECK(Enter(host, server.Port(), "Kevin") && Enter(guest, server.Port(), "Mark"));
            hostSession = host.Session();
            Frame f;
            CHECK(host.Ask(Cmd::SlotCreate, {0, 1}, f) && host.Ask(Cmd::Unknown6504, {1}, f) && Join(guest, 1, f));
            host.Send(Broadcast, Cmd::StartGame, {});
            CHECK(host.Expect(Cmd::GetReady, f) && guest.Expect(Cmd::GetReady, f));
            CHECK(server.GameForSession(hostSession) == round + 1 && server.SessionsKept() >= 2);
            if (round == 0)
            {
                // The relay asks for the seats (the players dialled the game server) and later says the game is over
                const RelaySeat seat = server.SeatForSession(hostSession);
                CHECK(seat.game == 1 && seat.address == "127.0.0.1" && !seat.proof);
                server.SeatForSession(guest.Session());
            }
        }
        // Round 1's players have gone and its relay said nothing yet: the sessions are kept for it
        CHECK(server.SlotsKept() <= 1);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        CHECK(server.SessionsKept() >= 2);
        server.ForgetGame(1);
        // Rounds 2 and 3 never dialled the game server: forgotten by themselves once the time to dial is up (the lobby looks every five seconds)
        CHECK(WaitFor([&] { return server.SessionsKept() == 0; }, 8000));
        CHECK(server.GameForSession(hostSession) == 0 && server.Clients() == 0);
        server.Stop();
    }

    std::printf(g_failures == 0 ? "lobby_guard_test: ok\n" : "lobby_guard_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
