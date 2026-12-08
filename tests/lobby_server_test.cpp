// The lobby server (src/lobby_server.h), driven the way a game's own network code drives it: two scripted clients on the loopback log in, choose an
// area and a room, one makes a game with rules and a password, the other joins it, they chat, and the host starts it. No disc needed.
#include "game_relay.h"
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

namespace
{
// A player's side of the conversation
class Player
{
public:
    bool Connect(int port)
    {
        std::string error;
        m_socket = Online::Connect("127.0.0.1", port, 2000, error);
        return m_socket != Online::NoSocket;
    }
    ~Player()
    {
        if (m_socket != Online::NoSocket)
        {
            Online::Close(m_socket);
        }
    }

    // The next frame from the server, waiting up to two seconds
    bool Next(Frame& f)
    {
        for (int tries = 0; tries < 40; tries++)
        {
            bool bad = false;
            if (Take(m_stream, f, bad))
            {
                return true;
            }
            std::string chunk;
            if (Online::Receive(m_socket, chunk, 50) == Online::Wait::Closed)
            {
                return false;
            }
            m_stream.insert(m_stream.end(), chunk.begin(), chunk.end());
        }
        return false;
    }

    // The next frame of this command (others, such as broadcasts, are put aside in `m_seen`)
    bool Expect(uint16_t cmd, Frame& f)
    {
        while (Next(f))
        {
            if (f.cmd == cmd)
            {
                return true;
            }
            m_seen.push_back(f);
        }
        return false;
    }

    bool Saw(uint16_t cmd, Frame* out = nullptr)
    {
        for (const Frame& f : m_seen)
        {
            if (f.cmd == cmd)
            {
                if (out != nullptr)
                {
                    *out = f;
                }
                return true;
            }
        }
        return false;
    }

    void Send(uint8_t kind, uint16_t cmd, const Bytes& payload, uint16_t id = 0)
    {
        Frame f;
        f.who = FromClient;
        f.kind = kind;
        f.cmd = cmd;
        f.id = id != 0 ? id : static_cast<uint16_t>(++m_id);
        f.payload = payload;
        const Bytes data = Encode(f);
        Online::SendAll(m_socket, std::string(data.begin(), data.end()));
    }

    // A question and its answer
    bool Ask(uint16_t cmd, const Bytes& payload, Frame& answer)
    {
        Send(Query, cmd, payload);
        while (Expect(cmd, answer))
        {
            if (answer.kind == Tell)
            {
                return true;
            }
            m_seen.push_back(answer); // a broadcast of the same command, told as it happened
        }
        return false;
    }

    // The start of a session as a game does it; the chosen handle is the one the server offered
    bool Login(int port, const std::string& nickname)
    {
        if (!Connect(port))
        {
            return false;
        }
        Frame f;
        if (!Expect(Cmd::Login, f) || f.kind != Query || f.payload.size() != 2)
        {
            return false;
        }
        Send(Tell, Cmd::Login, Bytes(12, '0'), f.id);
        if (!Expect(Cmd::CheckVersion, f))
        {
            return false;
        }
        Send(Tell, Cmd::CheckVersion, {0, 0}, f.id);
        if (!Expect(Cmd::IdHandlePairs, f) || f.payload.size() < 10 || f.payload[0] != 1)
        {
            return false;
        }
        m_handle.assign(f.payload.begin() + 3, f.payload.begin() + 9);
        if (!Ask(Cmd::Timeouts, {}, f) || !Ask(Cmd::Timeouts2, {}, f))
        {
            return false;
        }
        // The random check: a zero scrambled by the id it travels under comes back unscrambled
        {
            Frame q;
            q.id = static_cast<uint16_t>(m_id + 1);
            Bytes p = Pack("0", q.id);
            Send(Query, Cmd::CheckRandom, p);
            if (!Expect(Cmd::CheckRandom, f) || f.payload.size() != 3 || f.payload[2] != '0')
            {
                return false;
            }
        }
        // The choice of the handle and the pilot's name: both scrambled by the id
        Bytes choice;
        const uint16_t id = static_cast<uint16_t>(m_id + 1);
        PutBytes(choice, Pack(m_handle, id));
        PutBytes(choice, Pack(nickname, id));
        Send(Query, Cmd::SelectHandle, choice);
        if (!Expect(Cmd::SelectHandle, f) || f.payload.size() != 8)
        {
            return false;
        }
        return Expect(Cmd::EndOfLogin, f);
    }

    std::string m_handle;
    Bytes m_stream;
    std::vector<Frame> m_seen;

private:
    Online::SocketHandle m_socket = Online::NoSocket;
    int m_id = 100;
};

std::string Text(const Frame& f, size_t at)
{
    const unsigned length = Get16(f.payload, at + 2);
    return std::string(f.payload.begin() + static_cast<long>(at + 4), f.payload.begin() + static_cast<long>(at + 4 + length));
}
}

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
    CHECK(server.Start(0, true, settings));
    const int port = server.Port();

    Player host, guest;
    CHECK(host.Login(port, "Kevin"));
    CHECK(guest.Login(port, "Mark"));
    CHECK(server.Clients() == 2);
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

    // The host leaving would cancel a game being made: a fresh slot, cancelled
    CHECK(host.Ask(Cmd::Unknown6002, {}, f));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK(server.Slots().empty() || server.Slots()[0].members.size() <= 1);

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
        CHECK(ours.Ask(Cmd::RuleCount, {0, 5}, g) && g.payload[0] == 4 + 6);   // the area's four, our six
        CHECK(ours.Ask(Cmd::RuleAttributes, {0, 5, 4}, g) && g.payload[1] == 1);  // custom difficulty may be switched
        CHECK(ours.Ask(Cmd::RuleAttributes, {0, 5, 5}, g) && g.payload[1] == 0);  // its numbers are fixed until it is on
        CHECK(ours.Ask(Cmd::SetRule, {5, 4}, g));                                   // (ignored: fixed)
        CHECK(ours.Ask(Cmd::SetRule, {4, 1}, g));                                   // custom on
        CHECK(ours.Ask(Cmd::RuleAttributes, {0, 5, 5}, g) && g.payload[1] == 1);
        CHECK(ours.Ask(Cmd::SetRule, {5, 4}, g) && ours.Ask(Cmd::SetRule, {7, 5}, g)); // virus x2, damage x4
        CHECK(ours.Ask(Cmd::SetRule, {9, 1}, g));                                   // AI partners on
        CHECK(ours.Ask(Cmd::Unknown6504, {1}, g));
        {
            const std::vector<SlotView> views = extra.Slots();
            CHECK(views.size() == 1 && views[0].customActive() && views[0].numbers[0] == 4 && views[0].numbers[2] == 5 && views[0].aiPartners &&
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
    std::printf(g_failures == 0 ? "lobby_server_test: ok\n" : "lobby_server_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
