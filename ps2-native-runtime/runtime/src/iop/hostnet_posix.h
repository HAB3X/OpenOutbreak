// What hostnet_posix.cpp asks of each POSIX host's own file (hostnet_mac.cpp, hostnet_linux.cpp)
#pragma once

#include "ps2/recomp.h"

namespace Ps2::AveTcp::Net
{
// The IPv4 default route: its gateway (network order) in ROUTER and its interface's index in INDEX; false (both left as they
// are) when there is none
bool DefaultRoute(u32& router, unsigned& index);
}
