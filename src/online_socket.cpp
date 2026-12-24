// Plain TCP sockets for the room directory (online_socket.h)
#include "online_socket.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <cerrno>
#include <cstring>
#include <mutex>

namespace Online
{
namespace
{
#ifdef _WIN32
using Native = SOCKET;
void Startup()
{
    static std::once_flag once;
    std::call_once(once, [] {
        WSADATA data;
        WSAStartup(MAKEWORD(2, 2), &data);
    });
}
int PollOne(Native s, short events, int ms)
{
    WSAPOLLFD p = {s, events, 0};
    const int r = WSAPoll(&p, 1, ms);
    return r > 0 ? p.revents : r;
}
void CloseNative(Native s) { closesocket(s); }
#else
using Native = int;
void Startup() {}
int PollOne(Native s, short events, int ms)
{
    pollfd p = {s, events, 0};
    const int r = poll(&p, 1, ms);
    return r > 0 ? p.revents : r;
}
void CloseNative(Native s) { close(s); }
#endif
Native N(SocketHandle s) { return static_cast<Native>(s); }

// What every connected socket is given: no delay on small messages, no signal when the peer is gone (Apple has no flag for a send, only this option), and a
// limit on how long a send may wait for a peer that has stopped reading
void Prepare(Native s)
{
    int one = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&one), sizeof(one));
#ifdef SO_NOSIGPIPE
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, reinterpret_cast<const char*>(&one), sizeof(one));
#endif
    // A peer that is gone without a word (a laptop lid closed, a cable pulled) is found by the system's own probes, in about a minute, and its connection ends
    setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, reinterpret_cast<const char*>(&one), sizeof(one));
    const int idle = 30;
#if defined(TCP_KEEPALIVE)
    setsockopt(s, IPPROTO_TCP, TCP_KEEPALIVE, reinterpret_cast<const char*>(&idle), sizeof(idle));
#elif defined(TCP_KEEPIDLE)
    setsockopt(s, IPPROTO_TCP, TCP_KEEPIDLE, reinterpret_cast<const char*>(&idle), sizeof(idle));
#endif
#if defined(TCP_KEEPINTVL) && defined(TCP_KEEPCNT)
    const int every = 10, tries = 3;
    setsockopt(s, IPPROTO_TCP, TCP_KEEPINTVL, reinterpret_cast<const char*>(&every), sizeof(every));
    setsockopt(s, IPPROTO_TCP, TCP_KEEPCNT, reinterpret_cast<const char*>(&tries), sizeof(tries));
#else
    (void)idle;
#endif
#ifdef _WIN32
    const DWORD limit = SendTimeoutMs;
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&limit), sizeof(limit));
#else
    const timeval limit = {SendTimeoutMs / 1000, (SendTimeoutMs % 1000) * 1000};
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof(limit));
#endif
}

#ifdef MSG_NOSIGNAL
constexpr int SendFlags = MSG_NOSIGNAL;
#else
constexpr int SendFlags = 0;
#endif

bool WouldWait()
{
#ifdef _WIN32
    return WSAGetLastError() == WSAEWOULDBLOCK;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
#endif
}

std::string Dotted(const sockaddr_in& address)
{
    char text[INET_ADDRSTRLEN] = {};
    return inet_ntop(AF_INET, &address.sin_addr, text, sizeof(text)) != nullptr ? text : "";
}
}

SocketHandle Listen(int& port, bool loopbackOnly)
{
    Startup();
    const Native s = socket(AF_INET, SOCK_STREAM, 0);
    if (static_cast<intptr_t>(s) < 0)
    {
        return NoSocket;
    }
    int one = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&one), sizeof(one));
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(loopbackOnly ? INADDR_LOOPBACK : INADDR_ANY);
    address.sin_port = htons(static_cast<uint16_t>(port));
    socklen_t size = sizeof(address);
    if (bind(s, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 || listen(s, 16) != 0 ||
        getsockname(s, reinterpret_cast<sockaddr*>(&address), &size) != 0)
    {
        CloseNative(s);
        return NoSocket;
    }
    port = ntohs(address.sin_port);
    return static_cast<SocketHandle>(s);
}

SocketHandle Accept(SocketHandle listener, int milliseconds)
{
    if (PollOne(N(listener), POLLIN, milliseconds) <= 0)
    {
        return NoSocket;
    }
    const Native s = accept(N(listener), nullptr, nullptr);
    if (static_cast<intptr_t>(s) < 0)
    {
        return NoSocket;
    }
    Prepare(s);
    return static_cast<SocketHandle>(s);
}

void SetNonBlocking(SocketHandle socket)
{
#ifdef _WIN32
    u_long on = 1;
    ioctlsocket(N(socket), FIONBIO, &on);
#else
    fcntl(N(socket), F_SETFL, fcntl(N(socket), F_GETFL, 0) | O_NONBLOCK);
#endif
}

SocketHandle AcceptNow(SocketHandle listener, std::string& address)
{
    sockaddr_in peer = {};
    socklen_t size = sizeof(peer);
    const Native s = accept(N(listener), reinterpret_cast<sockaddr*>(&peer), &size);
    if (static_cast<intptr_t>(s) < 0)
    {
        return NoSocket;
    }
    Prepare(s);
    SetNonBlocking(static_cast<SocketHandle>(s));
    address = Dotted(peer);
    return static_cast<SocketHandle>(s);
}

std::string PeerAddress(SocketHandle socket)
{
    sockaddr_in peer = {};
    socklen_t size = sizeof(peer);
    return getpeername(N(socket), reinterpret_cast<sockaddr*>(&peer), &size) == 0 ? Dotted(peer) : "";
}

Now SendSome(SocketHandle socket, const char* data, size_t size, size_t& count)
{
    count = 0;
    const auto n = send(N(socket), data, static_cast<int>(size), SendFlags);
    if (n > 0)
    {
        count = static_cast<size_t>(n);
        return Now::Some;
    }
    return n < 0 && WouldWait() ? Now::None : Now::Gone;
}

Now ReceiveSome(SocketHandle socket, std::string& out, size_t max, size_t& count)
{
    count = 0;
    const size_t before = out.size();
    out.resize(before + max);
    const auto n = recv(N(socket), out.data() + before, static_cast<int>(max), 0);
    out.resize(before + (n > 0 ? static_cast<size_t>(n) : 0));
    if (n > 0)
    {
        count = static_cast<size_t>(n);
        return Now::Some;
    }
    return n < 0 && WouldWait() ? Now::None : Now::Gone;
}

void PollMany(std::vector<PollItem>& items, int milliseconds)
{
#ifdef _WIN32
    std::vector<WSAPOLLFD> fds(items.size());
#else
    std::vector<pollfd> fds(items.size());
#endif
    for (size_t i = 0; i < items.size(); i++)
    {
        fds[i].fd = N(items[i].socket);
        fds[i].events = static_cast<short>((items[i].read ? POLLIN : 0) | (items[i].write ? POLLOUT : 0));
        fds[i].revents = 0;
    }
#ifdef _WIN32
    const int ready = fds.empty() ? (Sleep(static_cast<DWORD>(milliseconds)), 0) : WSAPoll(fds.data(), static_cast<ULONG>(fds.size()), milliseconds);
#else
    const int ready = poll(fds.data(), static_cast<nfds_t>(fds.size()), milliseconds);
#endif
    for (size_t i = 0; i < items.size(); i++)
    {
        const short found = ready > 0 ? fds[i].revents : 0;
        items[i].readable = (found & (POLLIN | POLLHUP)) != 0;   // (a peer that has closed is found by the read that follows)
        items[i].writable = (found & POLLOUT) != 0;
        items[i].gone = (found & (POLLERR | POLLNVAL)) != 0;
    }
}

std::string ResolveAddress(const std::string& host, std::string& error)
{
    Startup();
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || found == nullptr)
    {
        error = "The address " + host + " cannot be found";
        return "";
    }
    char text[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(found->ai_addr)->sin_addr, text, sizeof(text));
    freeaddrinfo(found);
    return text;
}

SocketHandle Connect(const std::string& host, int port, int milliseconds, std::string& error)
{
    Startup();
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found) != 0 || found == nullptr)
    {
        error = "The address " + host + " cannot be found";
        return NoSocket;
    }
    const Native s = socket(found->ai_family, found->ai_socktype, 0);
    if (static_cast<intptr_t>(s) < 0)
    {
        freeaddrinfo(found);
        error = "No socket";
        return NoSocket;
    }
#ifdef _WIN32
    u_long nonblocking = 1;
    ioctlsocket(s, FIONBIO, &nonblocking);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
    connect(s, found->ai_addr, static_cast<socklen_t>(found->ai_addrlen));
    freeaddrinfo(found);
    const int ready = PollOne(s, POLLOUT, milliseconds);
    int failure = 0;
    socklen_t size = sizeof(failure);
    getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&failure), &size);
    if (ready <= 0 || failure != 0)
    {
        CloseNative(s);
        error = ready == 0 ? "No answer from " + host : "Cannot connect to " + host;
        return NoSocket;
    }
#ifdef _WIN32
    nonblocking = 0;
    ioctlsocket(s, FIONBIO, &nonblocking);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) & ~O_NONBLOCK);
#endif
    Prepare(s);
    return static_cast<SocketHandle>(s);
}

void Close(SocketHandle socket)
{
    if (socket != NoSocket)
    {
        CloseNative(N(socket));
    }
}

bool SendAll(SocketHandle socket, const std::string& data)
{
    size_t sent = 0;
    while (sent < data.size())
    {
        // (a peer that takes nothing for SendTimeoutMs ends the wait with an error: the send limit Prepare set)
        const auto n = send(N(socket), data.data() + sent, static_cast<int>(data.size() - sent), SendFlags);
        if (n <= 0)
        {
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}

Wait Receive(SocketHandle socket, std::string& out, int milliseconds, size_t max)
{
    const int ready = PollOne(N(socket), POLLIN, milliseconds);
    if (ready == 0)
    {
        return Wait::Timeout;
    }
    if (ready < 0)
    {
        return Wait::Closed;
    }
    std::string buffer(max, '\0');
    const auto n = recv(N(socket), buffer.data(), static_cast<int>(max), 0);
    if (n <= 0)
    {
        return Wait::Closed;
    }
    out.append(buffer, 0, static_cast<size_t>(n));
    return Wait::Data;
}

SocketHandle ListenUdp(int& port, bool loopbackOnly, bool shared)
{
    Startup();
    const Native s = socket(AF_INET, SOCK_DGRAM, 0);
    if (static_cast<intptr_t>(s) < 0)
    {
        return NoSocket;
    }
    if (shared)
    {
        int one = 1;
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&one), sizeof(one));
#ifdef SO_REUSEPORT
        setsockopt(s, SOL_SOCKET, SO_REUSEPORT, reinterpret_cast<const char*>(&one), sizeof(one));
#endif
    }
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(loopbackOnly ? INADDR_LOOPBACK : INADDR_ANY);
    address.sin_port = htons(static_cast<uint16_t>(port));
    socklen_t size = sizeof(address);
    if (bind(s, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 || getsockname(s, reinterpret_cast<sockaddr*>(&address), &size) != 0)
    {
        CloseNative(s);
        return NoSocket;
    }
    port = ntohs(address.sin_port);
    return static_cast<SocketHandle>(s);
}

bool SendUdp(const std::string& host, int port, const std::string& data, bool broadcast)
{
    Startup();
    const Native s = socket(AF_INET, SOCK_DGRAM, 0);
    if (static_cast<intptr_t>(s) < 0)
    {
        return false;
    }
    int on = broadcast ? 1 : 0;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&on), sizeof(on));
    sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_port = htons(static_cast<uint16_t>(port));
    const bool valid = inet_pton(AF_INET, host.c_str(), &to.sin_addr) == 1;
    const bool sent = valid && sendto(s, data.data(), static_cast<int>(data.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof(to)) ==
                                   static_cast<decltype(sendto(s, nullptr, 0, 0, nullptr, 0))>(data.size());
    CloseNative(s);
    return sent;
}

std::string OwnAddress()
{
    Startup();
    const Native s = socket(AF_INET, SOCK_DGRAM, 0);
    if (static_cast<intptr_t>(s) < 0)
    {
        return "";
    }
    // A UDP socket "connected" to an address sends nothing; it only makes the system pick the interface that address is reached by
    sockaddr_in remote = {};
    remote.sin_family = AF_INET;
    remote.sin_port = htons(9);
    inet_pton(AF_INET, "192.0.2.1", &remote.sin_addr);
    sockaddr_in me = {};
    socklen_t size = sizeof(me);
    char text[INET_ADDRSTRLEN] = {};
    const bool ok = connect(s, reinterpret_cast<sockaddr*>(&remote), sizeof(remote)) == 0 && getsockname(s, reinterpret_cast<sockaddr*>(&me), &size) == 0 &&
                    inet_ntop(AF_INET, &me.sin_addr, text, sizeof(text)) != nullptr;
    CloseNative(s);
    return ok ? text : "";
}

Wait ReceiveUdp(SocketHandle socket, std::string& out, std::string& from, int milliseconds, int* fromPort)
{
    const int ready = PollOne(N(socket), POLLIN, milliseconds);
    if (ready == 0)
    {
        return Wait::Timeout;
    }
    if (ready < 0)
    {
        return Wait::Closed;
    }
    char buffer[1024];
    sockaddr_in sender = {};
    socklen_t size = sizeof(sender);
    const auto n = recvfrom(N(socket), buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr*>(&sender), &size);
    if (n < 0)
    {
        return Wait::Closed;
    }
    out.assign(buffer, static_cast<size_t>(n));
    char text[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &sender.sin_addr, text, sizeof(text));
    from = text;
    if (fromPort != nullptr)
    {
        *fromPort = ntohs(sender.sin_port);
    }
    return Wait::Data;
}

bool SendUdpFrom(SocketHandle socket, const std::string& host, int port, const std::string& data)
{
    sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, host.c_str(), &to.sin_addr) != 1)
    {
        return false;
    }
    const auto n = sendto(N(socket), data.data(), static_cast<int>(data.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof(to));
    return n == static_cast<decltype(n)>(data.size());
}
}
