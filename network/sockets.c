#include "sockets.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef int Length;
#define close_socket closesocket
#define poll_sockets WSAPoll
static bool would_wait(void) {
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
}
static bool set_never_waits(Socket s) { return ioctlsocket((SOCKET)s, FIONBIO, &(u_long){1}) == 0; }
static bool system_is_ready(void) {
    static bool ready;
    WSADATA about;
    return ready || (ready = WSAStartup(MAKEWORD(2, 2), &about) == 0);
}
static uint64_t system_milliseconds(void) { return GetTickCount64(); }
void network_rest(uint32_t milliseconds) { Sleep(milliseconds); }
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
typedef socklen_t Length;
#define close_socket close
#define poll_sockets poll
static bool would_wait(void) { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR; }
static bool set_never_waits(Socket s) {
    int marks = fcntl((int)s, F_GETFL, 0);
    return marks >= 0 && fcntl((int)s, F_SETFL, marks | O_NONBLOCK) == 0 && fcntl((int)s, F_SETFD, FD_CLOEXEC) == 0;
}
static bool system_is_ready(void) { return true; }
static uint64_t system_milliseconds(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}
void network_rest(uint32_t milliseconds) {
    nanosleep(&(struct timespec){milliseconds / 1000, (long)(milliseconds % 1000) * 1000000}, NULL);
}
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0          // a Mac has a setting on the socket instead
#endif

static uint64_t skipped;

uint64_t network_milliseconds(void) { return system_milliseconds() + skipped; }
bool network_is_past(uint64_t since, uint32_t milliseconds) {
    uint64_t now = network_milliseconds();
    return now > since && now - since > milliseconds;
}
void network_skip_time(uint32_t milliseconds) { skipped += milliseconds; }

static bool outside_is_allowed, stays_here;

void network_allow_outside(bool allowed) { outside_is_allowed = allowed && !stays_here; }
void network_stay_here(void) { stays_here = true, outside_is_allowed = false; }

bool network_is_home(uint32_t host) {
    return host >> 24 == 10 || host >> 24 == 127 || host >> 20 == 0xAC1 || host >> 16 == 0xC0A8 || host >> 16 == 0xA9FE;       // 10, 127, 172.16 to 31, 192.168, 169.254
}

bool network_may_reach(uint32_t host) { return outside_is_allowed || host >> 24 == 127; }

int address_read(const char *text, Address *address) {
    unsigned part[4], port;
    int size = 0;
    if (sscanf(text, "%3u.%3u.%3u.%3u:%5u%n", &part[0], &part[1], &part[2], &part[3], &port, &size) != 5 || port == 0 || port > 65535)
        return 0;
    for (int i = 0; i < 4; i++)
        if (part[i] > 255)
            return 0;
    *address = (Address){part[0] << 24 | part[1] << 16 | part[2] << 8 | part[3], (uint16_t)port};
    return size;
}

static struct sockaddr_in to_system(Address a) {
    struct sockaddr_in s;
    memset(&s, 0, sizeof s);
    s.sin_family = AF_INET;
    s.sin_addr.s_addr = htonl(a.host);
    s.sin_port = htons(a.port);
    return s;
}

// Games send many small messages that must not be held back to be sent together, and a line that breaks must not end the program.
static bool prepare(Socket s) {
    int on = 1;
#ifdef SO_NOSIGPIPE
    if (setsockopt((int)s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on) != 0)
        return false;
#endif
    return setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof on) == 0 && set_never_waits(s);
}

static Socket new_socket(void) {
    if (!system_is_ready())
        return NO_SOCKET;
    Socket s = (Socket)socket(AF_INET, SOCK_STREAM, 0);
    if (s != NO_SOCKET && !prepare(s)) {
        close_socket(s);
        return NO_SOCKET;
    }
    return s;
}

Socket socket_connect(Address to) {
    if (!network_may_reach(to.host) || to.port == 0)
        return NO_SOCKET;
    Socket s = new_socket();
    struct sockaddr_in place = to_system(to);
    if (s != NO_SOCKET && connect(s, (struct sockaddr *)&place, sizeof place) != 0 && !would_wait()) {
        close_socket(s);
        return NO_SOCKET;
    }
    return s;
}

SocketState socket_state(Socket s) {
    struct pollfd ask = {.fd = s, .events = POLLOUT};
    int n = poll_sockets(&ask, 1, 0);
    if (n == 0 || (n < 0 && would_wait()))
        return SOCKET_BUSY;
    int fault = 0;
    Length size = sizeof fault;
    if (n < 0 || getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&fault, &size) != 0 || fault != 0 || (ask.revents & (POLLERR | POLLNVAL)))
        return SOCKET_BROKEN;
    return ask.revents & POLLOUT ? SOCKET_READY : SOCKET_BROKEN;
}

int32_t socket_send(Socket s, const void *bytes, int32_t size) {
    int32_t n = (int32_t)send(s, bytes, (size_t)size, MSG_NOSIGNAL);
    return n >= 0 ? n : would_wait() ? SOCKET_NOTHING : SOCKET_FAILED;
}

int32_t socket_receive(Socket s, void *to, int32_t most) {
    int32_t n = (int32_t)recv(s, to, (size_t)most, 0);
    return n > 0 ? n : n == 0 ? SOCKET_ENDED : would_wait() ? SOCKET_NOTHING : SOCKET_FAILED;
}

void socket_close(Socket s) {
    if (s != NO_SOCKET)
        close_socket(s);
}

Socket socket_listen(Address *at) {
    if (!network_may_reach(at->host))
        return NO_SOCKET;
    Socket s = new_socket();
    if (s == NO_SOCKET)
        return NO_SOCKET;
#ifndef _WIN32                  // there it would let two programs share a door
    int on = 1;
    setsockopt((int)s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
#endif
    struct sockaddr_in place = to_system(*at);
    Length size = sizeof place;
    if (bind(s, (struct sockaddr *)&place, sizeof place) != 0 || listen(s, 8) != 0 || getsockname(s, (struct sockaddr *)&place, &size) != 0) {
        close_socket(s);
        return NO_SOCKET;
    }
    at->port = ntohs(place.sin_port);
    return s;
}

Socket socket_accept(Socket listening, Address *from) {
    struct sockaddr_in place;
    Length size = sizeof place;
    Socket s = (Socket)accept(listening, (struct sockaddr *)&place, &size);
    if (s == NO_SOCKET)
        return NO_SOCKET;
    if (!prepare(s)) {
        close_socket(s);
        return NO_SOCKET;
    }
    *from = (Address){ntohl(place.sin_addr.s_addr), ntohs(place.sin_port)};
    return s;
}

Socket socket_open_post(Address *at) {
    if (!network_may_reach(at->host) || !system_is_ready())
        return NO_SOCKET;
    Socket s = (Socket)socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in place = to_system(*at);
    Length size = sizeof place;
    int on = 1;
    if (s == NO_SOCKET)
        return NO_SOCKET;
    if (!set_never_waits(s) || setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof on) != 0 ||
        bind(s, (struct sockaddr *)&place, sizeof place) != 0 || getsockname(s, (struct sockaddr *)&place, &size) != 0) {
        close_socket(s);
        return NO_SOCKET;
    }
    at->port = ntohs(place.sin_port);
    return s;
}

bool socket_post(Socket s, Address to, const void *bytes, int32_t size) {
    struct sockaddr_in place = to_system(to);
    return network_may_reach(to.host) && sendto(s, bytes, (size_t)size, MSG_NOSIGNAL, (struct sockaddr *)&place, sizeof place) == size;
}

int32_t socket_take_post(Socket s, Address *from, void *to, int32_t most) {
    struct sockaddr_in place;
    Length size = sizeof place;
    int32_t n = (int32_t)recvfrom(s, to, (size_t)most, 0, (struct sockaddr *)&place, &size);
    if (n < 0)
        return SOCKET_NOTHING;               // a message that could not be delivered is reported here too: nothing to do about it
    *from = (Address){ntohl(place.sin_addr.s_addr), ntohs(place.sin_port)};
    return n;
}

bool network_look_up(const char *name, uint32_t *host) {
    struct addrinfo *list = NULL, only = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    if (strcmp(name, "localhost") == 0) {
        *host = THIS_COMPUTER;
        return true;
    }
    if (!outside_is_allowed || !system_is_ready() || getaddrinfo(name, NULL, &only, &list) != 0)
        return false;
    bool good = list && list->ai_family == AF_INET;
    if (good) {
        struct sockaddr_in place;
        memcpy(&place, list->ai_addr, sizeof place);
        *host = ntohl(place.sin_addr.s_addr);
    }
    freeaddrinfo(list);
    return good;
}

uint32_t network_own_host(void) {
    // Nothing is sent: the system only says which of its addresses it would send from.
    enum { SOMEWHERE_ELSE = 0x08080808 };
    Address any = {0, 0};
    Socket s = outside_is_allowed ? socket_open_post(&any) : NO_SOCKET;
    struct sockaddr_in to = to_system((Address){SOMEWHERE_ELSE, 53}), own;
    Length size = sizeof own;
    uint32_t host = THIS_COMPUTER;
    if (s != NO_SOCKET && connect(s, (struct sockaddr *)&to, sizeof to) == 0 && getsockname(s, (struct sockaddr *)&own, &size) == 0 && own.sin_addr.s_addr)
        host = ntohl(own.sin_addr.s_addr);
    socket_close(s);
    return host;
}
