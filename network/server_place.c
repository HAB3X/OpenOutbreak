#include "server_place.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chance.h"
#include "name_question.h"

enum { DNS_DOOR = 53, TIMES = 3, ASK_AGAIN_AFTER = 1000, GIVE_UP_AFTER = 4000, SYSTEM_WITHIN = 10000 };

static PlaceState state;
static Address found;
static char name[NAME_MOST + 1];             // what the game looks up
static uint16_t server_door, dns_here, server_here;
static uint64_t since;

// ---- Reading what the player wrote ------------------------------------------------------------------------------------------------------------------------------

typedef struct Written { char host[PLACE_ROOM]; uint32_t number; uint16_t door; } Written;           // number 0: a name. door 0: none was written

static bool read_written(const char *text, Written *w) {
    size_t host = strcspn(text, ":");
    char with_door[PLACE_ROOM + 8];
    Address a;
    *w = (Written){0};
    if (host == 0 || strlen(text) >= PLACE_ROOM)
        return false;
    snprintf(w->host, sizeof w->host, "%.*s", (int)host, text);
    if (text[host]) {
        const char *digits = text + host + 1;
        size_t count = strspn(digits, "0123456789");
        long door = strtol(digits, NULL, 10);
        if (count == 0 || count > 5 || digits[count] || door < 1 || door > 65535)
            return false;
        w->door = (uint16_t)door;
    }
    if (strspn(w->host, "0123456789.") == host) {
        int size = snprintf(with_door, sizeof with_door, "%s:1", w->host);
        if (address_read(with_door, &a) != size || a.host == 0)
            return false;
        w->number = a.host;
        return true;
    }
    uint8_t question[QUESTION_ROOM];
    return name_question_write(question, 0, w->host) > 0;                     // it has the form of a name
}

bool server_place_can_be(const char *text) {
    Written w;
    return read_written(text, &w);
}

// ---- A name in place of the number: the system looks it up, on a thread of its own, since that can take long ----------------------------------------------------

typedef struct LookUp { char host[PLACE_ROOM]; uint32_t number; atomic_bool done; atomic_int users; } LookUp;
static LookUp *look_up;
static uint16_t written_door;

static void let_go(LookUp *l) {              // the last of the two that use it clears it away
    if (l && atomic_fetch_sub(&l->users, 1) == 1)
        free(l);
}

static void *look_up_there(void *given) {
    LookUp *l = given;
    if (!network_look_up(l->host, &l->number))
        l->number = 0;
    atomic_store(&l->done, true);
    let_go(l);
    return NULL;
}

static bool begin_look_up(const char *host) {
    pthread_t thread;
    look_up = calloc(1, sizeof *look_up);
    if (!look_up)
        return false;
    snprintf(look_up->host, sizeof look_up->host, "%s", host);
    atomic_init(&look_up->users, 2);
    if (pthread_create(&thread, NULL, look_up_there, look_up) != 0) {
        free(look_up);
        look_up = NULL;
        return false;
    }
    pthread_detach(thread);
    return true;
}

// ---- Asking the number for the name -----------------------------------------------------------------------------------------------------------------------------

typedef struct Asked { Socket from; uint16_t number; } Asked;
static Asked asked[TIMES];                   // each with a number and a door of its own that nobody can guess, so that no stranger can answer in its place
static int32_t times;
static Address dns;

static bool is_here(uint32_t host) { return host >> 24 == THIS_COMPUTER >> 24; }

static void stop_asking(void) {
    while (times > 0)
        socket_close(asked[--times].from);
}

static void ask_once(void) {
    enum { FIRST_DOOR = 49152, DOORS = 16384, TRIES = 8 };
    uint8_t question[QUESTION_ROOM];
    Asked a = {NO_SOCKET, (uint16_t)chance_number()};
    int32_t size = name_question_write(question, a.number, name);
    for (int i = 0; i < TRIES && a.from == NO_SOCKET; i++) {
        Address own = {is_here(dns.host) ? THIS_COMPUTER : 0, (uint16_t)(FIRST_DOOR + chance_number() % DOORS)};
        a.from = socket_open_post(&own);
    }
    if (a.from != NO_SOCKET)
        socket_post(a.from, dns, question, size);
    asked[times++] = a;
}

// An address that a server can have. Only a DNS on this computer may lead back to this computer.
static bool can_be_a_server(uint32_t host) {
    enum { FOR_MANY = 224 };                 // from there on addresses are for groups of computers, not for one
    return host >> 24 != 0 && host >> 24 < FOR_MANY && (!is_here(host) || is_here(dns.host));
}

static void end_at(uint32_t host, uint16_t door) {
    stop_asking();
    found = (Address){host, door ? door : is_here(host) && server_here ? server_here : server_door};
    state = PLACE_FOUND;
}

static void go_on_with(uint32_t host) {
    if (written_door) {                      // with a door it can only be the server
        end_at(host, written_door);
        return;
    }
    dns = (Address){host, is_here(host) && dns_here ? dns_here : DNS_DOOR};
    since = network_milliseconds();
    ask_once();
}

static void hear(void) {
    uint8_t bytes[QUESTION_ROOM + 1];        // one more, so that a longer one shows
    Address from;
    enum { AT_ONCE = 16 };
    for (int32_t i = 0; i < times; i++)
        for (int n = 0; asked[i].from != NO_SOCKET && n < AT_ONCE; n++) {
            int32_t size = socket_take_post(asked[i].from, &from, bytes, sizeof bytes);
            uint32_t host;
            if (size == SOCKET_NOTHING)
                break;
            if (from.host != dns.host || from.port != dns.port)
                continue;
            NameAnswer answer = name_answer_read(bytes, size, asked[i].number, name, &host);
            if (answer == NAME_NOT_OURS)
                continue;
            end_at(answer == NAME_FOUND && can_be_a_server(host) ? host : dns.host, 0);
            return;
        }
}

// ---- From the outside -------------------------------------------------------------------------------------------------------------------------------------------

void server_place_doors_here(uint16_t for_dns, uint16_t for_server) { dns_here = for_dns, server_here = for_server; }
PlaceState server_place_state(void) { return state; }
Address server_place_found(void) { return found; }

void server_place_forget(void) {
    stop_asking();
    let_go(look_up);
    look_up = NULL;
    state = PLACE_NONE;
}

void server_place_find(const char *text, const char *looked_up, uint16_t door) {
    Written w;
    server_place_forget();
    snprintf(name, sizeof name, "%s", looked_up);
    server_door = door;
    if (!read_written(text, &w)) {
        state = PLACE_NO;
        return;
    }
    written_door = w.door;
    state = PLACE_ASKING;
    since = network_milliseconds();
    if (w.number)
        go_on_with(w.number);
    else if (!begin_look_up(w.host))
        state = PLACE_NO;
}

PlaceState server_place_step(void) {
    if (state != PLACE_ASKING)
        return state;
    if (look_up) {
        if (atomic_load(&look_up->done)) {
            uint32_t host = look_up->number;
            let_go(look_up);
            look_up = NULL;
            if (host)
                go_on_with(host);
            else
                state = PLACE_NO;
        } else if (network_is_past(since, SYSTEM_WITHIN)) {
            server_place_forget();
            state = PLACE_NO;
        }
        return state;
    }
    hear();
    if (state == PLACE_ASKING && network_is_past(since, GIVE_UP_AFTER))
        end_at(dns.host, 0);
    else if (state == PLACE_ASKING && times < TIMES && network_is_past(since, (uint32_t)times * ASK_AGAIN_AFTER))
        ask_once();
    return state;
}
