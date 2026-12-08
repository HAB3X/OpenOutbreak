// OpenOutbreak servers on the local network (online_lan.h)
#include "online_lan.h"

#include "online_protocol.h"

#include <chrono>

namespace Online
{
std::string BeaconText(const std::string& name, int directoryPort)
{
    Message m;
    m.verb = "OOBEACON";
    m.fields = {{"version", std::to_string(ProtocolVersion)}, {"name", name}, {"port", std::to_string(directoryPort)}};
    return Encode(m);
}

bool ParseBeacon(const std::string& text, const std::string& from, LanServer& server)
{
    Message m;
    if (!Decode(text, m) || m.verb != "OOBEACON" || m.GetInt("version", 0) != ProtocolVersion)
    {
        return false;
    }
    const int port = m.GetInt("port", 0);
    if (port < 1 || port > 65535 || m.Get("name").empty() || m.Get("name").size() > 40 || from.empty())
    {
        return false;
    }
    server.name = m.Get("name");
    server.address = from;
    server.port = port;
    return true;
}

void Beacon::Start(const std::string& name, int directoryPort, const std::string& target, int port)
{
    Stop();
    m_stop = false;
    m_thread = std::thread([this, name, directoryPort, target, port] {
        while (!m_stop)
        {
            SendUdp(target, port, BeaconText(name, directoryPort), true);
            for (int i = 0; i < 10 && !m_stop; i++)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
    });
}

void Beacon::Stop()
{
    m_stop = true;
    if (m_thread.joinable())
    {
        m_thread.join();
    }
}

std::vector<LanServer> Discover(int milliseconds, int port, bool loopbackOnly)
{
    std::vector<LanServer> found;
    int bound = port;
    const SocketHandle socket = ListenUdp(bound, loopbackOnly, true);
    if (socket == NoSocket)
    {
        return found;
    }
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (true)
    {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now()).count();
        if (left <= 0)
        {
            break;
        }
        std::string text, from;
        if (ReceiveUdp(socket, text, from, static_cast<int>(left)) != Wait::Data)
        {
            continue;
        }
        LanServer server;
        if (!ParseBeacon(text, from, server))
        {
            continue;
        }
        bool known = false;
        for (const LanServer& other : found)
        {
            known = known || (other.address == server.address && other.port == server.port);
        }
        if (!known)
        {
            found.push_back(server);
        }
    }
    Close(socket);
    return found;
}
}
