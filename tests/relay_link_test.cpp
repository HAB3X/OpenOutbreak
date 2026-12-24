// The relay's guard and a game's connection kept up across a drop (src/game_relay.h, src/relay_link.h): a login must come from the session's address and, for a
// game of ours, show its secret; a session logs in once; a game whose connection drops takes its place again and neither side loses or repeats a byte; a place
// nobody comes back to is given up and the game forgotten. No disc needed, and no game: the "games" here are sockets that speak a game's first message.
#include "game_relay.h"
#include "online_socket.h"
#include "relay_link.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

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
using Clock = std::chrono::steady_clock;
long long Since(Clock::time_point start) { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count(); }

template <typename Ready> bool WaitFor(Ready ready, int milliseconds = 3000)
{
    const auto start = Clock::now();
    while (!ready() && Since(start) < milliseconds)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return ready();
}

// The ten digits a game sends for a session, in the frame of a given id
std::string Digits(int first, int second, int id)
{
    char text[16];
    std::snprintf(text, sizeof text, "%05d%05d", first + id, second + id);
    return text;
}

std::string LoginFrame(int first, int second)
{
    Frame f;
    f.who = FromGameClient;
    f.kind = Tell;
    f.cmd = GameLoginCommand;
    f.id = 1;
    const std::string digits = Digits(first, second, 1);
    f.payload.assign(digits.begin(), digits.end());
    const Bytes data = Encode(f);
    return std::string(data.begin(), data.end());
}

std::string ProofFrame(const Bytes& token, bool resume = false, uint64_t received = 0)
{
    Frame f;
    f.who = FromGameClient;
    f.kind = Tell;
    f.cmd = GameProofCommand;
    f.payload = ProofPayload(token, resume, received);
    const Bytes data = Encode(f);
    return std::string(data.begin(), data.end());
}

// A game's side: dials (the relay, or the keeper in its place), reads the login question, sends its login
struct Game
{
    Online::SocketHandle socket = Online::NoSocket;
    std::string got;
    bool closed = false;

    bool Dial(int port, const std::string& first)
    {
        std::string error;
        socket = Online::Connect("127.0.0.1", port, 2000, error);
        std::string question;
        for (int n = 0; n < 60 && question.size() < HeaderBytes; n++)
        {
            if (Online::Receive(socket, question, 50) == Online::Wait::Closed)
            {
                closed = true;
                return false;
            }
        }
        if (question.size() != HeaderBytes || static_cast<uint8_t>(question[0]) != FromGameServer)
        {
            return false;
        }
        return Online::SendAll(socket, first);
    }
    void Send(const std::string& bytes) { Online::SendAll(socket, bytes); }
    // Reads until `want` bytes have come in all (or the time is up, or the connection closed)
    bool Read(size_t want, int milliseconds = 3000)
    {
        const auto start = Clock::now();
        while (got.size() < want && !closed && Since(start) < milliseconds)
        {
            closed = Online::Receive(socket, got, 20, 65536) == Online::Wait::Closed;
        }
        return got.size() >= want;
    }
    bool Closed(int milliseconds)
    {
        const auto start = Clock::now();
        while (!closed && Since(start) < milliseconds)
        {
            closed = Online::Receive(socket, got, 20, 65536) == Online::Wait::Closed;
        }
        return closed;
    }
    ~Game() { Online::Close(socket); }
};

// Bytes that say where in a stream they are, so a byte lost, repeated or out of order shows
std::string Numbered(char who, size_t from, size_t count)
{
    std::string out;
    for (size_t i = from; i < from + count; i++)
    {
        out += who;
        out += static_cast<char>('0' + i % 10);
        out += static_cast<char>('a' + i / 10 % 26);
        out += static_cast<char>(i * 7);
    }
    return out;
}
}

int main()
{
    const Bytes secret = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    std::map<std::string, RelaySeat> seats;
    seats["00010002"] = {1, "127.0.0.1", secret, true};    // a game of ours that shows its secret
    seats["00030004"] = {1, "127.0.0.1", {}, false};       // a PS2 player in the same game
    seats["00050006"] = {2, "10.1.2.3", {}, false};        // a session that logged into the lobby from another address
    seats["00070008"] = {3, "", secret, true};
    std::mutex mutex;
    std::vector<int> ended;
    std::vector<std::string> logged;
    RelayOptions options;
    options.resumeMs = 1500;
    options.loginMs = 500;
    options.failuresAllowed = 100;
    options.ended = [&](int game) {
        std::lock_guard<std::mutex> lock(mutex);
        ended.push_back(game);
    };
    options.log = [&](const std::string& line) {
        std::lock_guard<std::mutex> lock(mutex);
        logged.push_back(line);
    };
    const auto seatOf = [&](const std::string& session) {
        const auto found = seats.find(session);
        return found == seats.end() ? RelaySeat() : found->second;
    };
    Relay relay;
    CHECK(relay.Start(0, true, seatOf, options));

    // --- who may log in ---
    {
        Game stranger, elsewhere, noProof, wrongProof, silent, partial;
        CHECK(stranger.Dial(relay.Port(), LoginFrame(9, 9)) && stranger.Closed(1000));               // a session of no game
        CHECK(elsewhere.Dial(relay.Port(), LoginFrame(5, 6)) && elsewhere.Closed(1000));             // a session another address logged in with
        CHECK(noProof.Dial(relay.Port(), LoginFrame(1, 2)) && noProof.Closed(1000));                 // a game of ours' session without its secret
        CHECK(wrongProof.Dial(relay.Port(), ProofFrame(Bytes(16, 9)) + LoginFrame(1, 2)) && wrongProof.Closed(1000));
        const auto start = Clock::now();
        CHECK(silent.Dial(relay.Port(), "") && partial.Dial(relay.Port(), LoginFrame(3, 4).substr(0, 15)));
        CHECK(silent.Closed(2000) && partial.Closed(2000) && Since(start) >= 300);                   // a login that never comes whole: closed when its time is up
        CHECK(relay.Players() == 0 && relay.Games() == 0);
        Game junk;
        CHECK(junk.Dial(relay.Port(), std::string(400, 'z')) && junk.Closed(1000));
    }

    // --- a match: our game through its keeper, a PS2 player straight to the relay ---
    RelayLink::Keeper keeper;
    RelayLink::Options keep;
    keep.token = [&] { return secret; };
    keep.tryForMs = 1200;
    keep.log = [&](const std::string& line) {
        std::lock_guard<std::mutex> lock(mutex);
        logged.push_back("keeper: " + line);
    };
    CHECK(keeper.Start("127.0.0.1", relay.Port(), keep));
    {
        Game ours, ps2;
        CHECK(ours.Dial(keeper.Port(), LoginFrame(1, 2) + "A-first"));   // (the game's first message comes right behind its login)
        CHECK(ps2.Dial(relay.Port(), LoginFrame(3, 4)));
        CHECK(WaitFor([&] { return relay.Players() == 2; }));
        CHECK(ps2.Read(7) && ps2.got == "A-first");                      // held for the player who logged in later, as before
        // A session logs in once: a second login with the PS2 player's digits is refused, and so is one for ours without the secret
        {
            Game twin, thief;
            CHECK(twin.Dial(relay.Port(), LoginFrame(3, 4)) && twin.Closed(1000));
            CHECK(thief.Dial(relay.Port(), LoginFrame(1, 2)) && thief.Closed(1000));
            CHECK(relay.Players() == 2);
        }
        std::string fromOurs = "A-first", fromPs2;
        size_t a = 0, b = 0;
        auto exchange = [&](size_t count) {
            const std::string x = Numbered('A', a, count), y = Numbered('B', b, count);
            a += count;
            b += count;
            ours.Send(x);
            ps2.Send(y);
            fromOurs += x;
            fromPs2 += y;
        };
        exchange(200);
        CHECK(ours.Read(fromPs2.size()) && ps2.Read(fromOurs.size()));
        CHECK(ours.got == fromPs2 && ps2.got == fromOurs);

        // The line drops five times while both sides go on sending. Our game's connection to the keeper never closes, and each side ends with every byte the other
        // sent, once and in order
        for (int drop = 0; drop < 5; drop++)
        {
            exchange(300);
            keeper.CutForTest();
            for (int n = 0; n < 10; n++)
            {
                exchange(50);
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
            }
            CHECK(WaitFor([&] { return keeper.Resumed() == drop + 1; }, 4000));
            exchange(100);
        }
        CHECK(ours.Read(fromPs2.size()) && ps2.Read(fromOurs.size()));
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        ours.Read(fromPs2.size() + 1, 100);
        ps2.Read(fromOurs.size() + 1, 100);
        CHECK(ours.got == fromPs2 && ps2.got == fromOurs);
        CHECK(!ours.closed && !ps2.closed && relay.Players() == 2 && keeper.Resumed() == 5);
        std::printf("five drops made good: %zu bytes one way and %zu the other, none lost or repeated\n", fromOurs.size(), fromPs2.size());

        // A megabyte in one go, with a drop in the middle of it
        const std::string big = Numbered('A', a, 250000);
        fromOurs += big;
        std::thread sender([&] { ours.Send(big); });
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        keeper.CutForTest();
        CHECK(ps2.Read(fromOurs.size(), 15000));
        sender.join();
        CHECK(ps2.got == fromOurs);
        CHECK(WaitFor([&] { return keeper.Resumed() == 6; }, 4000));

        // Somebody who has the digits but not the secret cannot take our game's place while it is away, nor while it is there
        Game thief, liar;
        CHECK(thief.Dial(relay.Port(), ProofFrame(Bytes(16, 0), true, 0) + LoginFrame(1, 2)) && thief.Closed(1000));
        CHECK(liar.Dial(relay.Port(), LoginFrame(1, 2)) && liar.Closed(1000));
        CHECK(relay.Players() == 2);
    }
    // Both games closed their connections. The PS2 player's place goes at once; ours is kept for the time a game has to come back, then given up, and the
    // game is forgotten and the lobby told
    CHECK(WaitFor([&] { return relay.Players() == 0; }));
    CHECK(relay.Games() == 1);
    CHECK(WaitFor([&] { return relay.Games() == 0; }, 4000));
    {
        std::lock_guard<std::mutex> lock(mutex);
        CHECK(ended == std::vector<int>{1});
    }

    // --- a relay that does not come back: the game is told by its connection closing, as it always was, after the time the keeper tries for ---
    {
        Game ours;
        CHECK(ours.Dial(keeper.Port(), LoginFrame(7, 8)));
        CHECK(WaitFor([&] { return relay.Players() == 1; }));
        const int port = relay.Port();
        relay.Stop();
        const auto start = Clock::now();
        CHECK(ours.Closed(6000));
        CHECK(Since(start) >= 800 && Since(start) < 5000);
        // A relay that is back but has forgotten the place says so, and the keeper gives up at once
        CHECK(relay.Start(port, true, seatOf, options));
        Game again;
        CHECK(again.Dial(keeper.Port(), LoginFrame(7, 8)));
        CHECK(WaitFor([&] { return relay.Players() == 1; }));
        relay.Stop();
        CHECK(relay.Start(port, true, seatOf, options));
        const auto asked = Clock::now();
        CHECK(again.Closed(4000) && Since(asked) < 1200);
    }

    // --- with no secret (a lobby that gave none) the keeper only passes bytes through, and a drop is a drop ---
    {
        RelayLink::Keeper plain;
        CHECK(plain.Start("127.0.0.1", relay.Port(), RelayLink::Options()));
        Game ps2, other;
        seats["00090010"] = {4, "127.0.0.1", {}, false};
        seats["00110012"] = {4, "127.0.0.1", {}, false};
        CHECK(ps2.Dial(plain.Port(), LoginFrame(9, 10)) && other.Dial(relay.Port(), LoginFrame(11, 12)));
        CHECK(WaitFor([&] { return relay.Players() == 2; }));
        ps2.Send("through");
        other.Send("back");
        CHECK(other.Read(7) && other.got == "through" && ps2.Read(4) && ps2.got == "back");
        plain.CutForTest();
        CHECK(ps2.Closed(2000) && plain.Resumed() == 0);
    }

    // --- many connections: the relay keeps no more than its limit, and stops at once ---
    {
        std::vector<Online::SocketHandle> flood;
        for (int n = 0; n < 100; n++)
        {
            std::string error;
            flood.push_back(Online::Connect("127.0.0.1", relay.Port(), 1000, error));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        Game late;
        seats["00130014"] = {5, "127.0.0.1", {}, false};
        std::this_thread::sleep_for(std::chrono::milliseconds(700));   // (the flood's time to log in is up: there is room again)
        CHECK(late.Dial(relay.Port(), LoginFrame(13, 14)));
        CHECK(WaitFor([&] { return relay.Players() == 1; }));
        for (const Online::SocketHandle s : flood)
        {
            Online::Close(s);
        }
        const auto stopping = Clock::now();
        relay.Stop();
        CHECK(Since(stopping) < 1000);
    }
    keeper.Stop();
    if (g_failures != 0)
    {
        for (const std::string& line : logged)
        {
            std::printf("  %s\n", line.c_str());
        }
    }
    std::printf(g_failures == 0 ? "relay_link_test: ok\n" : "relay_link_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
