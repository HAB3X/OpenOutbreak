// Opening a server's ports on the router by UPnP (the router's Internet Gateway Device): find it, ask for each port to be sent to this machine, and
// give them back when the server stops. Nothing is sent beyond the local network's router. A router with UPnP off, or none, says so in words and the
// written help (src/native_online.cpp's Help page) tells the player to open the ports by hand.
//
// What is opened is only what this program listens on (the lobby's port and the game server's), and only for as long as it listens: each port is asked for with a
// lease of an hour, asked for again every half hour while the server runs, and given back when it stops or the game quits. A game that crashes leaves nothing open
// past the hour. (A router that only knows leases without end is given one, said so in the status, and the port is still given back at the stop.)
#pragma once

#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace Online
{
struct Gateway
{
    std::string host;          // the router's address
    int port = 0;              // its description's port
    std::string controlPath;   // where its port-mapping service takes requests
    std::string serviceType;   // urn:schemas-upnp-org:service:WANIPConnection:1 (or WANPPPConnection:1)
};

// Looks for the router: an SSDP search to `ssdpHost`:`ssdpPort` (the standard 239.255.255.250:1900), answered with where its description is
bool FindGateway(Gateway& gateway, std::string& error, int milliseconds = 2500, const std::string& ssdpHost = "239.255.255.250", int ssdpPort = 1900);
// The address this machine reaches the router from (the one to send ports to)
std::string LocalAddressFor(const std::string& host, int port);
// The router's address on the internet, "" when it will not say
std::string ExternalAddress(const Gateway& gateway);
using Ports = std::vector<std::pair<int, std::string>>;   // each a port and "TCP" or "UDP"
constexpr int PortLeaseSeconds = 3600;
// Each port sent to `localAddress` for `leaseSeconds`; false with `error` at the first the router refuses. `withoutEnd` is set when the router took the port only
// with a lease that never ends (its error 725)
bool MapPorts(const Gateway& gateway, const std::string& localAddress, const Ports& ports, std::string& error, int leaseSeconds = PortLeaseSeconds,
              bool* withoutEnd = nullptr);
bool UnmapPorts(const Gateway& gateway, const Ports& ports);

// A server's ports kept open on the router while the server runs. Open and Close return at once (the router is spoken to on a thread of the lease's own); the
// destructor gives the ports back and waits for the router's answer, a few seconds at most
class PortLease
{
public:
    struct Options
    {
        int leaseSeconds = PortLeaseSeconds;
        int renewMs = PortLeaseSeconds * 500;   // half the lease
        int findMs = 2500;
        std::string ssdpHost = "239.255.255.250";
        int ssdpPort = 1900;
    };
    PortLease() = default;
    ~PortLease();
    PortLease(const PortLease&) = delete;
    PortLease& operator=(const PortLease&) = delete;

    void Open(const Ports& ports, const Options& options);
    void Open(const Ports& ports) { Open(ports, Options()); }
    // The ports are given back. `wait`: not before the router has answered
    void Close(bool wait = false);
    bool Busy();          // the router is being spoken to
    bool Held();          // the ports are open
    std::string Status(); // one line for the screen

private:
    void Run(Ports ports, Options options);
    std::mutex m_mutex;
    std::condition_variable m_wake;
    std::thread m_thread;
    bool m_stop = false, m_busy = false, m_held = false;
    std::string m_status = "Not tried";
};
}
