// Windows' side of hostnet.h: Winsock 2 (started on first use), and the IP Helper's adapters for the default route's
// interface, its router and its DNS servers
#include "hostnet.h"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <iphlpapi.h>
#include <windows.h>

#include <algorithm>
#include <mutex>

namespace Ps2::AveTcp::Net
{
namespace
{
SOCKET Raw(Socket s) { return static_cast<SOCKET>(s); }

// Winsock started once, before the first socket call (left running: the program ends with it)
void Start()
{
    static std::once_flag started;
    std::call_once(started, [] {
        WSADATA data;
        WSAStartup(MAKEWORD(2, 2), &data);
    });
}

Error Classify(int code)
{
    switch (code)
    {
    case 0:
        return {Failure::None, 0};
    case WSAEWOULDBLOCK:
    case WSAEINPROGRESS:
        return {Failure::WouldBlock, code};
    case WSAETIMEDOUT:
        return {Failure::TimedOut, code};
    case WSAECONNRESET:
    case WSAECONNABORTED:
        return {Failure::Reset, code};
    case WSAECONNREFUSED:
        return {Failure::Refused, code};
    default:
        return {Failure::Other, code};
    }
}

u32 FirstIpv4(const SOCKET_ADDRESS& a)
{
    return a.lpSockaddr != nullptr && a.lpSockaddr->sa_family == AF_INET
               ? reinterpret_cast<const sockaddr_in*>(a.lpSockaddr)->sin_addr.s_addr
               : 0;
}
}

// The adapter that's up with an IPv4 router, the default route's: its address and mask, the router and the DNS servers
HostNetwork ReadHost()
{
    HostNetwork net;
    ULONG size = 16 << 10;
    std::vector<u8> buffer;
    ULONG result = ERROR_BUFFER_OVERFLOW;
    for (int tries = 0; tries < 3 && result == ERROR_BUFFER_OVERFLOW; tries++)
    {
        buffer.resize(size);
        result = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST,
                                      nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()), &size);
    }
    if (result != NO_ERROR)
    {
        return net;
    }
    for (auto* a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()); a != nullptr; a = a->Next)
    {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK || a->FirstGatewayAddress == nullptr ||
            a->FirstUnicastAddress == nullptr)
        {
            continue;
        }
        net.router = FirstIpv4(a->FirstGatewayAddress->Address);
        net.address = FirstIpv4(a->FirstUnicastAddress->Address);
        const u8 prefix = a->FirstUnicastAddress->OnLinkPrefixLength;
        const u32 hostMask = prefix >= 32 ? 0xFFFFFFFFu : prefix == 0 ? 0 : ~((1u << (32 - prefix)) - 1);
        const u8 m[4] = {static_cast<u8>(hostMask >> 24), static_cast<u8>(hostMask >> 16), static_cast<u8>(hostMask >> 8),
                         static_cast<u8>(hostMask)};
        memcpy(&net.mask, m, 4);
        net.broadcast = net.address | ~net.mask;
        int k = 0;
        for (auto* d = a->FirstDnsServerAddress; d != nullptr && k < 2; d = d->Next)
        {
            if (const u32 server = FirstIpv4(d->Address))
            {
                net.dns[k++] = server;
            }
        }
        if (a->DnsSuffix != nullptr)
        {
            char domain[256] = {};
            WideCharToMultiByte(CP_UTF8, 0, a->DnsSuffix, -1, domain, sizeof(domain) - 1, nullptr, nullptr);
            net.domain = domain;
        }
        break;
    }
    return net;
}

Error LastError() { return Classify(WSAGetLastError()); }

Error PendingError(Socket s)
{
    int error = 0;
    int size = sizeof(error);
    getsockopt(Raw(s), SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &size);
    return Classify(error);
}

std::string ErrorText(const Error& error)
{
    char text[256] = {};
    if (FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, static_cast<DWORD>(error.code), 0,
                       text, sizeof(text), nullptr) == 0)
    {
        return "Winsock error " + std::to_string(error.code);
    }
    std::string out = text;
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r' || out.back() == '.'))
    {
        out.pop_back();
    }
    return out;
}

// (Winsock raises no signal on a closed peer: there's no SIGPIPE to turn off)
Socket OpenTcp()
{
    Start();
    const SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET)
    {
        return NoSocket;
    }
    u_long on = 1;
    ioctlsocket(s, FIONBIO, &on);
    return static_cast<Socket>(s);
}

Socket OpenUdp()
{
    Start();
    const SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    return s == INVALID_SOCKET ? NoSocket : static_cast<Socket>(s);
}

void Close(Socket s) { closesocket(Raw(s)); }

void Abort(Socket s)
{
    linger hard{1, 0};
    setsockopt(Raw(s), SOL_SOCKET, SO_LINGER, reinterpret_cast<const char*>(&hard), sizeof(hard));
    closesocket(Raw(s));
}

bool Bind(Socket s, u16 port)
{
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = port;
    return bind(Raw(s), reinterpret_cast<sockaddr*>(&local), sizeof(local)) == 0;
}

bool Connect(Socket s, u32 address, u16 port)
{
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = address;
    to.sin_port = port;
    return connect(Raw(s), reinterpret_cast<sockaddr*>(&to), sizeof(to)) == 0 || WSAGetLastError() == WSAEWOULDBLOCK;
}

bool Ready(Socket s, bool write, int milliseconds)
{
    WSAPOLLFD p{Raw(s), static_cast<SHORT>(write ? POLLOUT : POLLIN), 0};
    return WSAPoll(&p, 1, milliseconds) > 0;
}

long Send(Socket s, const void* data, size_t size)
{
    return send(Raw(s), static_cast<const char*>(data), static_cast<int>(std::min<size_t>(size, 1 << 30)), 0);
}

long Receive(Socket s, void* buffer, size_t size, bool peek)
{
    return recv(Raw(s), static_cast<char*>(buffer), static_cast<int>(std::min<size_t>(size, 1 << 30)), peek ? MSG_PEEK : 0);
}

long SendTo(Socket s, const void* data, size_t size, u32 address, u16 port)
{
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = port;
    to.sin_addr.s_addr = address;
    return sendto(Raw(s), static_cast<const char*>(data), static_cast<int>(size), 0, reinterpret_cast<sockaddr*>(&to),
                  sizeof(to));
}

int BytesWaiting(Socket s)
{
    u_long waiting = 0;
    return ioctlsocket(Raw(s), FIONREAD, &waiting) == 0 ? static_cast<int>(std::min<u_long>(waiting, 0x7FFFFFFF)) : 0;
}

// Windows can't say how much of the send buffer is queued (and its buffer grows as it needs): all the room the game's status
// can show while the socket takes writes, none while it doesn't
int SendRoom(Socket s) { return Ready(s, true, 0) ? 0x7FFF : 0; }

void ShutdownSend(Socket s) { shutdown(Raw(s), SD_SEND); }

u16 LocalPort(Socket s)
{
    sockaddr_in local{};
    int size = sizeof(local);
    getsockname(Raw(s), reinterpret_cast<sockaddr*>(&local), &size);
    return local.sin_port;
}

// The keep-alive timings are Windows 10 1709's per-socket options (TCP_KEEPIDLE and the others; ws2ipdef.h)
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
        code = TCP_KEEPIDLE, name = "TCP_KEEPIDLE";
        break;
    case Option::KeepInterval:
        code = TCP_KEEPINTVL, name = "TCP_KEEPINTVL";
        break;
    case Option::KeepCount:
        code = TCP_KEEPCNT, name = "TCP_KEEPCNT";
        break;
    }
    const DWORD v = static_cast<DWORD>(value);
    return setsockopt(Raw(s), level, code, reinterpret_cast<const char*>(&v), sizeof(v)) == 0;
}

Socket Listen(u32 address, u16& port)
{
    Start();
    const SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = address;
    int size = sizeof(a);
    if (s == INVALID_SOCKET || bind(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0 || listen(s, 4) != 0 ||
        getsockname(s, reinterpret_cast<sockaddr*>(&a), &size) != 0)
    {
        return NoSocket;
    }
    port = a.sin_port;
    return static_cast<Socket>(s);
}

Socket Accept(Socket listener)
{
    const SOCKET s = accept(Raw(listener), nullptr, nullptr);
    return s == INVALID_SOCKET ? NoSocket : static_cast<Socket>(s);
}

std::vector<u32> LookUp(const std::string& host)
{
    Start();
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
