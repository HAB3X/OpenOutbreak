#include "portal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "secure_line.h"
#include "the_game.h"

enum { PAGE_ROOM = 16 * 1024, VALUE_ROOM = 64, PATH_ROOM = 160, ANSWER_WITHIN = 15000 };
typedef enum { FIRST_PAGE, LOGIN_PAGE, LOBBY_PAGE } Asked;

const char LOGIN_NAME[] = "www01.kddi-mmbb.jp";                    // the certificate has to be for it

static PortalState state;
static Asked asked;
static Address at, lobby;
static SecureLine *line;
static uint64_t since;
static char id[VALUE_ROOM], password[VALUE_ROOM], session[SESSION_DIGITS + 1];
static char request[1024], page[PAGE_ROOM + 1];
static int32_t page_size;
static bool sent, wrong_password, not_secure, unknown, has_trusted;
static KeyPrint trusted, shown;

PortalState portal_state(void) { return state; }
bool portal_wrong_password(void) { return wrong_password; }
bool portal_unknown_key(KeyPrint *key) {
    if (unknown)
        *key = shown;
    return unknown;
}
bool portal_not_secure(void) { return not_secure; }
Address portal_lobby(void) { return lobby; }
const char *portal_session(void) { return session; }

static void hang_up(void) {
    if (line)
        secure_close(line);
    line = NULL;
}

static void end(PortalState how) {
    hang_up();
    memset(password, 0, sizeof password);
    memset(request, 0, sizeof request);
    state = how;
}

void portal_close(void) { end(PORTAL_NONE); }

// ---- Asking for a page ------------------------------------------------------------------------------------------------------------------------------------------

static void ask(Asked what, const char *path, const char *form) {
    asked = what;
    if (form)
        snprintf(request, sizeof request, "POST %s HTTP/1.0\r\nHost: %s\r\nContent-Type: application/x-www-form-urlencoded\r\nContent-Length: %d\r\n\r\n%s", path,
                 LOGIN_NAME, (int)strlen(form), form);
    else
        snprintf(request, sizeof request, "GET %s HTTP/1.0\r\nHost: %s\r\n\r\n", path, LOGIN_NAME);
    page_size = 0;
    sent = false;
    since = network_milliseconds();
    hang_up();
    line = secure_open(at, LOGIN_NAME, has_trusted ? &trusted : NULL);
    if (!line) {
        not_secure = !secure_is_possible();
        end(PORTAL_NO);
    }
}

void portal_open(Address where, const char *player, const char *word, const KeyPrint *key) {
    portal_close();
    wrong_password = not_secure = unknown = false;
    has_trusted = key != NULL;
    if (key)
        trusted = *key;
    at = where;
    snprintf(id, sizeof id, "%s", player);
    snprintf(password, sizeof password, "%s", word);
    session[0] = '\0';
    state = PORTAL_ASKING;
    ask(FIRST_PAGE, the_game() == FILE_2 ? "/00000010/CRS-top.jsp" : "/00000002/CRS-top.jsp", NULL);
}

// ---- Reading a page ---------------------------------------------------------------------------------------------------------------------------------------------

// What stands between `before` and `after` behind `from`. False when it is not there, or too long.
static bool between(const char *from, const char *before, char after, char *to, size_t room) {
    const char *start = from ? strstr(from, before) : NULL;
    if (!start)
        return false;
    start += strlen(before);
    const char *stop = strchr(start, after);
    if (!stop || (size_t)(stop - start) >= room)
        return false;
    memcpy(to, start, (size_t)(stop - start));
    to[stop - start] = '\0';
    return true;
}

// The path of an address on the server we are at; the name of a computer in it is not followed.
static bool path_of(const char *address, char *path) {
    const char *behind = strstr(address, "://"), *start = behind ? strchr(behind + 3, '/') : strchr(address, '/');
    if (!start || strpbrk(start, " \r\n\t") || strlen(start) >= PATH_ROOM)
        return false;
    snprintf(path, PATH_ROOM, "%s", start);
    return true;
}

// The words in quotes that follow <CSV>, one after the other.
static const char *next_value(const char *from, char *to, size_t room) {
    const char *start = from ? strchr(from, '"') : NULL;
    if (!start || !between(start, "\"", '"', to, room))
        return NULL;
    return strchr(start + 1, '"') + 1;
}

static void add_escaped(char *to, size_t room, const char *text) {
    size_t used = strlen(to);
    for (; *text && used + 4 < room; text++)
        used += (size_t)snprintf(to + used, room - used, "%%%02X", (unsigned char)*text);
}

static bool send_login(void) {
    char action[PATH_ROOM], path[PATH_ROOM], id_name[VALUE_ROOM], password_name[VALUE_ROOM], form[512];
    // As the console does it: the comment before a field says whether it is the ID or the password; what the field is called is the server's affair.
    if (!between(strstr(page, "<form"), "action=\"", '"', action, sizeof action) || !path_of(action, path) ||
        !between(strstr(page, "<!--INPUT-ID-->"), "name=\"", '"', id_name, sizeof id_name) ||
        !between(strstr(page, "<!--INPUT-PWD-->"), "name=\"", '"', password_name, sizeof password_name))
        return false;
    snprintf(form, sizeof form, "%s=", id_name);
    add_escaped(form, sizeof form, id);
    size_t used = strlen(form);
    snprintf(form + used, sizeof form - used, "&%s=", password_name);
    add_escaped(form, sizeof form, password);
    ask(LOGIN_PAGE, path, form);
    memset(form, 0, sizeof form);
    memset(password, 0, sizeof password);
    return true;
}

static bool ask_for_lobby(void) {
    char ok[VALUE_ROOM], number[VALUE_ROOM], address[PATH_ROOM], path[PATH_ROOM], form[256];
    if (!strstr(page, "<!--CRS-game-start-->")) {
        wrong_password = true;
        return false;
    }
    const char *rest = next_value(strstr(page, "<CSV>"), ok, sizeof ok);
    rest = next_value(rest, number, sizeof number);
    rest = next_value(rest, address, sizeof address);
    if (!rest || strcmp(ok, "OK") != 0 || strlen(number) != SESSION_DIGITS || strspn(number, "0123456789") != SESSION_DIGITS || !path_of(address, path))
        return false;
    memcpy(session, number, sizeof session);
    snprintf(form, sizeof form, "connection-id=%s&user-id=", session);
    add_escaped(form, sizeof form, id);
    ask(LOBBY_PAGE, path, form);
    return true;
}

// The first lobby, "ADDRESS:PORT" or only ":PORT". It is at the computer that we logged in at.
static bool read_lobby(void) {
    char ok[VALUE_ROOM], place[VALUE_ROOM];
    const char *rest = next_value(strstr(page, "<CSV>"), ok, sizeof ok);
    rest = next_value(rest, place, sizeof place);
    const char *door = rest ? strrchr(place, ':') : NULL;
    long number = door ? strtol(door + 1, NULL, 10) : 0;
    if (!rest || strcmp(ok, "OK") != 0 || number <= 0 || number > 65535)
        return false;
    lobby = (Address){at.host, (uint16_t)number};
    end(PORTAL_DONE);
    return true;
}

void portal_step(void) {
    if (state != PORTAL_ASKING)
        return;
    SecureState how = secure_look(line);
    if (!sent && how == SECURE_OPEN) {
        sent = secure_send(line, request, (int32_t)strlen(request));
        if (sent)
            memset(request, 0, sizeof request);
    }
    if (sent && how == SECURE_OPEN) {
        page_size += secure_receive(line, page + page_size, PAGE_ROOM - page_size);
        page[page_size] = '\0';
        how = secure_look(line);
    }
    if (page_size == PAGE_ROOM || network_is_past(since, ANSWER_WITHIN) || how == SECURE_BROKEN || how == SECURE_REFUSED || how == SECURE_UNKNOWN) {
        not_secure = how == SECURE_REFUSED;
        unknown = how == SECURE_UNKNOWN;
        if (unknown)
            shown = secure_key(line);
        end(PORTAL_NO);
        return;
    }
    if (how != SECURE_ENDED)
        return;
    bool good = asked == FIRST_PAGE ? send_login() : asked == LOGIN_PAGE ? ask_for_lobby() : read_lobby();
    if (!good)
        end(PORTAL_NO);
}
