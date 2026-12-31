// Asks the router for a room's two doors, waits five seconds for somebody from outside, and closes them. For tools/stand_in_router.py, not for a real router.
#include "../network/router.h"
#include "../network/room_code.h"
#include <stdio.h>
int main(void) {
    network_allow_outside(true);
    Address at = {0, FIRST_DOOR}, from;
    Socket listening = socket_listen(&at), came = NO_SOCKET;
    router_open(FIRST_DOOR);
    uint64_t start = network_milliseconds();
    while (router_state() == ROUTER_ASKING)
        network_rest(10);
    Address outside = router_outside();
    printf("state %d, outside %08X:%u, after %d ms\n", router_state(), (unsigned)outside.host, outside.port, (int)(network_milliseconds() - start));
    fflush(stdout);
    for (int i = 0; i < 500 && came == NO_SOCKET; i++) {
        network_rest(10);
        came = socket_accept(listening, &from);
    }
    printf(came == NO_SOCKET ? "nobody came in\n" : "somebody came in\n");
    router_finish();
    return 0;
}
