// OpenOutbreak servers on the local network: a server says where it is (a short UDP message each second), and the browser listens for a moment.
// No accounts and nothing leaves the network: the message goes to the broadcast address of the network the machine is on.
#pragma once

#include "online_socket.h"

#include <atomic>
#include <string>
#include <thread>
#include <vector>

namespace Online
{
constexpr int LanPort = 8701;

struct LanServer
{
    std::string name;
    std::string address;   // where the message came from
    int port = 0;          // the server's directory port
};

// The message a server sends, and its reading (false for anything else)
std::string BeaconText(const std::string& name, int directoryPort);
bool ParseBeacon(const std::string& text, const std::string& from, LanServer& server);

// Announces a server until stopped; `target` is the broadcast address (255.255.255.255), or another for a test
class Beacon
{
public:
    ~Beacon() { Stop(); }
    void Start(const std::string& name, int directoryPort, const std::string& target = "255.255.255.255", int port = LanPort);
    void Stop();

private:
    std::thread m_thread;
    std::atomic<bool> m_stop{false};
};

// Listens for `milliseconds` and returns the servers heard (each once)
std::vector<LanServer> Discover(int milliseconds, int port = LanPort, bool loopbackOnly = false);
}
