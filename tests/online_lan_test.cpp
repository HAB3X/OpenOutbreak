// Finding servers on the local network (src/online_lan.h): on the loopback, no real network
#include "online_lan.h"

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

int main()
{
    LanServer server;
    CHECK(ParseBeacon(BeaconText("Kevin's server", 8700), "192.168.1.5", server));
    CHECK(server.name == "Kevin's server" && server.address == "192.168.1.5" && server.port == 8700);
    CHECK(!ParseBeacon("hello", "192.168.1.5", server));
    CHECK(!ParseBeacon(BeaconText("x", 0), "192.168.1.5", server));
    CHECK(!ParseBeacon(BeaconText("x", 70000), "192.168.1.5", server));
    CHECK(!ParseBeacon(BeaconText("", 8700), "192.168.1.5", server));
    CHECK(!ParseBeacon("OOBEACON version=9 name=x port=8700\n", "192.168.1.5", server));
    CHECK(!ParseBeacon(BeaconText("x", 8700), "", server));

    // Two servers announce themselves; the listener hears each once, and nothing from a port nobody uses
    int port = 0;
    const SocketHandle free = ListenUdp(port, true, true);
    Close(free);
    Beacon a, b;
    a.Start("First", 8700, "127.0.0.1", port);
    b.Start("Second", 9000, "127.0.0.1", port);
    const std::vector<LanServer> found = Discover(1800, port, true);
    a.Stop();
    b.Stop();
    CHECK(found.size() == 2);
    bool first = false, second = false;
    for (const LanServer& s : found)
    {
        first = first || (s.name == "First" && s.port == 8700 && s.address == "127.0.0.1");
        second = second || (s.name == "Second" && s.port == 9000);
    }
    CHECK(first && second);
    CHECK(Discover(300, port, true).empty());

    if (g_failures == 0)
    {
        std::printf("online_lan_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
