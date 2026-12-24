// Opening a server's ports on the router by UPnP (online_upnp.h)
#include "online_upnp.h"

#include "online_lan.h"
#include "online_protocol.h"
#include "online_socket.h"

#include <chrono>
#include <cstdlib>
#include <system_error>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace Online
{
namespace
{
std::string Lower(std::string text)
{
    for (char& ch : text)
    {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return text;
}

// The header `name` of an HTTP-like message (SSDP or HTTP), "" when it has none
std::string Header(const std::string& text, const std::string& name)
{
    const std::string lower = Lower(text), wanted = Lower(name) + ":";
    size_t at = 0;
    while ((at = lower.find(wanted, at)) != std::string::npos)
    {
        if (at == 0 || lower[at - 1] == '\n')
        {
            size_t start = at + wanted.size();
            while (start < text.size() && text[start] == ' ')
            {
                start++;
            }
            const size_t end = text.find_first_of("\r\n", start);
            return text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        }
        at += wanted.size();
    }
    return "";
}

// "http://host:port/path" in pieces
bool SplitUrl(const std::string& url, std::string& host, int& port, std::string& path)
{
    if (url.compare(0, 7, "http://") != 0)
    {
        return false;
    }
    const size_t slash = url.find('/', 7);
    const std::string hostPort = url.substr(7, slash == std::string::npos ? std::string::npos : slash - 7);
    path = slash == std::string::npos ? "/" : url.substr(slash);
    const size_t colon = hostPort.find(':');
    host = hostPort.substr(0, colon);
    port = colon == std::string::npos ? 80 : std::atoi(hostPort.c_str() + colon + 1);
    return !host.empty() && port > 0 && port < 65536;
}

// One HTTP request, the whole reply read (the connection is closed after it); the body into `body`, the status number returned (0: no answer)
int Http(const std::string& host, int port, const std::string& request, std::string& body)
{
    std::string error;
    const SocketHandle socket = Connect(host, port, 2000, error);
    if (socket == NoSocket || !SendAll(socket, request))
    {
        Close(socket);
        return 0;
    }
    std::string reply;
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    while (std::chrono::steady_clock::now() < end)
    {
        if (Receive(socket, reply, 500, 8192) == Wait::Closed)
        {
            break;
        }
        // (a router that keeps the connection open has still said everything once the length it named is here)
        const size_t head = reply.find("\r\n\r\n");
        const std::string length = head == std::string::npos ? "" : Header(reply.substr(0, head + 2), "content-length");
        if (!length.empty() && reply.size() >= head + 4 + static_cast<size_t>(std::atoi(length.c_str())))
        {
            break;
        }
        if (reply.size() > 256 * 1024)
        {
            break;   // no router's answer is this long
        }
    }
    Close(socket);
    if (reply.compare(0, 5, "HTTP/") != 0 || reply.size() < 12)
    {
        return 0;
    }
    const size_t split = reply.find("\r\n\r\n");
    body = split == std::string::npos ? "" : reply.substr(split + 4);
    return std::atoi(reply.c_str() + 9);
}

// The text between <tag> and </tag> after `from`
std::string Tag(const std::string& xml, const std::string& tag, size_t from = 0)
{
    const size_t open = xml.find("<" + tag + ">", from);
    if (open == std::string::npos)
    {
        return "";
    }
    const size_t start = open + tag.size() + 2;
    const size_t close = xml.find("</" + tag + ">", start);
    return close == std::string::npos ? "" : xml.substr(start, close - start);
}

std::string Soap(const Gateway& gateway, const std::string& action, const std::string& arguments, std::string& body, int& status)
{
    const std::string envelope =
        "<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
        "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:" + action + " xmlns:u=\"" + gateway.serviceType + "\">" +
        arguments + "</u:" + action + "></s:Body></s:Envelope>";
    const std::string request = "POST " + gateway.controlPath + " HTTP/1.1\r\nHost: " + gateway.host + ":" + std::to_string(gateway.port) +
                                "\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + gateway.serviceType + "#" + action +
                                "\"\r\nContent-Length: " + std::to_string(envelope.size()) + "\r\nConnection: close\r\n\r\n" + envelope;
    status = Http(gateway.host, gateway.port, request, body);
    return body;
}
}

bool FindGateway(Gateway& gateway, std::string& error, int milliseconds, const std::string& ssdpHost, int ssdpPort)
{
    int port = 0;
    const SocketHandle socket = ListenUdp(port, false, false);
    if (socket == NoSocket)
    {
        error = "No network to look for a router on";
        return false;
    }
    // (sent from the socket the answer is read on: the router answers the port the search came from)
    const std::string search = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\n"
                               "ST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\n";
    if (!SendUdpFrom(socket, ssdpHost, ssdpPort, search))
    {
        Close(socket);
        error = "The search for a router could not be sent";
        return false;
    }
    std::string location;
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (location.empty())
    {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now()).count();
        if (left <= 0)
        {
            break;
        }
        std::string reply, from;
        if (ReceiveUdp(socket, reply, from, static_cast<int>(left)) == Wait::Data)
        {
            location = Header(reply, "location");
        }
    }
    Close(socket);
    std::string host, path;
    int hostPort = 0;
    if (location.empty() || !SplitUrl(location, host, hostPort, path))
    {
        error = "No router answered. Open the ports by hand (see below)";
        return false;
    }
    std::string xml;
    const std::string get = "GET " + path + " HTTP/1.1\r\nHost: " + host + ":" + std::to_string(hostPort) + "\r\nConnection: close\r\n\r\n";
    if (Http(host, hostPort, get, xml) != 200)
    {
        error = "The router did not give its description";
        return false;
    }
    for (const char* service : {"urn:schemas-upnp-org:service:WANIPConnection:1", "urn:schemas-upnp-org:service:WANPPPConnection:1"})
    {
        const size_t at = xml.find(std::string("<serviceType>") + service + "</serviceType>");
        if (at == std::string::npos)
        {
            continue;
        }
        const std::string control = Tag(xml, "controlURL", at);
        if (control.empty())
        {
            continue;
        }
        gateway.host = host;
        gateway.port = hostPort;
        gateway.controlPath = control[0] == '/' ? control : "/" + control;
        gateway.serviceType = service;
        return true;
    }
    error = "The router has no port-mapping service";
    return false;
}

std::string LocalAddressFor(const std::string& host, int port)
{
    std::string error;
    const SocketHandle socket = Connect(host, port, 1500, error);
    if (socket == NoSocket)
    {
        return "";
    }
    sockaddr_in me = {};
    socklen_t size = sizeof(me);
    char text[INET_ADDRSTRLEN] = {};
    const bool ok = getsockname(static_cast<int>(socket), reinterpret_cast<sockaddr*>(&me), &size) == 0 &&
                    inet_ntop(AF_INET, &me.sin_addr, text, sizeof(text)) != nullptr;
    Close(socket);
    return ok ? text : "";
}

std::string ExternalAddress(const Gateway& gateway)
{
    std::string body;
    int status;
    Soap(gateway, "GetExternalIPAddress", "", body, status);
    return status == 200 ? Tag(body, "NewExternalIPAddress") : "";
}

bool MapPorts(const Gateway& gateway, const std::string& localAddress, const Ports& ports, std::string& error, int leaseSeconds, bool* withoutEnd)
{
    if (withoutEnd != nullptr)
    {
        *withoutEnd = false;
    }
    for (const auto& [port, protocol] : ports)
    {
        const std::string number = std::to_string(port);
        auto ask = [&](int lease, std::string& body) {
            const std::string arguments = "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + number + "</NewExternalPort><NewProtocol>" + protocol +
                                          "</NewProtocol><NewInternalPort>" + number + "</NewInternalPort><NewInternalClient>" + localAddress +
                                          "</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>OpenOutbreak</NewPortMappingDescription>"
                                          "<NewLeaseDuration>" + std::to_string(lease) + "</NewLeaseDuration>";
            int status;
            Soap(gateway, "AddPortMapping", arguments, body, status);
            return status;
        };
        std::string body;
        int status = ask(leaseSeconds, body);
        if (status != 200 && leaseSeconds != 0 && Tag(body, "errorCode") == "725")
        {
            // OnlyPermanentLeasesSupported: this router keeps a port until it is given back, which the lease's owner does at the stop
            status = ask(0, body);
            if (status == 200 && withoutEnd != nullptr)
            {
                *withoutEnd = true;
            }
        }
        if (status != 200)
        {
            error = status == 0 ? "The router did not answer" : "The router refused port " + number + " (" + protocol + ")";
            return false;
        }
    }
    return true;
}

bool UnmapPorts(const Gateway& gateway, const Ports& ports)
{
    bool all = true;
    for (const auto& [port, protocol] : ports)
    {
        const std::string arguments = "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(port) + "</NewExternalPort><NewProtocol>" +
                                      protocol + "</NewProtocol>";
        std::string body;
        int status;
        Soap(gateway, "DeletePortMapping", arguments, body, status);
        all = all && status == 200;
    }
    return all;
}

PortLease::~PortLease() { Close(true); }

bool PortLease::Busy()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_busy;
}

bool PortLease::Held()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_held;
}

std::string PortLease::Status()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status;
}

void PortLease::Open(const Ports& ports, const Options& options)
{
    Close(true);
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stop = false;
        m_busy = true;
        m_status = "Looking for your router...";
    }
    try
    {
        m_thread = std::thread([this, ports, options] { Run(ports, options); });
    }
    catch (const std::system_error&)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_busy = false;
        m_status = "The router could not be asked";
    }
}

void PortLease::Close(bool wait)
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stop = true;
    }
    m_wake.notify_all();
    if (wait && m_thread.joinable())
    {
        m_thread.join();
    }
}

// The lease's thread: the ports opened, asked for again before each lease runs out, and given back at the stop
void PortLease::Run(Ports ports, Options options)
{
    auto say = [this](const std::string& status, bool busy, bool held) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_status = status;
        m_busy = busy;
        m_held = held;
    };
    Gateway gateway;
    std::string error;
    if (!FindGateway(gateway, error, options.findMs, options.ssdpHost, options.ssdpPort))
    {
        say(error, false, false);
        return;
    }
    const std::string local = LocalAddressFor(gateway.host, gateway.port);
    if (local.empty())
    {
        say("Found the router, but not this machine's address on it", false, false);
        return;
    }
    bool withoutEnd = false;
    if (!MapPorts(gateway, local, ports, error, options.leaseSeconds, &withoutEnd))
    {
        UnmapPorts(gateway, ports);   // (those before the one refused)
        say(error, false, false);
        return;
    }
    const std::string outside = ExternalAddress(gateway);
    say(outside.empty() ? "Ports opened to " + local : "Ports open. Your internet address: " + outside, false, true);
    while (true)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (m_wake.wait_for(lock, std::chrono::milliseconds(options.renewMs), [this] { return m_stop; }))
        {
            break;
        }
        lock.unlock();
        if (!withoutEnd && !MapPorts(gateway, local, ports, error, options.leaseSeconds))
        {
            say("The router stopped keeping the ports open", false, false);
            UnmapPorts(gateway, ports);
            return;
        }
    }
    say("Closing the ports...", true, true);
    const bool closed = UnmapPorts(gateway, ports);
    say(closed ? "The ports are closed again" : withoutEnd ? "The router would not close the ports: close them by hand" : "The router did not answer: the ports close within the hour", false, false);
}
}
