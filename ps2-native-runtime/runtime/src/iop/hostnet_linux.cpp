// Linux's own side of hostnet.h (the rest is hostnet_posix.cpp's): the default route, from the kernel's IPv4 routing table
// in /proc/net/route
#include "hostnet_posix.h"

#include <net/if.h>
#include <net/route.h>

#include <climits>
#include <cstdio>

namespace Ps2::AveTcp::Net
{
// /proc/net/route's lines after its heading: the interface, then the destination, gateway, flags, reference count, use,
// metric and mask, the addresses as the kernel holds them (network order) printed in hex. The default route is the up gateway
// route to 0.0.0.0/0; of several, the lowest metric's
bool DefaultRoute(u32& router, unsigned& index)
{
    FILE* table = fopen("/proc/net/route", "r");
    if (table == nullptr)
    {
        return false;
    }
    char line[256];
    bool found = false;
    unsigned long best = ULONG_MAX;
    fgets(line, sizeof(line), table);
    while (fgets(line, sizeof(line), table) != nullptr)
    {
        char name[IF_NAMESIZE + 1];
        unsigned long destination, gateway, flags, references, use, metric, mask;
        if (sscanf(line, "%16s %lx %lx %lx %lu %lu %lu %lx", name, &destination, &gateway, &flags, &references, &use, &metric,
                   &mask) != 8 ||
            destination != 0 || mask != 0 || (flags & (RTF_UP | RTF_GATEWAY)) != (RTF_UP | RTF_GATEWAY) || metric >= best)
        {
            continue;
        }
        best = metric;
        router = static_cast<u32>(gateway);
        index = if_nametoindex(name);
        found = true;
    }
    fclose(table);
    return found;
}
}
