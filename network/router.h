// A room for the internet: the home's router is asked to let players through to this computer, and to close again afterwards. It has a thread of its own, so nobody
// waits for it. Two doors are asked for, the room's and the match's (room_code.h). The router forgets them by itself
// ten minutes after it last heard of us.
#pragma once

#include "sockets.h"

// OPEN: whoever has router_outside can come. NO: the router cannot be asked, or does not want to. BEHIND: it opened, but is itself behind the provider's; then no
// door here can be reached from outside.
typedef enum { ROUTER_NONE, ROUTER_ASKING, ROUTER_OPEN, ROUTER_NO, ROUTER_BEHIND } RouterState;

void router_open(uint16_t door);             // the room's; the match's is ROOM_TO_MATCH further
void router_close(void);
RouterState router_state(void);
Address router_outside(void);                // when OPEN: the room's place as the internet sees it
void router_finish(void);                    // at the program's end: closes, and gives that two seconds at most
bool host_is_public(uint32_t host);          // an address that the whole internet can reach
