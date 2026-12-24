// Opening ports by UPnP (src/online_upnp.h) against a router made up here: it answers the search, describes itself and takes the port requests.
// Nothing leaves the loopback.
#include "online_socket.h"
#include "lobby_host.h"
#include "online_upnp.h"

#include <atomic>
#include <cstdio>
#include <mutex>
#include <thread>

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
const char* const Service = "urn:schemas-upnp-org:service:WANIPConnection:1";

struct FakeRouter
{
    int ssdpPort = 0, httpPort = 0;
    bool refuse = false;          // answers every mapping with an error
    bool mute = false;            // never answers the search
    bool onlyWithoutEnd = false;  // takes a port only with a lease that never ends (the routers' error 725)
    std::atomic<bool> stop{false};
    std::mutex mutex;
    std::vector<std::string> mappings;   // "TCP 8700 192.168.1.9" as added
    std::vector<std::string> removed;
    std::vector<std::string> leases;     // the lease each mapping was asked for with, in seconds
    size_t Count(std::vector<std::string> FakeRouter::*list)
    {
        std::lock_guard<std::mutex> lock(mutex);
        return (this->*list).size();
    }
    std::thread ssdp, http;
    SocketHandle udp = NoSocket, tcp = NoSocket;

    void Start()
    {
        udp = ListenUdp(ssdpPort, true, false);
        tcp = Listen(httpPort, true);
        ssdp = std::thread([this] {
            while (!stop)
            {
                std::string text, from;
                int fromPort = 0;
                if (ReceiveUdp(udp, text, from, 100, &fromPort) == Wait::Data && !mute && text.find("M-SEARCH") == 0)
                {
                    // The answer goes to the port the search came from
                    SendUdp(from, fromPort,
                            "HTTP/1.1 200 OK\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\nLOCATION: http://127.0.0.1:" +
                                std::to_string(httpPort) + "/desc.xml\r\n\r\n",
                            false);
                }
            }
        });
        http = std::thread([this] { Serve(); });
    }
    void Stop()
    {
        stop = true;
        ssdp.join();
        http.join();
        Close(udp);
        Close(tcp);
    }
    static std::string Between(const std::string& text, const std::string& open, const std::string& close)
    {
        const size_t a = text.find(open);
        if (a == std::string::npos) return "";
        const size_t b = text.find(close, a + open.size());
        return b == std::string::npos ? "" : text.substr(a + open.size(), b - a - open.size());
    }
    void Serve()
    {
        while (!stop)
        {
            const SocketHandle client = Accept(tcp, 100);
            if (client == NoSocket) continue;
            std::string request;
            for (int i = 0; i < 20; i++)
            {
                Receive(client, request, 100, 8192);
                const size_t split = request.find("\r\n\r\n");
                if (split != std::string::npos)
                {
                    const size_t length = request.find("Content-Length: ");
                    const size_t want = length == std::string::npos ? 0 : static_cast<size_t>(std::atoi(request.c_str() + length + 16));
                    if (request.size() >= split + 4 + want) break;
                }
            }
            std::string status = "200 OK", body;
            if (request.compare(0, 4, "GET ") == 0)
            {
                body = std::string("<root><device><serviceList><service><serviceType>") + Service +
                       "</serviceType><controlURL>/ctl</controlURL></service></serviceList></device></root>";
            }
            else if (request.find("#AddPortMapping") != std::string::npos)
            {
                const std::string lease = Between(request, "<NewLeaseDuration>", "</NewLeaseDuration>");
                if (refuse)
                {
                    status = "500 Internal Server Error";
                }
                else if (onlyWithoutEnd && lease != "0")
                {
                    status = "500 Internal Server Error";
                    body = "<s:Envelope><s:Body><s:Fault><detail><UPnPError><errorCode>725</errorCode><errorDescription>OnlyPermanentLeasesSupported</errorDescription>"
                           "</UPnPError></detail></s:Fault></s:Body></s:Envelope>";
                }
                else
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    mappings.push_back(Between(request, "<NewProtocol>", "</NewProtocol>") + " " +
                                       Between(request, "<NewExternalPort>", "</NewExternalPort>") + " " +
                                       Between(request, "<NewInternalClient>", "</NewInternalClient>"));
                    leases.push_back(lease);
                }
            }
            else if (request.find("#DeletePortMapping") != std::string::npos)
            {
                std::lock_guard<std::mutex> lock(mutex);
                removed.push_back(Between(request, "<NewProtocol>", "</NewProtocol>") + " " + Between(request, "<NewExternalPort>", "</NewExternalPort>"));
            }
            else if (request.find("#GetExternalIPAddress") != std::string::npos)
            {
                body = "<s:Envelope><s:Body><NewExternalIPAddress>203.0.113.7</NewExternalIPAddress></s:Body></s:Envelope>";
            }
            SendAll(client, "HTTP/1.1 " + status + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
            Close(client);
        }
    }
};
}

int main()
{
    FakeRouter router;
    router.Start();

    Gateway gateway;
    std::string error;
    CHECK(FindGateway(gateway, error, 2000, "127.0.0.1", router.ssdpPort));
    CHECK(gateway.host == "127.0.0.1" && gateway.port == router.httpPort && gateway.controlPath == "/ctl" && gateway.serviceType == Service);
    CHECK(ExternalAddress(gateway) == "203.0.113.7");
    CHECK(LocalAddressFor(gateway.host, gateway.port) == "127.0.0.1");

    const std::vector<std::pair<int, std::string>> ports = {{8700, "TCP"}, {8701, "UDP"}};
    CHECK(MapPorts(gateway, "192.168.1.9", ports, error));
    {
        std::lock_guard<std::mutex> lock(router.mutex);
        CHECK(router.mappings.size() == 2 && router.mappings[0] == "TCP 8700 192.168.1.9" && router.mappings[1] == "UDP 8701 192.168.1.9");
        // No port is asked for without an end: a game that crashes leaves nothing open past the lease
        CHECK(router.leases == std::vector<std::string>({"3600", "3600"}));
    }
    CHECK(UnmapPorts(gateway, ports));
    {
        std::lock_guard<std::mutex> lock(router.mutex);
        CHECK(router.removed.size() == 2 && router.removed[0] == "TCP 8700");
    }

    // A router that refuses says which port; one that does not answer the search says so in words
    router.refuse = true;
    CHECK(!MapPorts(gateway, "192.168.1.9", ports, error) && error.find("8700") != std::string::npos);
    router.mute = true;
    Gateway none;
    CHECK(!FindGateway(none, error, 400, "127.0.0.1", router.ssdpPort) && error.find("No router") != std::string::npos);
    router.refuse = router.mute = false;

    // A router that knows only leases without end is given one, and the caller is told (the port is then given back at the stop, as every port is)
    {
        router.onlyWithoutEnd = true;
        bool withoutEnd = false;
        CHECK(MapPorts(gateway, "192.168.1.9", {{8200, "TCP"}}, error, PortLeaseSeconds, &withoutEnd) && withoutEnd);
        std::lock_guard<std::mutex> lock(router.mutex);
        CHECK(router.leases.back() == "0" && router.mappings.back() == "TCP 8200 192.168.1.9");
        router.onlyWithoutEnd = false;
    }

    // A lease: the ports opened, asked for again before the lease runs out, and given back when it is closed
    {
        const size_t before = router.Count(&FakeRouter::mappings), removedBefore = router.Count(&FakeRouter::removed);
        PortLease::Options options;
        options.ssdpHost = "127.0.0.1";
        options.ssdpPort = router.ssdpPort;
        options.renewMs = 300;
        PortLease lease;
        lease.Open({{8200, "TCP"}, {8590, "TCP"}}, options);
        CHECK(lease.Busy() || lease.Held());
        for (int i = 0; i < 100 && !lease.Held(); i++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        CHECK(lease.Held() && lease.Status() == "Ports open. Your internet address: 203.0.113.7");
        CHECK(router.Count(&FakeRouter::mappings) == before + 2);
        for (int i = 0; i < 100 && router.Count(&FakeRouter::mappings) < before + 6; i++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        CHECK(router.Count(&FakeRouter::mappings) >= before + 6);   // asked for again, twice at least
        CHECK(router.Count(&FakeRouter::removed) == removedBefore);
        lease.Close(true);
        CHECK(!lease.Held() && lease.Status() == "The ports are closed again");
        std::lock_guard<std::mutex> lock(router.mutex);
        CHECK(router.removed.size() == removedBefore + 2 && router.removed[removedBefore] == "TCP 8200" && router.removed[removedBefore + 1] == "TCP 8590");
        // Only the two ports asked for: nothing else of this machine is sent for (no 53, 80 or 443)
        for (size_t i = before; i < router.mappings.size(); i++)
        {
            CHECK(router.mappings[i].find("TCP 8200 ") == 0 || router.mappings[i].find("TCP 8590 ") == 0);
        }
    }

    // A lease that goes out of scope (the game quits) gives its ports back too
    {
        const size_t removedBefore = router.Count(&FakeRouter::removed);
        {
            PortLease::Options options;
            options.ssdpHost = "127.0.0.1";
            options.ssdpPort = router.ssdpPort;
            PortLease lease;
            lease.Open({{8300, "TCP"}}, options);
            for (int i = 0; i < 100 && !lease.Held(); i++)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            CHECK(lease.Held());
        }
        CHECK(router.Count(&FakeRouter::removed) == removedBefore + 1);
    }

    // This computer's lobby (src/lobby_host.h): its two ports, the ones it listens on, are opened when it starts if the player asked, and given back when it stops
    {
        const size_t before = router.Count(&FakeRouter::mappings), removedBefore = router.Count(&FakeRouter::removed);
        PortLease::Options options;
        options.ssdpHost = "127.0.0.1";
        options.ssdpPort = router.ssdpPort;
        LobbyHost::UsePortOptions(options);
        LobbyHost::OpenPortsWhileHosting(true);
        CHECK(LobbyHost::PortsWanted() && !LobbyHost::PortsHeld() && LobbyHost::PortsStatus() == "The ports open when you host a game");
        CHECK(router.Count(&FakeRouter::mappings) == before);       // nothing listens yet: nothing is opened
        std::string problem;
        int lobbyPort = 0, gamePort = 0;
        Close(Listen(lobbyPort, true));
        Close(Listen(gamePort, true));
        const std::string lobbyText = "TCP " + std::to_string(lobbyPort) + " ", gameText = "TCP " + std::to_string(gamePort) + " ";
        CHECK(LobbyHost::Start(false, problem, lobbyPort, gamePort));
        for (int i = 0; i < 100 && !LobbyHost::PortsHeld(); i++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        CHECK(LobbyHost::PortsHeld());
        {
            std::lock_guard<std::mutex> lock(router.mutex);
            CHECK(router.mappings.size() == before + 2 && router.mappings[before].find(lobbyText) == 0 && router.mappings[before + 1].find(gameText) == 0);
            CHECK(router.leases.back() == "3600");
        }
        LobbyHost::Stop();
        for (int i = 0; i < 100 && router.Count(&FakeRouter::removed) < removedBefore + 2; i++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        CHECK(router.Count(&FakeRouter::removed) == removedBefore + 2 && !LobbyHost::PortsHeld());
        // Hosting again opens them again; switching the row off closes them while the lobby runs on
        CHECK(LobbyHost::Start(false, problem, lobbyPort, gamePort));
        for (int i = 0; i < 100 && !LobbyHost::PortsHeld(); i++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        CHECK(LobbyHost::PortsHeld());
        LobbyHost::OpenPortsWhileHosting(false);
        for (int i = 0; i < 100 && LobbyHost::PortsHeld(); i++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        CHECK(!LobbyHost::PortsHeld() && LobbyHost::Running() && router.Count(&FakeRouter::removed) == removedBefore + 4);
        LobbyHost::Stop();
    }

    router.Stop();
    if (g_failures == 0)
    {
        std::printf("online_upnp_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
