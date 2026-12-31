#include "gateway.h"

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>

uint32_t gateway_host(void) {
    enum { SOMEWHERE_ELSE = 0x08080808 };    // nothing is sent there
    MIB_IPFORWARDROW way;
    return GetBestRoute(SOMEWHERE_ELSE, 0, &way) == NO_ERROR ? ntohl(way.dwForwardNextHop) : 0;
}
#elif defined(__linux__)
#include <arpa/inet.h>
#include <stdio.h>

uint32_t gateway_host(void) {
    enum { GOES_THROUGH = 2 };
    char line[256];
    FILE *file = fopen("/proc/net/route", "r");
    uint32_t host = 0;
    while (file && !host && fgets(line, sizeof line, file)) {
        unsigned to, through, marks;
        if (sscanf(line, "%*s %x %x %x", &to, &through, &marks) == 3 && to == 0 && marks & GOES_THROUGH)
            host = ntohl(through);
    }
    if (file)
        fclose(file);
    return host;
}
#else
#include <net/route.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/sysctl.h>

// The system's list of ways: records, each with a heading and then the addresses that its marks name, the first two being where to and through whom.
uint32_t gateway_host(void) {
    int which[] = {CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_FLAGS, RTF_GATEWAY};
    size_t size = 0, at = 0;
    uint32_t host = 0;
    if (sysctl(which, 6, NULL, &size, NULL, 0) != 0 || size == 0)
        return 0;
    size += 1024;                            // it may grow in between
    char *list = malloc(size);
    if (!list || sysctl(which, 6, list, &size, NULL, 0) != 0)
        size = 0;
    while (!host && at + sizeof(struct rt_msghdr) <= size) {
        struct rt_msghdr head;
        struct sockaddr_in to = {0}, through = {0};
        memcpy(&head, list + at, sizeof head);
        if (head.rtm_msglen < sizeof head || at + head.rtm_msglen > size)
            break;
        const char *first = list + at + sizeof head, *end = list + at + head.rtm_msglen;
        if ((head.rtm_addrs & (RTA_DST | RTA_GATEWAY)) == (RTA_DST | RTA_GATEWAY) && first < end) {
            size_t length = (unsigned char)first[0] ? (((unsigned char)first[0] - 1u) | 3u) + 1u : 4;
            if (first + length + sizeof through <= end) {
                memcpy(&to, first, length < sizeof to ? length : sizeof to);
                memcpy(&through, first + length, sizeof through);
                if (to.sin_addr.s_addr == 0 && through.sin_family == AF_INET)
                    host = ntohl(through.sin_addr.s_addr);
            }
        }
        at += head.rtm_msglen;
    }
    free(list);
    return host;
}
#endif
