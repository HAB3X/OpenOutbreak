// The rooms there are: those that the finder hears of in the player's own network, and the one the player is in.
#include <stdio.h>
#include <string.h>

#include "../network/finder.h"
#include "../network/our_room.h"
#include "../network/room_code.h"
#include "../network/router.h"
#include "../network/the_game.h"
#include "../platform/settings.h"
#include "rooms.h"
#include "server_rooms.h"
#include "../network/lobby.h"

static Address entered;
static char entered_with[PASSWORD_ROOM];

static bool by_server;                       // what is under way, or the room that the player is in, is a server's

static int32_t count(RoomList list) { return list == LIST_LOCAL ? finder_count() : lobby_count(); }
static const Room *at(RoomList list, int32_t i) { return list == LIST_LOCAL ? finder_room(i) : lobby_room(i); }
const RoomSource real_rooms = {count, at, servers_count, servers_at};

RoomAnswer rooms_answer(void) {
    if (by_server)
        return server_answer();
    switch (room_state()) {
    case ROOM_ENTERING:
        return ANSWER_WAIT;
    case ROOM_ENTERED:
        return ANSWER_IN;
    case ROOM_MATCH:
        return ANSWER_MATCH;
    case ROOM_OVER:
        return ANSWER_NO;
    case ROOM_NONE:
        break;
    }
    return ANSWER_NONE;
}

const char *rooms_why_not(void) {
    static const char *const words[REASONS] = {"Connection Lost", "Room Is Full", "Wrong Password", "Connection Lost", "Removed by the Host", "Different Version", "Room Closed", NULL};
    if (!by_server && room_reason() == OTHER_GAME)
        return the_game() == FILE_1 ? "Room Is for File 2" : "Room Is for File 1";
    return by_server ? server_why_not() : words[room_reason()];
}

static void enter(Address where, const char *password) {
    entered = where;
    snprintf(entered_with, sizeof entered_with, "%s", password);
    room_enter(entered, entered_with, settings.player_name);
}

static Address wanted;
static int32_t wanted_there;                 // the place in the server's list
void rooms_want(const Room *room) {
    static Room kept;
    by_server = false;
    for (int32_t i = 0; i < lobby_count(); i++)
        if (lobby_room(i) == room)
            by_server = true, wanted_there = i;
    if (!by_server && !finder_address(room, &wanted))
        return;
    kept = *room;                            // it can go from the list while we knock
    room_choose(&kept);
}

static void enter_there(const char *password) {
    snprintf(entered_with, sizeof entered_with, "%s", password);
    lobby_enter(wanted_there, entered_with);
}
void rooms_enter(const char *password) { by_server ? enter_there(password) : enter(wanted, password); }

bool rooms_enter_code(const char *text) {
    static const Room by_code = {.name = "Joining", .places = PLAYERS};
    Address where;
    if (!room_code_read(text, &where))
        return false;
    finder_at_home(where, &where);
    by_server = false;
    room_choose(&by_code);
    enter(where, "");
    return true;
}

bool rooms_is_final(void) { return by_server ? !server_is_there() || lobby_reason() == ROOM_CLOSED : room_state() == ROOM_OVER && (room_reason() == REMOVED || room_reason() == OTHER_GAME); }
bool rooms_wrong_password(void) { return by_server ? server_wrong_password() : room_state() == ROOM_OVER && room_reason() == WRONG_PASSWORD; }
bool rooms_gave_password(void) { return entered_with[0] != '\0'; }
void rooms_enter_again(const char *password) {
    if (by_server) {
        enter_there(password ? password : entered_with);
        return;
    }
    if (password)
        snprintf(entered_with, sizeof entered_with, "%s", password);
    room_enter(entered, entered_with, settings.player_name);
}

bool rooms_open(int32_t scenario, int32_t difficulty, int32_t places, const char *password, SeenBy seen, bool voices, const RuleSet *rules) {
    RoomWishes wishes = {.scenario = scenario, .difficulty = difficulty, .places = places, .voices = voices, .seen = seen == SEEN_HERE || seen == SEEN_FROM_THE_INTERNET, .from_the_internet = seen == SEEN_FROM_THE_INTERNET};
    snprintf(wishes.name, sizeof wishes.name, "%.19s's Room", settings.player_name);
    snprintf(wishes.password, sizeof wishes.password, "%s", password);
    by_server = seen == SEEN_AT_SERVER;
    if (by_server) {
        static Room to_be;
        to_be = (Room){.scenario = (int8_t)scenario, .difficulty = (int8_t)difficulty, .places = (int8_t)places};
        snprintf(to_be.name, sizeof to_be.name, "%s", wishes.name);
        room_choose(&to_be);
        lobby_make(&wishes);
        return server_is_there();
    }
    rules_pack(rules, wishes.rules);
    return room_host(&wishes, settings.player_name, KEVIN);
}

static void go_to_server(int32_t i) {
    static Room place;
    by_server = true;
    place = (Room){.places = PLAYERS};
    snprintf(place.name, sizeof place.name, "%s", servers_at(i)->name);
    room_choose(&place);
}

void rooms_connect(int32_t i, const char *id, const char *password) {
    go_to_server(i);
    server_connect(i, id, password);
}

bool rooms_has_login(int32_t i) { return server_has_login(i); }

bool rooms_connect_again(int32_t i) {
    go_to_server(i);
    return server_connect_again(i);
}

void rooms_sign_out(int32_t i) { server_sign_out(i); }

ServerKey rooms_server_key(char letters[20]) { return by_server ? server_key(letters) : KEY_FINE; }
void rooms_trust_server(void) { server_trust(); }
bool rooms_come_in(void) { return by_server && lobby_state() == LOBBY_ENTERING; }
bool rooms_connected(void) { return server_is_there(); }
bool rooms_come_back(void) { return by_server && server_come_back(); }

const Room *rooms_now(void) { return by_server ? lobby_room_now() : room_now(); }
bool rooms_mine(void) { return by_server ? lobby_is_host() : room_is_mine(); }
bool rooms_can_remove(void) { return !by_server && room_is_mine(); }
void rooms_ready(bool ready) { by_server ? lobby_ready(ready) : room_ready(ready); }
void rooms_survivor(int32_t survivor) { by_server ? lobby_survivor(survivor) : room_survivor(survivor); }
void rooms_start(void) { by_server ? lobby_start() : room_start(); }
void rooms_say(const char *text) { by_server ? lobby_say(text) : room_say(text); }
void rooms_remove(int32_t seat) { room_remove(seat); }
void rooms_mute(int32_t seat) { by_server ? lobby_mute(seat) : room_mute(seat); }
bool rooms_words(RoomWords *last) {
    const ChatLine *line = by_server ? lobby_chat(0) : room_chat(0);
    if (line)
        *last = (RoomWords){line->name, line->text};
    return line != NULL;
}

// Leaves the room, or stops what is under way. A server stays connected when only its room is left.
void rooms_leave(void) {
    if (!by_server)
        room_leave();
    else if (lobby_state() == LOBBY_IN_ROOM)
        lobby_leave();
    else if (!server_is_there())
        server_leave();
}

void rooms_leave_all(void) {
    room_leave();
    server_leave();
}

bool room_all_ready(void) {
    const Room *room = lobby_room_now();
    if (!rooms_are_real() || !by_server || !room)
        return rooms_are_real() && !by_server && room_can_start();
    bool ready = lobby_is_host() && room_players(room) >= 2;
    for (int i = 0; i < PLAYERS; i++)
        ready &= !room->players[i].here || room->players[i].ready;
    return ready;
}
bool room_is_open(void) { return !by_server && room_state() == ROOM_ENTERED; }

WayIn rooms_way_in(void) {
    static const WayIn ways[] = {[ROUTER_NONE] = WAY_NOT_ASKED, [ROUTER_ASKING] = WAY_OPENING, [ROUTER_OPEN] = WAY_OPEN, [ROUTER_NO] = WAY_CLOSED, [ROUTER_BEHIND] = WAY_BLOCKED};
    return by_server || !room_is_mine() ? WAY_NOT_ASKED : ways[router_state()];
}

int32_t rooms_door(void) { return room_address().port; }
int32_t rooms_match_door(void) { return room_address().port + ROOM_TO_MATCH; }

const char *room_code(void) {
    static char code[ROOM_CODE + 1];
    code[0] = '\0';
    if (!by_server && room_is_mine() && rooms_way_in() != WAY_OPENING)
        room_code_write(room_address(), code);
    return code;
}

bool rooms_begin_match(void) {
    MatchSettings match;
    if (!(by_server ? lobby_take_match(&match) : room_take_match(&match)))
        return false;
    match_prepare(&match);
    return true;
}
