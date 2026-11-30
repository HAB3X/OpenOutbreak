// macOS's side of hostnet.h: BSD sockets, the routing table (sysctl) for the default route, the resolver's configuration for
// the DNS servers
#include "hostnet.h"

#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <net/route.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <resolv.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include <algorithm>

namespace Ps2::AveTcp::Net
{
namespace
{
int Fd(Socket s) { return static_cast<int>(s); }

Error Classify(int code)
{
    switch (code)
    {
    case 0:
        return {Failure::None, 0};
    case EAGAIN:
    case EINPROGRESS:
        return {Failure::WouldBlock, code};
    case ETIMEDOUT:
        return {Failure::TimedOut, code};
    case ECONNRESET:
        return {Failure::Reset, code};
    case ECONNREFUSED:
        return {Failure::Refused, code};
    default:
        return {Failure::Other, code};
    }
}
}

// The default route's gateway and interface (the routing table as sysctl gives it), and that interface's IPv4 address
HostNetwork ReadHost()
{
    HostNetwork net;
    int mib[6] = {CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_FLAGS, RTF_GATEWAY};
    size_t size = 0;
    unsigned index = 0;
    if (sysctl(mib, 6, nullptr, &size, nullptr, 0) == 0 && size > 0)
    {
        std::vector<char> table(size);
        if (sysctl(mib, 6, table.data(), &size, nullptr, 0) == 0)
        {
            for (size_t at = 0; at < size;)
            {
                auto* rtm = reinterpret_cast<rt_msghdr*>(table.data() + at);
                auto* dst = reinterpret_cast<sockaddr_in*>(rtm + 1);
                if ((rtm->rtm_addrs & RTA_DST) && (rtm->rtm_addrs & RTA_GATEWAY) && dst->sin_family == AF_INET &&
                    dst->sin_addr.s_addr == 0)
                {
                    auto* gw = reinterpret_cast<sockaddr_in*>(reinterpret_cast<char*>(dst) +
                                                              ((dst->sin_len + 3) & ~3u));
                    if (gw->sin_family == AF_INET)
                    {
                        net.router = gw->sin_addr.s_addr;
                        index = rtm->rtm_index;
                        break;
                    }
                }
                at += rtm->rtm_msglen;
            }
        }
    }
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0)
    {
        for (ifaddrs* a = list; a != nullptr; a = a->ifa_next)
        {
            if (a->ifa_addr == nullptr || a->ifa_addr->sa_family != AF_INET || (a->ifa_flags & IFF_LOOPBACK) ||
                !(a->ifa_flags & IFF_UP) || (index != 0 && if_nametoindex(a->ifa_name) != index))
            {
                continue;
            }
            net.address = reinterpret_cast<sockaddr_in*>(a->ifa_addr)->sin_addr.s_addr;
            net.mask = reinterpret_cast<sockaddr_in*>(a->ifa_netmask)->sin_addr.s_addr;
            net.broadcast = net.address | ~net.mask;
            break;
        }
        freeifaddrs(list);
    }
    struct __res_state state = {};
    if (res_ninit(&state) == 0)
    {
        for (int n = 0, k = 0; n < state.nscount && k < 2; n++)
        {
            if (state.nsaddr_list[n].sin_family == AF_INET)
            {
                net.dns[k++] = state.nsaddr_list[n].sin_addr.s_addr;
            }
        }
        net.domain = state.defdname;
        res_ndestroy(&state);
    }
    return net;
}

Error LastError() { return Classify(errno); }

Error PendingError(Socket s)
{
    int error = 0;
    socklen_t size = sizeof(error);
    getsockopt(Fd(s), SOL_SOCKET, SO_ERROR, &error, &size);
    return Classify(error);
}

std::string ErrorText(const Error& error) { return strerror(error.code); }

Socket OpenTcp()
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
    {
        return NoSocket;
    }
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
    const int on = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
    return fd;
}

Socket OpenUdp()
{
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    return fd < 0 ? NoSocket : fd;
}

void Close(Socket s) { close(Fd(s)); }

void Abort(Socket s)
{
    linger hard{1, 0};
    setsockopt(Fd(s), SOL_SOCKET, SO_LINGER, &hard, sizeof(hard));
    close(Fd(s));
}

bool Bind(Socket s, u16 port)
{
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = port;
    return bind(Fd(s), reinterpret_cast<sockaddr*>(&local), sizeof(local)) == 0;
}

bool Connect(Socket s, u32 address, u16 port)
{
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = address;
    to.sin_port = port;
    return connect(Fd(s), reinterpret_cast<sockaddr*>(&to), sizeof(to)) == 0 || errno == EINPROGRESS;
}

bool Ready(Socket s, bool write, int milliseconds)
{
    pollfd p{Fd(s), static_cast<short>(write ? POLLOUT : POLLIN), 0};
    return poll(&p, 1, milliseconds) > 0;
}

long Send(Socket s, const void* data, size_t size) { return send(Fd(s), data, size, 0); }

long Receive(Socket s, void* buffer, size_t size, bool peek) { return recv(Fd(s), buffer, size, peek ? MSG_PEEK : 0); }

long SendTo(Socket s, const void* data, size_t size, u32 address, u16 port)
{
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = port;
    to.sin_addr.s_addr = address;
    return sendto(Fd(s), data, size, 0, reinterpret_cast<sockaddr*>(&to), sizeof(to));
}

int BytesWaiting(Socket s)
{
    int waiting = 0;
    return ioctl(Fd(s), FIONREAD, &waiting) == 0 ? waiting : 0;
}

// The send buffer's size less what's queued in it
int SendRoom(Socket s)
{
    int queued = 0, room = 0;
    socklen_t size = sizeof(int);
    getsockopt(Fd(s), SOL_SOCKET, SO_NWRITE, &queued, &size);
    size = sizeof(int);
    getsockopt(Fd(s), SOL_SOCKET, SO_SNDBUF, &room, &size);
    return std::max(room - queued, 0);
}

void ShutdownSend(Socket s) { shutdown(Fd(s), SHUT_WR); }

u16 LocalPort(Socket s)
{
    sockaddr_in local{};
    socklen_t size = sizeof(local);
    getsockname(Fd(s), reinterpret_cast<sockaddr*>(&local), &size);
    return local.sin_port;
}

bool SetOption(Socket s, Option option, int value, const char*& name)
{
    int level = IPPROTO_TCP, code = 0;
    switch (option)
    {
    case Option::NoDelay:
        code = TCP_NODELAY, name = "TCP_NODELAY";
        break;
    case Option::KeepAlive:
        level = SOL_SOCKET, code = SO_KEEPALIVE, name = "SO_KEEPALIVE";
        break;
    case Option::KeepIdle:
        code = TCP_KEEPALIVE, name = "TCP_KEEPALIVE";
        break;
    case Option::KeepInterval:
        code = TCP_KEEPINTVL, name = "TCP_KEEPINTVL";
        break;
    case Option::KeepCount:
        code = TCP_KEEPCNT, name = "TCP_KEEPCNT";
        break;
    }
    return setsockopt(Fd(s), level, code, &value, sizeof(value)) == 0;
}

Socket Listen(u32 address, u16& port)
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = address;
    socklen_t size = sizeof(a);
    if (fd < 0 || bind(fd, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0 || listen(fd, 4) != 0 ||
        getsockname(fd, reinterpret_cast<sockaddr*>(&a), &size) != 0)
    {
        return NoSocket;
    }
    port = a.sin_port;
    return fd;
}

Socket Accept(Socket listener)
{
    const int fd = accept(Fd(listener), nullptr, nullptr);
    return fd < 0 ? NoSocket : fd;
}

std::vector<u32> LookUp(const std::string& host)
{
    std::vector<u32> addresses;
    addrinfo hints{};
    hints.ai_family = AF_INET;
    addrinfo* list = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &list) == 0)
    {
        for (addrinfo* a = list; a != nullptr; a = a->ai_next)
        {
            addresses.push_back(reinterpret_cast<sockaddr_in*>(a->ai_addr)->sin_addr.s_addr);
        }
        freeaddrinfo(list);
    }
    return addresses;
}
}
