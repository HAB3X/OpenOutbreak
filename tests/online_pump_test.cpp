// The pump every online server listens with (src/online_pump.h): the limits a stranger meets. Many connections at once, connections that never log in, a peer that
// stops reading, bytes that are no message, and a stop that does not wait. No disc needed.
#include "online_pump.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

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

SocketHandle Dial(int port)
{
    std::string error;
    return Connect("127.0.0.1", port, 2000, error);
}

// Whether the server closed a connection within the time
bool ClosedWithin(SocketHandle s, int milliseconds)
{
    const auto start = Clock::now();
    std::string got;
    while (Since(start) < milliseconds)
    {
        if (Receive(s, got, 50) == Wait::Closed)
        {
            return true;
        }
    }
    return false;
}

// An echo server: a connection that sends "login\n" is admitted, and every line after it comes back
struct Echo
{
    Pump pump;
    std::mutex mutex;
    std::map<Pump::Id, Pump::End> ended;
    std::vector<Pump::Id> opened;
    std::atomic<int> ticks{0};

    ~Echo() { pump.Stop(); }   // (before the mutex the handlers use is gone)

    bool Start(const PumpLimits& limits)
    {
        Pump::Handlers handlers;
        handlers.opened = [this](Pump::Id id, const std::string& address) {
            std::lock_guard<std::mutex> lock(mutex);
            opened.push_back(id);
            CHECK(address == "127.0.0.1");
        };
        handlers.received = [this](Pump::Id id, std::string& unread) {
            size_t newline;
            while ((newline = unread.find('\n')) != std::string::npos)
            {
                const std::string line = unread.substr(0, newline + 1);
                unread.erase(0, newline + 1);
                if (line == "login\n")
                {
                    pump.Admit(id);
                }
                else if (line == "bye\n")
                {
                    pump.Send(id, "goodbye\n");
                    return false;
                }
                pump.Send(id, line);
            }
            return true;
        };
        handlers.closed = [this](Pump::Id id, Pump::End why) {
            std::lock_guard<std::mutex> lock(mutex);
            ended[id] = why;
        };
        handlers.tick = [this] { ticks++; };
        return pump.Start(0, true, limits, std::move(handlers));
    }
    int Ended(Pump::End why)
    {
        std::lock_guard<std::mutex> lock(mutex);
        int n = 0;
        for (const auto& entry : ended)
        {
            n += entry.second == why;
        }
        return n;
    }
};

std::string Line(SocketHandle s, int milliseconds = 2000)
{
    std::string got;
    const auto start = Clock::now();
    while (got.find('\n') == std::string::npos && Since(start) < milliseconds)
    {
        if (Receive(s, got, 50) == Wait::Closed)
        {
            break;
        }
    }
    return got;
}
}

int main()
{
    // --- many connections: no more than the limit are kept, the rest are closed as they arrive, and the server answers as before ---
    {
        PumpLimits limits;
        limits.maxConnections = 8;
        limits.maxPerAddress = 8;
        limits.loginMs = 60000;
        Echo echo;
        CHECK(echo.Start(limits));
        std::vector<SocketHandle> flood;
        for (int i = 0; i < 200; i++)
        {
            flood.push_back(Dial(echo.pump.Port()));
        }
        CHECK(WaitFor([&] { return echo.pump.Connections() == 8; }));
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        CHECK(echo.pump.Connections() == 8);
        int closed = 0;
        for (size_t i = 8; i < flood.size(); i++)
        {
            closed += flood[i] == NoSocket || ClosedWithin(flood[i], i == 8 ? 2000 : 200);
        }
        CHECK(closed == 192);
        // One of the eight is still served
        SendAll(flood[0], "login\nhello\n");
        CHECK(Line(flood[0]).find("login\n") == 0);
        // When some leave there is room again
        for (int i = 1; i < 5; i++)
        {
            Close(flood[static_cast<size_t>(i)]);
            flood[static_cast<size_t>(i)] = NoSocket;
        }
        CHECK(WaitFor([&] { return echo.pump.Connections() == 4; }));
        const SocketHandle later = Dial(echo.pump.Port());
        SendAll(later, "login\n");
        CHECK(Line(later) == "login\n");
        for (const SocketHandle s : flood)
        {
            Close(s);
        }
        Close(later);
        echo.pump.Stop();
        CHECK(echo.ticks > 0);
    }

    // --- one address may not take every place ---
    {
        PumpLimits limits;
        limits.maxConnections = 32;
        limits.maxPerAddress = 3;
        Echo echo;
        CHECK(echo.Start(limits));
        std::vector<SocketHandle> same;
        for (int i = 0; i < 10; i++)
        {
            same.push_back(Dial(echo.pump.Port()));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        CHECK(echo.pump.Connections() == 3);
        // An address that is refused for a while is closed on arrival, and listened to again afterwards
        for (const SocketHandle s : same)
        {
            Close(s);
        }
        CHECK(WaitFor([&] { return echo.pump.Connections() == 0; }));
        echo.pump.Refuse("127.0.0.1", 600);
        const SocketHandle refused = Dial(echo.pump.Port());
        CHECK(ClosedWithin(refused, 500) && echo.pump.Connections() == 0);
        Close(refused);
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
        const SocketHandle again = Dial(echo.pump.Port());
        SendAll(again, "login\n");
        CHECK(Line(again) == "login\n");
        Close(again);
    }

    // --- a connection that does not log in is closed after the time it has; one that did stays; a partial message is no login ---
    {
        PumpLimits limits;
        limits.loginMs = 400;
        Echo echo;
        CHECK(echo.Start(limits));
        const SocketHandle silent = Dial(echo.pump.Port()), partial = Dial(echo.pump.Port()), player = Dial(echo.pump.Port());
        SendAll(partial, "logi");
        SendAll(player, "login\n");
        CHECK(Line(player) == "login\n");
        const auto start = Clock::now();
        CHECK(ClosedWithin(silent, 2000) && ClosedWithin(partial, 2000));
        CHECK(Since(start) >= 300 && Since(start) < 1500);
        CHECK(echo.Ended(Pump::End::LoginTime) == 2 && echo.pump.Connections() == 1);
        SendAll(player, "still here\n");
        CHECK(Line(player) == "still here\n");
        // What the server sends before it closes a connection still arrives
        SendAll(player, "bye\n");
        CHECK(Line(player) == "goodbye\n" && ClosedWithin(player, 2000));
        CHECK(echo.Ended(Pump::End::Server) == 1);
        for (const SocketHandle s : {silent, partial, player})
        {
            Close(s);
        }
    }

    // --- a peer that stops reading: it is dropped, nobody else waits for it, and the stop does not wait for it either ---
    {
        PumpLimits limits;
        limits.maxQueued = 64 * 1024;
        limits.stallMs = 500;
        Echo echo;
        CHECK(echo.Start(limits));
        const SocketHandle slow = Dial(echo.pump.Port()), quick = Dial(echo.pump.Port());
        SendAll(slow, "login\n");
        SendAll(quick, "login\n");
        CHECK(Line(quick) == "login\n");
        Pump::Id slowId = 0;
        {
            std::lock_guard<std::mutex> lock(echo.mutex);
            slowId = echo.opened[0];
        }
        // The server has megabytes for the peer that reads nothing (far more than the system's buffers take): the calls return at once, and soon say "gone"
        const std::string block(16 * 1024, 'x');
        const auto start = Clock::now();
        bool refused = false;
        for (int i = 0; i < 2000 && !refused; i++)
        {
            refused = !echo.pump.Send(slowId, block);
            if (i % 50 == 0)
            {
                // Meanwhile the other peer is answered as fast as ever
                const auto asked = Clock::now();
                SendAll(quick, "ping\n");
                CHECK(Line(quick) == "ping\n" && Since(asked) < 500);
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
        }
        CHECK(refused && Since(start) < 5000);
        CHECK(WaitFor([&] { return echo.Ended(Pump::End::Slow) == 1; }));
        CHECK(echo.pump.Connections() == 1);
        // A second slow peer is still connected, with bytes waiting, when the server stops: the stop returns at once
        const SocketHandle slow2 = Dial(echo.pump.Port());
        SendAll(slow2, "login\n");
        CHECK(WaitFor([&] { return echo.pump.Connections() == 2; }));
        Pump::Id slow2Id = 0;
        {
            std::lock_guard<std::mutex> lock(echo.mutex);
            slow2Id = echo.opened.back();
        }
        for (int i = 0; i < 3; i++)
        {
            echo.pump.Send(slow2Id, block);
        }
        const auto stopping = Clock::now();
        echo.pump.Stop();
        CHECK(Since(stopping) < 1000);
        CHECK(echo.Ended(Pump::End::Stopped) == 2 && echo.pump.Connections() == 0);
        for (const SocketHandle s : {slow, quick, slow2})
        {
            Close(s);
        }
    }

    // --- bytes that never make a message: the connection is closed, not kept growing ---
    {
        PumpLimits limits;
        limits.maxUnread = 4096;
        Echo echo;
        CHECK(echo.Start(limits));
        const SocketHandle junk = Dial(echo.pump.Port());
        SendAll(junk, std::string(20000, '\xFF'));
        CHECK(ClosedWithin(junk, 2000));
        Close(junk);
    }

    // --- a port that is taken: no start, and nothing left behind ---
    {
        Echo first, second;
        CHECK(first.Start(PumpLimits()));
        Pump::Handlers none;
        CHECK(!second.pump.Start(first.pump.Port(), true, PumpLimits(), none) && !second.pump.Running());
    }

    std::printf(g_failures == 0 ? "online_pump_test: ok\n" : "online_pump_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
