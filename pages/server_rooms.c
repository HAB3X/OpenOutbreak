#include "server_rooms.h"

#include <stdio.h>
#include <string.h>

#include "../network/lobby.h"
#include "../network/portal.h"
#include "../network/server_place.h"
#include "../platform/kept_login.h"
#include "../platform/port.h"
#include "../platform/settings.h"

enum { MOST_SERVERS = 16, LOGIN_DOOR = 443, LOGIN_ROOM = 64 };
// OBSRV is there from the start, whatever the settings say, and cannot be removed. Changed in any way it is kept with the others.
static const char OBSRV[] = "OBSRV", OBSRV_DNS[] = "208.72.237.31";
typedef struct Known { Server shown; char address[PLACE_ROOM]; bool trusts, has_login; KeyPrint key; } Known;
static Known known[MOST_SERVERS];
static int32_t count, at = -1;               // the server that the player is at, or goes to
static char read_from[sizeof settings.servers];
static LobbyVisit visit;
static char login_id[LOGIN_ROOM], login_password[LOGIN_ROOM];      // until the server has them

// ---- The list: "NAME=ADDRESS;NAME=ADDRESS", a favourite with a * before its name; @FINGERPRINT behind the address of one whose key the player trusts -------------------------------------------------------------------------------

bool servers_stays(int32_t i) { return strcmp(known[i].address, OBSRV_DNS) == 0; }

static void read_list(void) {
    if (count && strcmp(read_from, settings.servers) == 0)
        return;
    snprintf(read_from, sizeof read_from, "%s", settings.servers);
    count = 0;
    for (const char *from = read_from; *from && count < MOST_SERVERS;) {
        size_t size = strcspn(from, ";"), name = strcspn(from, "=;");
        Known *k = &known[count];
        *k = (Known){.shown = {.favorite = *from == '*'}};
        const char *start = from + k->shown.favorite;
        size_t place = name < size ? strcspn(from + name + 1, ";@") : 0;
        const char *print = from + name + 1 + place;
        if (name < size && place < sizeof k->address && from + name > start) {
            snprintf(k->shown.name, sizeof k->shown.name, "%.*s", (int)(from + name - start), start);
            snprintf(k->address, sizeof k->address, "%.*s", (int)place, from + name + 1);
            k->trusts = *print == '@' && key_print_read(print + 1, (int32_t)(from + size - print - 1), &k->key);
            count++;
        }
        from += size + (from[size] == ';');
    }
    for (int32_t i = 0; i < count; i++)
        known[i].has_login = login_is_kept(known[i].address);
    for (int32_t i = 0; i < count; i++)
        if (servers_stays(i))
            return;
    count -= count == MOST_SERVERS;
    memmove(&known[1], &known[0], (size_t)count++ * sizeof known[0]);
    known[0] = (Known){0};
    snprintf(known[0].shown.name, sizeof known[0].shown.name, "%s", OBSRV);
    snprintf(known[0].address, sizeof known[0].address, "%s", OBSRV_DNS);
    known[0].has_login = login_is_kept(OBSRV_DNS);
}

static void keep_list(void) {
    char list[sizeof settings.servers] = "";
    size_t used = 0;
    for (int32_t i = 0; i < count && used < sizeof list; i++) {
        char print[PRINT_LETTERS + 1] = "";
        if (known[i].trusts)
            key_print_write(&known[i].key, print);
        used += (size_t)snprintf(list + used, sizeof list - used, "%s%s%s=%s%s%s", i ? ";" : "", known[i].shown.favorite ? "*" : "", known[i].shown.name, known[i].address,
                                 print[0] ? "@" : "", print);
    }
    if (used >= sizeof list)
        return;
    settings_keep("servers", count ? list : "none");
    snprintf(read_from, sizeof read_from, "%s", settings.servers);
}

int32_t servers_count(void) {
    read_list();
    return count;
}

const Server *servers_at(int32_t i) { return &known[i].shown; }

bool servers_add(const char *name, const char *address) {
    read_list();
    if (count == MOST_SERVERS || !name[0] || strpbrk(name, "=;*") || !server_place_can_be(address))
        return false;
    Known *k = &known[count++];
    *k = (Known){0};
    snprintf(k->shown.name, sizeof k->shown.name, "%s", name);
    snprintf(k->address, sizeof k->address, "%s", address);
    keep_list();
    return true;
}

void servers_remove(int32_t i) {
    if (servers_stays(i))
        return;
    if (i == at)
        server_leave();
    server_sign_out(i);
    memmove(&known[i], &known[i + 1], (size_t)(--count - i) * sizeof known[0]);
    at -= at > i;
    keep_list();
}

void servers_favorite(int32_t i) {
    known[i].shown.favorite = !known[i].shown.favorite;
    keep_list();
}

// ---- Being there ------------------------------------------------------------------------------------------------------------------------------------------------

static void show_state(bool tried, bool online) {
    if (at >= 0)
        known[at].shown.tried = tried, known[at].shown.online = online;
}

void server_leave(void) {
    server_place_forget();
    memset(login_password, 0, sizeof login_password);
    portal_close();
    lobby_close();
    at = -1;
}

void server_connect(int32_t i, const char *id, const char *password) {
    server_leave();
    at = i;
    snprintf(login_id, sizeof login_id, "%s", id);
    snprintf(login_password, sizeof login_password, "%s", password);
    server_place_find(known[i].address, LOGIN_NAME, LOGIN_DOOR);
}

// Where a login stopped, once for each time. The server's page is told apart by its marks only: no name, password or number of the visit.
static void log_why_not(void) {
    static bool was_told;
    bool is_no = server_place_state() == PLACE_NO || portal_state() == PORTAL_NO || lobby_state() == LOBBY_OVER;
    if (is_no && !was_told)
        log_line("the server: %s", server_place_state() == PLACE_NO ? "its DNS did not answer" : portal_state() == PORTAL_NO ? portal_story() : lobby_story());
    was_told = is_no;
}

bool server_has_login(int32_t i) { return known[i].has_login; }

bool server_connect_again(int32_t i) {
    char id[KEPT_ROOM], password[KEPT_ROOM];
    bool good = login_read(known[i].address, id, password);
    if (good)
        server_connect(i, id, password);
    memset(password, 0, sizeof password);
    return good;
}

void server_sign_out(int32_t i) {
    if (known[i].has_login)
        login_forget(known[i].address);
    known[i].has_login = false;
}

// The server took the login: it is kept. It did not: one that is kept is wrong by now.
static void keep_login(void) {
    bool is_here = strncmp(known[at].address, "127.", 4) == 0;         // a server on this computer is for trying things
    if (portal_state() == PORTAL_DONE && login_password[0] && !is_here)
        known[at].has_login = login_keep(known[at].address, login_id, login_password);
    else if (portal_state() == PORTAL_NO && portal_wrong_password())
        server_sign_out(at);
}

void server_step(void) {
    if (server_place_step() == PLACE_FOUND) {
        server_place_forget();
        portal_open(server_place_found(), login_id, login_password, known[at].trusts ? &known[at].key : NULL);
    }
    bool was_asking = portal_state() == PORTAL_ASKING;
    portal_step();
    if (was_asking && at >= 0)
        keep_login();
    KeyPrint key;
    if (portal_state() == PORTAL_DONE || (portal_state() == PORTAL_NO && !portal_unknown_key(&key)))
        memset(login_password, 0, sizeof login_password);
    if (portal_state() == PORTAL_DONE) {
        visit = (LobbyVisit){.at = portal_lobby(), .survivor = KEVIN};
        snprintf(visit.session, sizeof visit.session, "%s", portal_session());
        snprintf(visit.name, sizeof visit.name, "%s", settings.player_name);
        portal_close();
        lobby_open(&visit);
    }
    lobby_step();
    log_why_not();
    if (server_is_there())
        show_state(true, true);
    else if (lobby_state() == LOBBY_OVER || portal_state() == PORTAL_NO || server_place_state() == PLACE_NO)
        show_state(true, portal_state() == PORTAL_NO && (portal_wrong_password() || portal_unknown_key(&key)));
}

bool server_is_there(void) { return lobby_state() == LOBBY_INSIDE || lobby_state() == LOBBY_IN_ROOM; }

RoomAnswer server_answer(void) {
    if (server_place_state() == PLACE_ASKING || server_place_state() == PLACE_FOUND || portal_state() == PORTAL_ASKING || portal_state() == PORTAL_DONE)
        return ANSWER_WAIT;
    if (portal_state() == PORTAL_NO || server_place_state() == PLACE_NO)
        return ANSWER_NO;
    switch (lobby_state()) {
    case LOBBY_ENTERING:
        return ANSWER_WAIT;
    case LOBBY_INSIDE:
        return lobby_is_busy() ? ANSWER_WAIT : lobby_reason() != NO_REASON ? ANSWER_NO : ANSWER_CONNECTED;
    case LOBBY_IN_ROOM:
        return ANSWER_IN;
    case LOBBY_MATCH:
        return ANSWER_MATCH;
    case LOBBY_OVER:
        return ANSWER_NO;
    case LOBBY_NONE:
        break;
    }
    return ANSWER_NONE;
}

const char *server_why_not(void) {
    static const char *const words[REASONS] = {[ROOM_IS_FULL] = "Room Is Full", [WRONG_PASSWORD] = "Wrong Password", [ROOM_CLOSED] = "Room Closed"};
    if (portal_state() == PORTAL_NO)
        return portal_not_secure() ? "No Secure Connection" : portal_wrong_password() ? "Wrong ID or Password" : "Connection Lost";
    return words[lobby_reason()] ? words[lobby_reason()] : "Connection Lost";
}

ServerKey server_key(char letters[20]) {
    KeyPrint key;
    char all[PRINT_LETTERS + 1];
    if (at < 0 || portal_state() != PORTAL_NO || !portal_unknown_key(&key))
        return KEY_FINE;
    key_print_write(&key, all);
    snprintf(letters, 20, "%.4s %.4s %.4s %.4s", all, all + 4, all + 8, all + 12);
    return known[at].trusts ? KEY_CHANGED : KEY_NEW;
}

// The login goes on where it stopped: at the same address, and from here on only with this key.
void server_trust(void) {
    if (at < 0 || known[at].trusts || portal_state() != PORTAL_NO || !portal_unknown_key(&known[at].key))
        return;
    known[at].trusts = true;
    keep_list();
    portal_open(server_place_found(), login_id, login_password, &known[at].key);
}

bool server_wrong_password(void) { return portal_state() != PORTAL_NO && lobby_state() == LOBBY_INSIDE && lobby_reason() == WRONG_PASSWORD; }

bool server_come_back(void) {
    if (at < 0 || lobby_state() != LOBBY_MATCH)
        return false;
    lobby_open(&visit);
    return true;
}
