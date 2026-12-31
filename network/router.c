#include "router.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gateway.h"
#include "lines.h"
#include "room_code.h"
#include "router_words.h"

// Seconds for which a door is opened, and milliseconds after which it is asked for again. If this program ends without a word, the router closes it by itself soon. A
// router that can only open for ever is not used: nobody would close it then.
enum { OPEN_FOR = 600, ASK_AGAIN_AFTER = 240 * 1000, A_LOOK = 10, PAGE_ROOM = 64 * 1024 };

typedef struct Router {
    uint16_t inside;
    int32_t moved;                           // the doors outside are so many further than those inside
    bool by_upnp;
    uint32_t gateway, own;
    UpnpPlace control;
    atomic_int state;
    atomic_ullong outside;                   // address and door in one number, so that nobody reads half of a change
    atomic_bool stop;
} Router;

static Router *current;
static atomic_int at_work;                   // threads that have not ended yet

bool host_is_public(uint32_t host) {
    bool of_the_provider = host >> 22 == 0x64400000u >> 22;                 // 100.64 to 100.127: many homes behind one address
    return host >> 24 != 0 && host >> 24 < 224 && !network_is_home(host) && !of_the_provider;
}

static bool rest_until(uint64_t since, uint32_t milliseconds) {              // false when the time is over
    if (network_is_past(since, milliseconds))
        return false;
    network_rest(A_LOOK);
    return true;
}

// ---- NAT-PMP ----------------------------------------------------------------------------------------------------------------------------------------------------

static int32_t pmp_ask(const Router *r, const uint8_t *question, int32_t size, uint8_t *answer, int32_t most) {
    enum { TIMES = 3, FIRST_WAIT = 250 };
    Address own = {r->own, 0}, to = {r->gateway, PMP_DOOR}, from;
    Socket s = socket_open_post(&own);
    int32_t came = 0;
    for (int i = 0; i < TIMES && s != NO_SOCKET && came <= 0; i++) {
        socket_post(s, to, question, size);
        uint64_t since = network_milliseconds();
        do {
            came = socket_take_post(s, &from, answer, most);
            if (came > 0 && (from.host != to.host || from.port != to.port))
                came = 0;
        } while (came <= 0 && rest_until(since, FIRST_WAIT << i));
    }
    socket_close(s);
    return came;
}

static bool pmp_door(Router *r, uint16_t inside, uint16_t outside, uint32_t seconds) {
    uint8_t question[PMP_ASK_DOOR], answer[PMP_ANSWER_DOOR + 1];
    uint16_t given = 0;
    pmp_write_door(question, inside, seconds ? outside : 0, seconds);
    int32_t size = pmp_ask(r, question, sizeof question, answer, sizeof answer);
    return pmp_read_door(answer, size, inside, &given) && (!seconds || given == outside);        // another door than we asked for is of no use
}

static bool pmp_address(Router *r, uint32_t *host) {
    uint8_t question[PMP_ASK_ADDRESS], answer[PMP_ANSWER_ADDRESS + 1];
    pmp_write_address(question);
    return pmp_read_address(answer, pmp_ask(r, question, sizeof question, answer, sizeof answer), host);
}

// ---- UPnP -------------------------------------------------------------------------------------------------------------------------------------------------------

// One page of the router's: asks, and reads until it hangs up. False when it is too long or takes too long.
static bool web_ask(Address to, const char *question, int32_t size, char *page) {
    enum { WITHIN = 4000 };
    Line *line = line_open(to);
    uint64_t since = network_milliseconds();
    bool sent = false;
    int32_t count = 0;
    LineReport how;
    do {
        how = line_look(line);
        if (!sent && how.state == LINE_OPEN)
            sent = line_send(line, question, size);
        count += line_receive(line, page + count, PAGE_ROOM - count);
        page[count] = '\0';
    } while ((how.state == LINE_OPENING || how.state == LINE_OPEN || how.waiting) && count < PAGE_ROOM && rest_until(since, WITHIN));
    bool whole = how.state == LINE_ENDED && count && count < PAGE_ROOM;
    line_close(line);
    return whole;
}

static bool upnp_find(Router *r, char *page) {
    enum { TIMES = 2, WAIT = 1500 };
    char call[256], answer[1500];
    Address own = {r->own, 0}, from;
    UpnpPlace first;
    bool found = false;
    Socket s = socket_open_post(&own);
    for (int i = 0; i < TIMES && s != NO_SOCKET && !found; i++) {
        socket_post(s, (Address){UPNP_EVERYBODY, UPNP_DOOR}, call, upnp_write_call(call, sizeof call));
        uint64_t since = network_milliseconds();
        do {
            int32_t size = socket_take_post(s, &from, answer, sizeof answer - 1);
            answer[size > 0 ? size : 0] = '\0';
            found = size > 0 && from.host == r->gateway && upnp_read_call(answer, from, &first);
        } while (!found && rest_until(since, WAIT));
    }
    socket_close(s);
    if (!found)
        return false;
    char question[UPNP_PATH + 128];
    int size = snprintf(question, sizeof question, "GET %s HTTP/1.0\r\nHost: %u.%u.%u.%u:%u\r\nConnection: close\r\n\r\n", first.path, first.at.host >> 24,
                        first.at.host >> 16 & 255, first.at.host >> 8 & 255, first.at.host & 255, first.at.port);
    return web_ask(first.at, question, size, page) && upnp_fault(page) == 0 && upnp_read_page(page, &first, &r->control);
}

static int32_t upnp_ask(Router *r, const char *what, const char *values, char *page) {
    char question[2048];
    int32_t size = upnp_write_question(question, sizeof question, &r->control, what, values);
    return size && web_ask(r->control.at, question, size, page) ? upnp_fault(page) : -1;
}

static bool upnp_door(Router *r, uint16_t inside, uint16_t outside, uint32_t seconds, char *page) {
    char values[512];
    if (!seconds) {
        snprintf(values, sizeof values, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%u</NewExternalPort><NewProtocol>TCP</NewProtocol>", outside);
        return upnp_ask(r, "DeletePortMapping", values, page) == 0;
    }
    snprintf(values, sizeof values, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%u</NewExternalPort><NewProtocol>TCP</NewProtocol><NewInternalPort>%u</NewInternalPort>"
                                    "<NewInternalClient>%u.%u.%u.%u</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>OpenOutbreak</NewPortMappingDescription>"
                                    "<NewLeaseDuration>%u</NewLeaseDuration>",
             outside, inside, r->own >> 24, r->own >> 16 & 255, r->own >> 8 & 255, r->own & 255, seconds);
    return upnp_ask(r, "AddPortMapping", values, page) == 0;
}

// ---- The talk ---------------------------------------------------------------------------------------------------------------------------------------------------

static bool door(Router *r, int32_t further, bool open, char *page) {
    uint16_t inside = (uint16_t)(r->inside + further), outside = (uint16_t)(inside + r->moved);
    uint32_t seconds = open ? OPEN_FOR : 0;
    return r->by_upnp ? upnp_door(r, inside, outside, seconds, page) : pmp_door(r, inside, outside, seconds);
}

static bool both_doors(Router *r, char *page) {
    if (!door(r, 0, true, page))
        return false;
    if (door(r, ROOM_TO_MATCH, true, page))
        return true;
    door(r, 0, false, page);
    return false;
}

// Another computer of the home may have the same doors: then the next ones.
static bool open_doors(Router *r, char *page) {
    for (int32_t i = 0; i < DOORS && !r->stop; i++) {
        r->moved = (r->inside - FIRST_DOOR + i) % DOORS - (r->inside - FIRST_DOOR);
        if (both_doors(r, page))
            return true;
    }
    door(r, ROOM_TO_MATCH, false, page);     // NAT-PMP may have opened others in their place
    door(r, 0, false, page);
    return false;
}

static RouterState talk(Router *r, char *page) {
    uint32_t host = 0;
    r->own = network_own_host();
    if (host_is_public(r->own)) {            // no router in between
        r->outside = (unsigned long long)r->own << 16 | r->inside;
        return ROUTER_OPEN;
    }
    r->gateway = gateway_host();
    if (!network_is_home(r->own) || !network_is_home(r->gateway) || r->own >> 24 == 127)
        return ROUTER_NO;
    bool knows = pmp_address(r, &host);
    if (!knows || !open_doors(r, page)) {
        r->by_upnp = true;
        if (r->stop || !upnp_find(r, page) || upnp_ask(r, "GetExternalIPAddress", "", page) != 0 || !upnp_read_address(page, &host) || !open_doors(r, page))
            return ROUTER_NO;
    }
    r->outside = (unsigned long long)host << 16 | (uint16_t)(r->inside + r->moved);
    return host_is_public(host) ? ROUTER_OPEN : ROUTER_BEHIND;
}

static void *run(void *given) {
    Router *r = given;
    char *page = malloc(PAGE_ROOM + 1);
    r->state = page ? (int)talk(r, page) : ROUTER_NO;
    bool has_doors = r->gateway && (r->state == ROUTER_OPEN || r->state == ROUTER_BEHIND);
    for (uint64_t since = network_milliseconds(); !r->stop; network_rest(A_LOOK))
        if (has_doors && network_is_past(since, ASK_AGAIN_AFTER)) {
            both_doors(r, page);
            since = network_milliseconds();
        }
    if (has_doors) {
        door(r, ROOM_TO_MATCH, false, page);
        door(r, 0, false, page);
    }
    free(page);
    free(r);
    at_work--;
    return NULL;
}

// ---- From the outside -------------------------------------------------------------------------------------------------------------------------------------------

void router_open(uint16_t inside) {
    pthread_t thread;
    router_close();
    Router *r = calloc(1, sizeof *r);
    if (!r)
        return;
    r->inside = inside;
    r->state = ROUTER_ASKING;
    at_work++;
    if (pthread_create(&thread, NULL, run, r) != 0) {
        at_work--;
        free(r);
        return;
    }
    pthread_detach(thread);
    current = r;
}

void router_close(void) {
    if (current)
        current->stop = true;                // it closes the doors and clears itself away
    current = NULL;
}

RouterState router_state(void) { return current ? (RouterState)current->state : ROUTER_NONE; }

Address router_outside(void) {
    unsigned long long both = current ? current->outside : 0;
    return (Address){(uint32_t)(both >> 16), (uint16_t)both};
}

void router_finish(void) {
    enum { AT_MOST = 2000 };
    router_close();
    for (uint64_t since = network_milliseconds(); at_work && !network_is_past(since, AT_MOST);)
        network_rest(A_LOOK);
}
