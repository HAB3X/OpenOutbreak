// macOS's own side of hostnet.h (the rest is hostnet_posix.cpp's): the default route, from the routing table as sysctl gives it
#include "hostnet_posix.h"

#include <net/route.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/sysctl.h>

#include <vector>

namespace Ps2::AveTcp::Net
{
bool DefaultRoute(u32& router, unsigned& index)
{
    int mib[6] = {CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_FLAGS, RTF_GATEWAY};
    size_t size = 0;
    if (sysctl(mib, 6, nullptr, &size, nullptr, 0) != 0 || size == 0)
    {
        return false;
    }
    std::vector<char> table(size);
    if (sysctl(mib, 6, table.data(), &size, nullptr, 0) != 0)
    {
        return false;
    }
    for (size_t at = 0; at < size;)
    {
        auto* rtm = reinterpret_cast<rt_msghdr*>(table.data() + at);
        auto* dst = reinterpret_cast<sockaddr_in*>(rtm + 1);
        if ((rtm->rtm_addrs & RTA_DST) && (rtm->rtm_addrs & RTA_GATEWAY) && dst->sin_family == AF_INET && dst->sin_addr.s_addr == 0)
        {
            auto* gw = reinterpret_cast<sockaddr_in*>(reinterpret_cast<char*>(dst) + ((dst->sin_len + 3) & ~3u));
            if (gw->sin_family == AF_INET)
            {
                router = gw->sin_addr.s_addr;
                index = rtm->rtm_index;
                return true;
            }
        }
        at += rtm->rtm_msglen;
    }
    return false;
}
}
