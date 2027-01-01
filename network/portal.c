#include "portal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define strncasecmp _strnicmp
#else
#include <strings.h>
#endif

#include "login_page.h"
#include "secure_line.h"
#include "the_game.h"

enum { PAGE_ROOM = 16 * 1024, VALUE_ROOM = 64, ANSWER_WITHIN = 15000, MOST_TURNS = 6 };
typedef enum { FIRST_PAGE, LOGIN_PAGE, LOBBY_PAGE } Asked;

const char LOGIN_NAME[] = "www01.kddi-mmbb.jp";                    // the certificate has to be for it

static PortalState state;
static Asked asked;
static Address at, lobby;
static SecureLine *line;
static uint64_t since;
static char id[VALUE_ROOM], password[VALUE_ROOM], session[SESSION_DIGITS + 1];
static char request[FORM_ROOM + COOKIES_ROOM + 512], cookies[COOKIES_ROOM], page[PAGE_ROOM + 1], here[PAGE_PATH];
static int32_t page_size, turns;
static bool sent, wrong_password, not_secure, unknown, has_trusted;
static KeyPrint trusted, shown;
static char story[900];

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
const char *portal_story(void) { return story; }

static void hang_up(void) {
    if (line)
        secure_close(line);
    line = NULL;
}

static void end(PortalState how) {
    hang_up();
    memset(password, 0, sizeof password);
    memset(request, 0, sizeof request);
    memset(cookies, 0, sizeof cookies);
    state = how;
}

void portal_close(void) { end(PORTAL_NONE); }

// ---- Asking for a page ------------------------------------------------------------------------------------------------------------------------------------------

static void ask(Asked what, const char *path, const char *form) {
    asked = what;
    snprintf(here, sizeof here, "%s", path);
    int used = snprintf(request, sizeof request, "%s %s HTTP/1.0\r\nHost: %s\r\n", form ? "POST" : "GET", path, LOGIN_NAME);
    if (cookies[0])
        used += snprintf(request + used, sizeof request - (size_t)used, "Cookie: %s\r\n", cookies);
    if (form)
        snprintf(request + used, sizeof request - (size_t)used, "Content-Type: application/x-www-form-urlencoded\r\nContent-Length: %d\r\n\r\n%s", (int)strlen(form), form);
    else
        snprintf(request + used, sizeof request - (size_t)used, "\r\n");
    page_size = 0;
    page[0] = '\0';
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
    turns = 0;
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

// The words in quotes that follow <CSV>, one after the other.
static const char *next_value(const char *from, char *to, size_t room) {
    const char *start = from ? strchr(from, '"') : NULL;
    if (!start || !between(start, "\"", '"', to, room))
        return NULL;
    return strchr(start + 1, '"') + 1;
}

// Where the page sends its reader, he goes, as with a browser
static bool goes_on(void) {
    char path[PAGE_PATH];
    if (!(page_sent_away(page, here, path) || page_goes_on(page, here, path)) || ++turns > MOST_TURNS)
        return false;
    ask(asked, path, NULL);
    return true;
}

// The first page is the form, or sends its reader on to it, as a browser would go.
static bool send_login(void) {
    char path[PAGE_PATH], form[FORM_ROOM];
    if (goes_on())
        return true;
    bool good = page_login(page, here, id, password, path, form);
    if (good)
        ask(LOGIN_PAGE, path, form);
    memset(form, 0, sizeof form);
    memset(password, 0, sizeof password);
    return good;
}

static bool ask_for_lobby(void) {
    char ok[VALUE_ROOM], number[VALUE_ROOM], address[PAGE_PATH], path[PAGE_PATH], form[FORM_ROOM] = "";
    if (!strstr(page, "<!--CRS-game-start-->")) {
        wrong_password = page_asks_password(page) || strstr(page, "<!--CRS-error-->");       // the same question again, or a plain no
        if (wrong_password)
            return false;
        if (page_press(page, here, path, form) && ++turns <= MOST_TURNS) {
            ask(LOGIN_PAGE, path, form);
            return true;
        }
        return goes_on();
    }
    const char *rest = next_value(strstr(page, "<CSV>"), ok, sizeof ok);
    rest = next_value(rest, number, sizeof number);
    rest = next_value(rest, address, sizeof address);
    if (!rest || strcmp(ok, "OK") != 0 || strlen(number) != SESSION_DIGITS || strspn(number, "0123456789") != SESSION_DIGITS || !page_path(here, address, path))
        return false;
    memcpy(session, number, sizeof session);
    page_add(form, "connection-id", session);
    page_add(form, "user-id", id);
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

// Where the page's own text begins; NULL: not there yet.
static const char *body_of_page(void) {
    const char *ends = strstr(page, "\r\n\r\n");
    return ends ? ends + 4 : NULL;
}

// A server that says how long its page is need not hang up after it.
static bool is_whole(bool was_cut_off) {
    const char *body = body_of_page(), *length = NULL;
    if (!body)
        return false;
    for (const char *row = strstr(page, "\r\n"); row && row + 4 < body && !length; row = strstr(row + 2, "\r\n"))
        if (strncasecmp(row + 2, "Content-Length:", 15) == 0)
            length = row + 17;
    return length ? page_size - (body - page) >= strtol(length, NULL, 10) : was_cut_off && (strstr(body, "</html>") || strstr(body, "</HTML>"));
}

static void tell_story(SecureState how, bool is_late) {
    static const char *const pages[] = {"the first page", "the answer to the login", "the page with the lobby"};
    static const char *const lines[] = {[SECURE_OPENING] = "not open yet", [SECURE_OPEN] = "open", [SECURE_ENDED] = "ended", [SECURE_REFUSED] = "refused", [SECURE_UNKNOWN] = "unknown key",
                                        [SECURE_BROKEN] = "broken"};
    char status[4] = "";
    if (strncmp(page, "HTTP/", 5) == 0 && page_size > 12)
        snprintf(status, sizeof status, "%.3s", page + 9);
    snprintf(story, sizeof story, "%s: line %s%s, %s, %d bytes, status %s, marks%s%s%s%s", pages[asked], lines[how], is_late ? ", too late" : "", sent ? "asked" : "not asked", (int)page_size,
             status[0] ? status : "none", strstr(page, "<form") ? " form" : "", strstr(page, "<!--INPUT-ID-->") ? " id" : "", strstr(page, "<!--CRS-game-start-->") ? " start" : "",
             strstr(page, "<CSV>") ? " csv" : "");
    // Behind the login only where the page leads, without what stands behind a question mark. Before it the page is the same for everybody, and what it says helps.
    size_t used = strlen(story);
    used += (size_t)snprintf(story + used, sizeof story - used, ", turn %d, at %.*s", (int)turns, (int)strcspn(here, "?;"), here);
    char to[PAGE_PATH];
    if (page_sent_away(page, here, to) || page_goes_on(page, here, to))
        used += (size_t)snprintf(story + used, sizeof story - used, ", leads to %.*s", (int)strcspn(to, "?;"), to);
    if (asked != FIRST_PAGE || !body_of_page() || used + 3 >= sizeof story)
        return;
    used += (size_t)snprintf(story + used, sizeof story - used, ": ");
    for (const char *from = body_of_page(); *from && used + 1 < sizeof story; from++)
        if (*from > ' ' || (*from == ' ' && story[used - 1] != ' '))
            story[used++] = *from;
    story[used] = '\0';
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
    if (sent && (how == SECURE_OPEN || how == SECURE_BROKEN) && page_size < PAGE_ROOM && is_whole(how == SECURE_BROKEN))
        how = SECURE_ENDED;
    bool is_late = network_is_past(since, ANSWER_WITHIN);
    if (page_size == PAGE_ROOM || is_late || how == SECURE_BROKEN || how == SECURE_REFUSED || how == SECURE_UNKNOWN) {
        not_secure = how == SECURE_REFUSED;
        unknown = how == SECURE_UNKNOWN;
        if (unknown)
            shown = secure_key(line);
        tell_story(how, is_late);
        end(PORTAL_NO);
        return;
    }
    if (how != SECURE_ENDED)
        return;
    tell_story(how, false);
    page_cookies(page, cookies);
    bool good = asked == FIRST_PAGE ? send_login() : asked == LOGIN_PAGE ? ask_for_lobby() : read_lobby();
    if (!good)
        end(PORTAL_NO);
}
