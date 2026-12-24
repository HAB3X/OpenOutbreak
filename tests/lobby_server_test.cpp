// The lobby server (src/lobby_server.h), driven the way a game's own network code drives it: two scripted clients on the loopback log in, choose an
// area and a room, one makes a game with rules and a password, the other joins it, they chat, and the host starts it. No disc needed.
#include "game_relay.h"
#include "lobby_player.h"
#include "lobby_server.h"
#include "online_socket.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

using namespace Lobby;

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

using Lobby::Test::Player;
using Lobby::Test::Text;

int main()
{
    // The wire's cipher: scrambling twice is the identity, and a text survives packing
    {
        Bytes data(300);
        for (size_t i = 0; i < data.size(); i++)
        {
            data[i] = static_cast<uint8_t>(i * 7);
        }
        Bytes copy = data;
        Scramble(copy.data(), copy.size(), 0x1234);
        CHECK(copy != data);
        Scramble(copy.data(), copy.size(), 0x1234);
        CHECK(copy == data);
        int used = 0;
        CHECK(Unpack(Pack("Room 1", 77), 0, 77, used) == "Room 1" && used == 10);
    }

    Server server;
    Settings settings;
    settings.motd = "hello";
    settings.startHoldMs = 700;
    CHECK(server.Start(0, true, settings));
    const int port = server.Port();

    Player host, guest;
    CHECK(host.Login(port, "Kevin"));
    CHECK(guest.Login(port, "Mark"));
    CHECK(server.Clients() == 2);
    CHECK(host.m_handle != guest.m_handle);   // (each player has an ID of his own)
    if (g_failures != 0)
    {
        std::printf("logins failed\n");
        return 1;
    }

    Frame f;
    // The start-up questions
    CHECK(host.Ask(Cmd::MessageOfTheDay, {}, f) && f.payload.size() == 3 + 5 && f.payload[0] == 1);
    CHECK(host.Ask(Cmd::CharacterStats, Bytes(4 + 0xD0, 0), f));
    CHECK(guest.Ask(Cmd::CharacterStats, Bytes(4 + 0xD0, 0), f));
    CHECK(host.Ask(Cmd::Rankings, {0, 5}, f) && f.payload.size() > 40);
    CHECK(host.Ask(Cmd::Unknown6881, {}, f));

    // Areas: seven, each with a name and a status
    CHECK(host.Ask(Cmd::AreaCount, {}, f) && f.payload[1] == 7);
    CHECK(host.Ask(Cmd::AreaName, {0, 2}, f) && Text(f, 0) == "Nightmare");
    CHECK(host.Ask(Cmd::AreaStatus, {0, 2}, f) && f.payload[2] == 3);
    CHECK(host.Ask(Cmd::AreaStatus, {0, 9}, f) && f.payload[2] == 0);
    CHECK(host.Ask(Cmd::AreaSelect, {0, 2}, f));
    CHECK(guest.Ask(Cmd::AreaSelect, {0, 2}, f));
    CHECK(host.Ask(Cmd::RoomCount, {}, f) && f.payload[1] == 6);
    CHECK(host.Ask(Cmd::RoomName, {0, 1}, f) && Text(f, 0) == "free");
    CHECK(host.Ask(Cmd::RoomStatus, {0, 1}, f) && f.payload[2] == 3);
    CHECK(host.Ask(Cmd::RoomStatus, {0, 2}, f) && f.payload[2] == 0);
    CHECK(host.Ask(Cmd::RoomEnter, {0, 1}, f));
    CHECK(guest.Ask(Cmd::RoomEnter, {0, 1}, f));
    CHECK(host.Ask(Cmd::SlotCount, {}, f) && f.payload[1] == 20);
    CHECK(host.Ask(Cmd::SlotStatus, {0, 3}, f) && f.payload[2] == 1);

    // The host makes a game in slot 3: rules of the area (Nightmare has the nightmare rule), a title, a scenario, a password
    CHECK(host.Ask(Cmd::SlotCreate, {0, 3}, f));
    CHECK(host.Ask(Cmd::RuleCount, {0, 3}, f) && f.payload[0] == 4);
    CHECK(host.Ask(Cmd::RuleName, {0, 3, 3}, f) && f.payload.size() > 3 && f.payload[0] == 3);
    CHECK(host.Ask(Cmd::RuleChoiceCount, {0, 3, 0}, f) && f.payload[1] == 3);
    CHECK(host.Ask(Cmd::RuleAttributes, {0, 3, 3}, f) && f.payload[1] == 0);  // nightmare is fixed here
    CHECK(host.Ask(Cmd::RuleAttributes, {0, 3, 2}, f) && f.payload[1] == 1);  // the difficulty can be chosen
    CHECK(host.Ask(Cmd::SetRule, {2, 2}, f));                                   // hard
    CHECK(host.Ask(Cmd::SetRule, {0, 1}, f));                                   // three players
    CHECK(host.Ask(Cmd::SelectScenario, {0, 0x11, 0, 2}, f));
    {
        const uint16_t id = 500;
        host.Send(Query, Cmd::SlotName, Pack("Hive run", id), id);
        CHECK(host.Expect(Cmd::SlotName, f));
        host.Send(Query, Cmd::SlotSetPassword, Pack("pw1", id + 1), id + 1);
        CHECK(host.Expect(Cmd::SlotSetPassword, f));
    }
    CHECK(host.Ask(Cmd::Unknown6504, {1}, f));
    // The guest, in the room, was told as it happened
    CHECK(guest.Ask(Cmd::SlotStatus, {0, 3}, f) && f.payload[2] == 3);
    CHECK(guest.Ask(Cmd::SlotTitle, {0, 3}, f) && Text(f, 0) == "Hive run");
    CHECK(guest.Ask(Cmd::SlotScenario, {0, 3}, f) && f.payload[3] == 0x11 && f.payload[5] == 2);
    CHECK(guest.Ask(Cmd::SlotPassword, {0, 3}, f) && f.payload[2] == 1);
    CHECK(guest.Ask(Cmd::SlotPlayers, {0, 3}, f) && f.payload[3] == 1 && f.payload[7] == 3);
    CHECK(guest.Saw(Cmd::SlotStatus));
    CHECK(guest.Ask(Cmd::RuleValue, {0, 3, 2}, f) && f.payload[1] == 2);

    // A wrong password is refused with the game's own message, the right one lets the guest in
    {
        const uint16_t id = 700;
        Bytes join = {0, 3};
        PutBytes(join, Pack("nope", id));
        guest.Send(Query, Cmd::SlotJoin, join, id);
        CHECK(guest.Expect(Cmd::SlotJoin, f) && f.error);
        Bytes right = {0, 3};
        PutBytes(right, Pack("pw1", id + 1));
        guest.Send(Query, Cmd::SlotJoin, right, id + 1);
        CHECK(guest.Expect(Cmd::SlotJoin, f) && !f.error && f.payload.size() == 2 && f.payload[1] == 3);
    }
    CHECK(host.Expect(Cmd::PlayerJoined, f));
    CHECK(host.Ask(Cmd::PlayerStats, {0, 3}, f) && f.payload[3] == 2);
    CHECK(guest.Ask(Cmd::PlayerNumber, {}, f) && f.payload[0] == 2);
    CHECK(host.Ask(Cmd::PlayerCount, {}, f) && f.payload[0] == 2);

    // Chat in the game's room: both hear it, with the sender's handle
    {
        const uint16_t id = 900;
        host.Send(Broadcast, Cmd::ChatIn, Pack("ready?", id), id);
        CHECK(guest.Expect(Cmd::ChatOut, f));
        CHECK(f.payload.size() > 10 && std::string(f.payload.begin() + 2, f.payload.begin() + 8) == host.m_handle);
        CHECK(host.Expect(Cmd::ChatOut, f));
    }

    // The start-up data (File 2: the area records twice and a short empty piece): sizes first, then parts, each a blob with its own length in front
    {
        Frame g;
        CHECK(host.Ask(Cmd::Unknown6881, {}, g) && g.payload == Bytes({3, 0, 0, 2, 0x5D, 0, 0, 0, 4, 0, 0, 2, 0x5D}));
        CHECK(host.Ask(Cmd::Unknown6882, {0, 0, 0, 0, 0, 0, 0, 2, 0x5D}, g));
        CHECK(g.payload.size() == 1 + 4 + 4 + 2 + 0x25D && g.payload[0] == 0 && Get16(g.payload, 9) == 0x25D);
        const size_t table = 11;
        // a record of 0x3C bytes a class (area number from 1): the characters allowed in byte 3, the scenarios by records at 0x14 and for everybody at 0x18
        CHECK(g.payload[table + 3] == 0xFF);
        CHECK(g.payload[table + 0x14] == 0xFF && g.payload[table + 0x15] == 0x07 && g.payload[table + 0x18] == 0 && g.payload[table + 0x19] == 0);   // Free Area: all eleven, by records
        const size_t elimination = table + 5 * 0x3C, showdown = table + 6 * 0x3C;
        CHECK(g.payload[elimination + 0x14] == 0xE0 && g.payload[elimination + 0x18] == 0xE0);                                                   // scenarios 6 to 8, for everybody
        CHECK(g.payload[showdown + 0x14] == 0x00 && g.payload[showdown + 0x15] == 0x07 && g.payload[showdown + 0x19] == 0x07);                   // 9 to 11
        // a part from the middle: the length is the part's
        CHECK(host.Ask(Cmd::Unknown6882, {2, 0, 0, 0, 0x3C, 0, 0, 0, 0x10}, g) && g.payload.size() == 1 + 4 + 4 + 2 + 0x10 && g.payload[0] == 2 && Get16(g.payload, 9) == 0x10 &&
              g.payload[11 + 3] == 0xFF);
    }

    // Event data: one player's game talks to another's through the server (a host's answer to a player who wants to enter is one); the recipient hears it with the sender's
    // handle, the sender is told the recipient's
    {
        const uint16_t id = 55;
        Bytes event = Pack(guest.m_handle, id);
        const std::string data("\x01\x00\x02\x03", 4);
        const Bytes packed = Pack(data, id);
        event.insert(event.end(), packed.begin(), packed.end());
        host.Send(Query, Cmd::EventData, event, id);
        Frame told, answer;
        CHECK(host.Expect(Cmd::EventData, answer) && answer.payload.size() == 8 && std::string(answer.payload.begin() + 2, answer.payload.end()) == guest.m_handle);
        CHECK(guest.Expect(Cmd::EventDataOut, told));
        CHECK(told.payload.size() == 2 + 6 + 2 + 4 && std::string(told.payload.begin() + 2, told.payload.begin() + 8) == host.m_handle && Get16(told.payload, 8) == 4 &&
              std::string(told.payload.begin() + 10, told.payload.end()) == data);
    }

    // The views a screen of ours may take
    {
        const std::vector<SlotView> views = server.Slots();
        CHECK(views.size() == 1 && views[0].slot == 3 && views[0].title == "Hive run" && views[0].players == 2 && views[0].maxPlayers == 3 &&
              views[0].difficulty == 2 && views[0].scenario == 2);
    }

    // The host starts the game: both are told to get ready, and the details the game asks for come from the slot
    host.Send(Broadcast, Cmd::StartGame, {});
    CHECK(host.Expect(Cmd::GetReady, f));
    CHECK(guest.Expect(Cmd::GetReady, f));
    CHECK(guest.Ask(Cmd::GameDifficulty, {}, f) && f.payload.size() == 34 && f.payload[3] == 2 && f.payload[7] == 1);
    CHECK(guest.Ask(Cmd::GameServerInfo, {}, f) && f.payload[2] == 127 && f.payload[9] == 0x8E);
    CHECK(guest.Ask(Cmd::GameSession, {}, f) && f.payload.size() == 19);

    // The games dial the game server after they let go of the lobby: the game of a session is known to the server whether the player is still in the lobby or not
    CHECK(server.GameForSession(host.Session()) > 0 && server.GameForSession(host.Session()) == server.GameForSession(guest.Session()));
    CHECK(server.GameForSession("12345678") == 0);

    // A game that goes to the game server lets go of its slot with 0x6002, and the games of a match are answered together: the host asks first and hears nothing until the guest has asked
    // too. The others are told nothing, and the slot is freed when the last one has gone
    host.Send(Query, Cmd::Unknown6002, {});
    CHECK(!host.Within(f, 400));
    CHECK(server.Slots()[0].members.size() == 2);
    CHECK(guest.Ask(Cmd::Unknown6002, {}, f));
    CHECK(host.Expect(Cmd::Unknown6002, f));
    CHECK(!guest.Expect(Cmd::SlotCancelled, f));   // (waits two seconds for a word that must not come)
    CHECK(server.Slots().empty());
    CHECK(host.Ask(Cmd::Logout, {}, f));   // (the games close the lobby connection before they dial the game server)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK(server.Clients() == 1 && server.GameForSession(host.Session()) > 0);

    // ---- OpenOutbreak's additions to the Rule screen's list, and a PS2 player in the game ----
    {
        Server extra;
        Settings extraSettings;
        extraSettings.extras = true;
        CHECK(extra.Start(0, true, extraSettings));
        Player ours, ps2;
        CHECK(ours.Login(extra.Port(), "Kevin"));
        CHECK(ps2.Login(extra.Port(), "Mark"));
        Frame g;
        CHECK(ours.Ask(HelloCommand, {}, g));        // a PS2 game never says this
        CHECK(ours.Ask(Cmd::AreaSelect, {0, 2}, g) && ps2.Ask(Cmd::AreaSelect, {0, 2}, g));
        CHECK(ours.Ask(Cmd::RoomEnter, {0, 1}, g) && ps2.Ask(Cmd::RoomEnter, {0, 1}, g));
        CHECK(ours.Ask(Cmd::SlotCreate, {0, 5}, g));
        CHECK(ours.Ask(Cmd::RuleCount, {0, 5}, g) && g.payload[0] == 4 + 2);   // the area's four, our two (the Rule screen has room for no more)
        CHECK(ours.Ask(Cmd::RuleAttributes, {0, 5, 4}, g) && g.payload[1] == 1);  // the rule set may be chosen
        CHECK(ours.Ask(Cmd::RuleChoiceCount, {0, 5, 4}, g) && g.payload[1] == 5);   // original, gentle, rough, brutal, custom
        CHECK(ours.Ask(Cmd::SetRule, {4, 3}, g));                                   // brutal
        CHECK(ours.Ask(Cmd::SetRule, {5, 1}, g));                                   // AI partners on
        CHECK(ours.Ask(Cmd::Unknown6504, {1}, g));
        {
            const std::vector<SlotView> views = extra.Slots();
            CHECK(views.size() == 1 && views[0].customActive() && views[0].numbers[0] == 4 && views[0].numbers[2] == 4 && views[0].numbers[3] == 3 && views[0].aiPartners &&
                  !views[0].legacyPlayer);
        }
        // A PS2 player joins: the original rules apply and the additions are fixed
        {
            const uint16_t id = 40;
            Bytes join = {0, 5};
            PutBytes(join, Pack("", id));
            ps2.Send(Query, Cmd::SlotJoin, join, id);
            CHECK(ps2.Expect(Cmd::SlotJoin, g) && !g.error);
        }
        {
            const std::vector<SlotView> views = extra.Slots();
            CHECK(views.size() == 1 && views[0].legacyPlayer && !views[0].customActive());
        }
        CHECK(ours.Ask(Cmd::RuleAttributes, {0, 5, 4}, g) && g.payload[1] == 0);   // greyed now
        CHECK(ours.Ask(Cmd::SetRule, {4, 0}, g));
        CHECK(extra.Slots()[0].custom);                                             // the host's choice is kept, but not applied
        extra.Stop();
    }

    // ---- The control connections of two games of ours: the rules the game plays by are told to each when the host starts it ----
    {
        Server ctl;
        Settings ctlSettings;
        ctlSettings.extras = true;
        CHECK(ctl.Start(0, true, ctlSettings));
        Player host2, guest2, hostControl, guestControl;
        CHECK(host2.Login(ctl.Port(), "Kevin") && guest2.Login(ctl.Port(), "Mark"));
        auto say = [&](Player& control, Player& game) {
            const std::string session = game.Session();   // (what the game's own login says it is: DecodeSession of its digits)
            Frame h;
            return control.Connect(ctl.Port()) && (control.Send(Query, Cmd::Hello, Bytes(session.begin(), session.end())), control.Expect(Cmd::Hello, h)) && h.payload.size() == 1 + TokenBytes && h.payload[0] == 1;
        };
        CHECK(say(hostControl, host2) && say(guestControl, guest2));
        // (a control connection is no player)
        CHECK(ctl.Clients() == 2);
        Frame g;
        CHECK(host2.Ask(Cmd::AreaSelect, {0, 2}, g) && guest2.Ask(Cmd::AreaSelect, {0, 2}, g));
        CHECK(host2.Ask(Cmd::RoomEnter, {0, 1}, g) && guest2.Ask(Cmd::RoomEnter, {0, 1}, g));
        CHECK(host2.Ask(Cmd::SlotCreate, {0, 3}, g));
        CHECK(host2.Ask(Cmd::SetRule, {4, 3}, g));   // the rule set: brutal
        CHECK(host2.Ask(Cmd::Unknown6504, {1}, g));
        {
            const uint16_t id = 41;
            Bytes join = {0, 3};
            PutBytes(join, Pack("", id));
            guest2.Send(Query, Cmd::SlotJoin, join, id);
            CHECK(guest2.Expect(Cmd::SlotJoin, g) && !g.error);
        }
        CHECK(!ctl.Slots().empty() && !ctl.Slots()[0].legacyPlayer);   // (both said hello: ours)
        host2.Send(Broadcast, Cmd::StartGame, {});
        Frame rules;
        CHECK(hostControl.Expect(Cmd::PlayRules, rules));
        CHECK(rules.payload.size() == 1 + 4 + 1 + 1 && rules.payload[0] == PlayRuleSet && rules.payload[1] == 4 && rules.payload[2] == 4 && rules.payload[3] == 4 && rules.payload[4] == 3 &&
              rules.payload[5] == 0 && rules.payload[6] == 0);
        CHECK(guestControl.Expect(Cmd::PlayRules, rules) && rules.payload[0] == PlayRuleSet && rules.payload[4] == 3);

        // The host's custom settings: published on his control connection, played by the whole room when the rule set is custom
        host2.Send(Broadcast, Cmd::Unknown6002, {}, 0);   // (leaves the slot, as a game going to the game server does)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        Player a, b, aControl, bControl;
        CHECK(a.Login(ctl.Port(), "Jim") && b.Login(ctl.Port(), "Yoko"));
        CHECK(say(aControl, a) && say(bControl, b));
        const Bytes custom = {4, 2, 2, 2, 6, 3, 2, 3, 5, 3, 2, 1, 7};
        aControl.Send(Query, Cmd::PublishRules, custom);
        CHECK(aControl.Expect(Cmd::PublishRules, g) && g.payload == Bytes{1});
        CHECK(a.Ask(Cmd::AreaSelect, {0, 3}, g) && b.Ask(Cmd::AreaSelect, {0, 3}, g));
        CHECK(a.Ask(Cmd::RoomEnter, {0, 1}, g) && b.Ask(Cmd::RoomEnter, {0, 1}, g));
        CHECK(a.Ask(Cmd::SlotCreate, {0, 2}, g));
        CHECK(a.Ask(Cmd::SetRule, {4, 4}, g));       // custom
        CHECK(a.Ask(Cmd::SetRule, {5, 1}, g));       // AI partners
        CHECK(a.Ask(Cmd::Unknown6504, {1}, g));
        {
            const uint16_t id = 42;
            Bytes join = {0, 2};
            PutBytes(join, Pack("", id));
            b.Send(Query, Cmd::SlotJoin, join, id);
            CHECK(b.Expect(Cmd::SlotJoin, g) && !g.error);
        }
        a.Send(Broadcast, Cmd::StartGame, {});
        CHECK(bControl.Expect(Cmd::PlayRules, rules));
        CHECK(rules.payload[0] == PlayCustom && rules.payload[5] == 1 && rules.payload[6] == custom.size() && Bytes(rules.payload.begin() + 7, rules.payload.end()) == custom);
        CHECK(aControl.Expect(Cmd::PlayRules, rules) && rules.payload[0] == PlayCustom);

        // A PS2 player in the room (no hello of his own): everybody plays the original rules
        Player c, cControl, ps2player;
        CHECK(c.Login(ctl.Port(), "Alyssa") && ps2player.Login(ctl.Port(), "Cindy"));
        CHECK(say(cControl, c));
        CHECK(c.Ask(Cmd::AreaSelect, {0, 4}, g) && ps2player.Ask(Cmd::AreaSelect, {0, 4}, g));
        CHECK(c.Ask(Cmd::RoomEnter, {0, 1}, g) && ps2player.Ask(Cmd::RoomEnter, {0, 1}, g));
        CHECK(c.Ask(Cmd::SlotCreate, {0, 2}, g));
        CHECK(c.Ask(Cmd::SetRule, {4, 3}, g));
        CHECK(c.Ask(Cmd::Unknown6504, {1}, g));
        {
            const uint16_t id = 43;
            Bytes join = {0, 2};
            PutBytes(join, Pack("", id));
            ps2player.Send(Query, Cmd::SlotJoin, join, id);
            CHECK(ps2player.Expect(Cmd::SlotJoin, g) && !g.error);
        }
        c.Send(Broadcast, Cmd::StartGame, {});
        CHECK(cControl.Expect(Cmd::PlayRules, rules) && rules.payload[0] == PlayOriginal);
        ctl.Stop();
    }

    // ---- File 1: two areas, ten rooms, its own start-up data and game server port ----
    {
        Server one;
        Settings oneSettings;
        oneSettings.file1 = true;
        CHECK(one.Start(0, true, oneSettings));
        Player p;
        CHECK(p.Login(one.Port(), "Leon"));
        Frame g;
        CHECK(p.Ask(Cmd::AreaCount, {}, g) && g.payload[1] == 2);
        CHECK(p.Ask(Cmd::AreaName, {0, 1}, g) && Text(g, 0) == "East Town");
        CHECK(p.Ask(Cmd::AreaName, {0, 2}, g) && Text(g, 0) == "West Town");
        CHECK(p.Ask(Cmd::AreaSelect, {0, 1}, g));
        CHECK(p.Ask(Cmd::RoomCount, {}, g) && g.payload[1] == 10);
        CHECK(p.Ask(Cmd::RoomStatus, {0, 7}, g) && g.payload[2] == 3);
        CHECK(p.Ask(Cmd::RoomName, {0, 3}, g) && Text(g, 0) == "R3");
        CHECK(p.Ask(Cmd::Unknown6881, {}, g) && g.payload.size() == 5 && g.payload[3] == 0x12);
        CHECK(p.Ask(Cmd::Unknown6308, {0, 2}, g) && g.payload.size() == 6 && g.payload[4] == 0x81);
        CHECK(p.Ask(Cmd::RoomEnter, {0, 1}, g));
        CHECK(p.Ask(Cmd::SlotCreate, {0, 1}, g));
        CHECK(p.Ask(Cmd::RuleCount, {0, 1}, g) && g.payload[0] == 3);   // players, wait, difficulty only
        CHECK(p.Ask(Cmd::GameDifficulty, {}, g) && g.payload.size() == 18 && g.payload[1] == 0x10);
        CHECK(p.Ask(Cmd::GameServerInfo, {}, g) && g.payload[8] == 0x21 && g.payload[9] == 0xF2);   // 8690
        one.Stop();
    }

    server.Stop();
    // A match whose second game never lets go of its slot: the first is answered when the wait (startHoldMs) is up
    {
        Server slow;
        Settings slowSettings;
        slowSettings.startHoldMs = 500;
        CHECK(slow.Start(0, true, slowSettings));
        Player one, two;
        CHECK(one.Login(slow.Port(), "Kevin") && two.Login(slow.Port(), "Mark"));
        Frame g;
        CHECK(one.Ask(Cmd::AreaSelect, {0, 1}, g) && two.Ask(Cmd::AreaSelect, {0, 1}, g));
        CHECK(one.Ask(Cmd::RoomEnter, {0, 1}, g) && two.Ask(Cmd::RoomEnter, {0, 1}, g));
        CHECK(one.Ask(Cmd::SlotCreate, {0, 3}, g));
        CHECK(one.Ask(Cmd::Unknown6504, {1}, g));
        Bytes join = {0, 3};
        PutBytes(join, Pack("", 5));
        two.Send(Query, Cmd::SlotJoin, join, 5);
        CHECK(two.Expect(Cmd::SlotJoin, g) && !g.error);
        one.Send(Broadcast, Cmd::StartGame, {});
        CHECK(one.Expect(Cmd::GetReady, g));
        one.Send(Query, Cmd::Unknown6002, {});
        CHECK(!one.Within(g, 200));
        CHECK(one.Within(g, 1500) && g.cmd == Cmd::Unknown6002);
    }

    std::printf(g_failures == 0 ? "lobby_server_test: ok\n" : "lobby_server_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
