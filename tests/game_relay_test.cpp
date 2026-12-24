// The game server's relay (src/game_relay.h): three players log in, two are in one game and one in another, what one sends reaches the other of his
// game only, and a login with an unknown session is closed. No disc needed.
#include "game_relay.h"
#include "online_socket.h"

#include <cstdio>
#include <algorithm>
#include <chrono>
#include <map>
#include <thread>
#include <string>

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
// The ten digits a game sends for a session text, in the frame of a given id: each group of five is the session's four digits plus the id
std::string Digits(int first, int second, int id)
{
    char text[16];
    std::snprintf(text, sizeof text, "%05d%05d", first + id, second + id);
    return text;
}

Online::SocketHandle Join(int port, const std::string& digits, bool expectGame)
{
    std::string error;
    const Online::SocketHandle s = Online::Connect("127.0.0.1", port, 2000, error);
    std::string got;
    // The server's login query comes first
    for (int n = 0; n < 20 && got.size() < HeaderBytes; n++)
    {
        std::string chunk;
        Online::Receive(s, chunk, 100);
        got += chunk;
    }
    CHECK(got.size() >= HeaderBytes && static_cast<uint8_t>(got[0]) == FromGameServer && static_cast<uint8_t>(got[2]) == 0x10 && static_cast<uint8_t>(got[3]) == 0x31);
    Frame f;
    f.who = FromGameClient;
    f.kind = Tell;
    f.cmd = GameLoginCommand;
    f.id = 1;
    f.payload.assign(digits.begin(), digits.end());
    const Bytes data = Encode(f);
    Online::SendAll(s, std::string(data.begin(), data.end()));
    (void)expectGame;
    return s;
}

std::string Read(Online::SocketHandle s, int milliseconds)
{
    std::string out;
    for (int n = 0; n < milliseconds / 50; n++)
    {
        std::string chunk;
        const Online::Wait w = Online::Receive(s, chunk, 50);
        out += chunk;
        if (w == Online::Wait::Closed)
        {
            out += "<closed>";
            break;
        }
        if (!out.empty() && w == Online::Wait::Timeout)
        {
            break;
        }
    }
    return out;
}
}

int main()
{
    std::map<std::string, int> games = {{"00010002", 1}, {"00030004", 1}, {"00050006", 2}};
    Relay relay;
    std::vector<std::string> logged;
    CHECK(relay.Start(0, true, [&](const std::string& session) {
        auto it = games.find(session);
        RelaySeat seat;
        seat.game = it == games.end() ? 0 : it->second;
        return seat;
    }, [&] { Relay::Options o; o.log = [&](const std::string& line) { logged.push_back(line); }; o.logChunks = true; return o; }()));
    const Online::SocketHandle a = Join(relay.Port(), Digits(1, 2, 1), true);
    const Online::SocketHandle b = Join(relay.Port(), Digits(3, 4, 1), true);
    const Online::SocketHandle c = Join(relay.Port(), Digits(5, 6, 1), true);
    const Online::SocketHandle stranger = Join(relay.Port(), Digits(9, 9, 1), false);
    Read(a, 300);
    CHECK(Read(stranger, 400).find("<closed>") != std::string::npos);
    CHECK(relay.Players() == 3);
    Online::SendAll(a, "hello b");
    CHECK(Read(b, 400) == "hello b");
    CHECK(Read(c, 150).empty());
    Online::SendAll(b, std::string("\x00\x01\x02\xFF", 4));
    CHECK(Read(a, 400) == std::string("\x00\x01\x02\xFF", 4));
    CHECK(Read(b, 150).empty());   // nothing comes back to the sender
    const Relay::Traffic traffic = relay.Moved();
    CHECK(traffic.received == 7 + 4 && traffic.passed == 7 + 4);   // the login frames are not counted; each message has one receiver here
    for (const Online::SocketHandle s : {a, b, c, stranger})
    {
        Online::Close(s);
    }
    relay.Stop();

    // A player who logs in late gets what the first one sent before: the opening of the match (the games dial the game server at their own pace)
    Relay late;
    CHECK(late.Start(0, true, [&](const std::string& session) { RelaySeat seat; seat.game = games.count(session) ? 1 : 0; return seat; }));
    const Online::SocketHandle first = Join(late.Port(), Digits(1, 2, 1), true);
    Online::SendAll(first, "opening");
    Online::SendAll(first, " and more");
    Read(first, 200);
    const Online::SocketHandle second = Join(late.Port(), Digits(3, 4, 1), true);
    std::string caught = Read(second, 400);
    if (caught.find(" and more") == std::string::npos)
    {
        caught += Read(second, 400);
    }
    CHECK(caught == "opening and more");
    const Online::SocketHandle third = Join(late.Port(), Digits(5, 6, 1), true);   // a game of another number: nothing is held for it
    CHECK(Read(third, 150).empty());
    for (const Online::SocketHandle s : {first, second, third})
    {
        Online::Close(s);
    }
    late.Stop();

    std::vector<std::string> sent;
    for (const std::string& line : logged)
    {
        if (line.find(" sends ") != std::string::npos)
        {
            sent.push_back(line);
        }
    }
    CHECK(sent.size() == 2 && sent[0].find("sends 7 bytes: 68 65 6c 6c 6f 20 62") != std::string::npos);
    auto count = [&](const char* what) {
        return std::count_if(logged.begin(), logged.end(), [&](const std::string& line) { return line.find(what) != std::string::npos; });
    };
    CHECK(count(" connects") == 4 && count(" logs in") == 3 && count(" is gone") == 4);   // the four connections, the three logins (the stranger is refused), and every one that went
    std::printf(g_failures == 0 ? "game_relay_test: ok\n" : "game_relay_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
