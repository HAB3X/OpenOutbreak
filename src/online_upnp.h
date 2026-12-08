// Opening a server's ports on the router by UPnP (the router's Internet Gateway Device): find it, ask for each port to be sent to this machine, and
// give them back when the server stops. Nothing is sent beyond the local network's router. A router with UPnP off, or none, says so in words and the
// written help (src/native_online.cpp's Help page) tells the player to open the ports by hand.
#pragma once

#include <string>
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
// Each (port, "TCP" or "UDP") sent to `localAddress`; false with `error` at the first the router refuses
bool MapPorts(const Gateway& gateway, const std::string& localAddress, const std::vector<std::pair<int, std::string>>& ports, std::string& error);
bool UnmapPorts(const Gateway& gateway, const std::vector<std::pair<int, std::string>>& ports);

// The ports a server needs (the directory, the local network's announcement, and what the game's own lobby uses on an OpenOutbreak server)
std::vector<std::pair<int, std::string>> ServerPorts();
}
