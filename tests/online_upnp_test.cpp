// Opening ports by UPnP (src/online_upnp.h) against a router made up here: it answers the search, describes itself and takes the port requests.
// Nothing leaves the loopback.
#include "online_socket.h"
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
    std::atomic<bool> stop{false};
    std::mutex mutex;
    std::vector<std::string> mappings;   // "TCP 8700 192.168.1.9" as added
    std::vector<std::string> removed;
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
                if (refuse)
                {
                    status = "500 Internal Server Error";
                }
                else
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    mappings.push_back(Between(request, "<NewProtocol>", "</NewProtocol>") + " " +
                                       Between(request, "<NewExternalPort>", "</NewExternalPort>") + " " +
                                       Between(request, "<NewInternalClient>", "</NewInternalClient>"));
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
    CHECK(!ServerPorts().empty());

    router.Stop();
    if (g_failures == 0)
    {
        std::printf("online_upnp_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
