// One player in a server's lobby: "lobby_test PORT host CERTIFICATE GAME KEY" logs in and makes a room, "guest" enters it, first with a wrong password. Both come to a match.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../network/portal.h"
#include "../network/secure_line.h"
#include "../network/the_game.h"

enum { MOST_STEPS = 20000 };
static bool is_host;
static int32_t wanted_scenario = THE_HIVE;

static void fail(const char *what) {
    printf("%s: %s (state %d, reason %d)\n", is_host ? "host" : "guest", what, lobby_state(), lobby_reason());
    exit(1);
}

static void until(bool (*there)(void), const char *what) {
    for (int i = 0; i < MOST_STEPS; i++) {
        lobby_step();
        if (there())
            return;
        network_rest(1);
    }
    fail(what);
}

static bool has_answer(void) {
    portal_step();
    return portal_state() == PORTAL_DONE || portal_state() == PORTAL_NO;
}
static bool is_inside(void) { return lobby_state() == LOBBY_INSIDE; }
static bool sees_a_room(void) { return lobby_count() == 1; }
static bool is_refused(void) { return lobby_reason() == WRONG_PASSWORD; }
static bool in_room(void) { return lobby_room_now() && lobby_room_now()->players[0].here; }
static bool heard(void) { return lobby_chat(0) && strcmp(lobby_chat(0)->text, "hi there") == 0 && strcmp(lobby_chat(0)->name, "Reyes") == 0; }
static bool both_ready(void) {
    const Room *r = lobby_room_now();
    return r && r->players[0].ready && r->players[1].here && r->players[1].ready && r->players[1].survivor != KEVIN;
}
static MatchSettings match;
static SecureLine *for_another_name;
static bool is_judged(void) { return secure_look(for_another_name) != SECURE_OPENING; }
static bool begins(void) { return lobby_take_match(&match); }

int main(int count, char **words) {
    if (count != 6)
        return 2;
    the_game_is(atoi(words[4]));
    if (the_game() == FILE_2)
        wanted_scenario = SHOWDOWN_2;
    is_host = strcmp(words[2], "host") == 0;
    Address login = {THIS_COMPUTER, (uint16_t)atoi(words[1])};
    const char *name = is_host ? "Marlowe" : "Reyes";
    KeyPrint key = {0}, other, wanted;
    if (!secure_is_possible())
        fail("this system has no encryption");
    portal_open(login, name, "secret", NULL);
    until(has_answer, "no answer from the login page");
    if (portal_state() != PORTAL_NO || portal_not_secure() || !portal_unknown_key(&key))
        fail("a certificate that nobody vouches for was taken");
    if (!key_print_read(words[5], (int32_t)strlen(words[5]), &wanted) || memcmp(&key, &wanted, sizeof key) != 0)
        fail("the fingerprint is not the key's");
    other = key;
    other.bytes[31] ^= 1;
    portal_open(login, name, "secret", &other);
    until(has_answer, "no answer from the login page");
    if (portal_state() != PORTAL_NO || !portal_unknown_key(&wanted))
        fail("another key than the trusted one was taken");
    static uint8_t certificate[4096];
    FILE *file = fopen(words[3], "rb");
    secure_trust_here(certificate, file ? (int32_t)fread(certificate, 1, sizeof certificate, file) : 0);
    for_another_name = secure_open(login, "somebody.example", NULL);
    until(is_judged, "no judgement about a certificate");
    if (secure_look(for_another_name) != SECURE_UNKNOWN)
        fail("a certificate for somebody else was taken");
    secure_close(for_another_name);
    for_another_name = secure_open(login, LOGIN_NAME, NULL);
    until(is_judged, "no judgement about a certificate");
    if (secure_look(for_another_name) != SECURE_OPEN)
        fail("a certificate that the system vouches for was not taken");
    secure_close(for_another_name);
    portal_open(login, name, "secret", &key);
    until(has_answer, "no answer from the login page");
    if (portal_state() != PORTAL_NO || !portal_wrong_password())
        fail("a wrong password was taken");
    portal_open(login, name, is_host ? "ewolraM" : "seyeR", &key);
    until(has_answer, "no answer from the login page");
    if (portal_state() != PORTAL_DONE)
        fail("could not log in");
    LobbyVisit visit = {.at = portal_lobby(), .survivor = KEVIN};
    strcpy(visit.session, portal_session());
    strcpy(visit.name, name);
    lobby_open(&visit);
    until(is_inside, "did not come in");
    if (is_host) {
        RoomWishes wishes = {.name = "Marlowe's Room", .password = "abc", .scenario = wanted_scenario, .difficulty = HARD, .places = 3};
        lobby_make(&wishes);
        while (lobby_state() == LOBBY_INSIDE) {
            if (!lobby_is_busy())
                fail("on the way into a room, and not said so");
            lobby_step();
            network_rest(1);
        }
    } else {
        until(sees_a_room, "sees no room");
        const Room *r = lobby_room(0);
        if (strcmp(r->name, "Marlowe's Room") != 0 || r->scenario != wanted_scenario || r->difficulty != HARD || r->places != 3 || !r->locked || room_players(r) != 1)
            fail("the room is told wrongly");
        lobby_enter(0, "wrong");
        until(is_refused, "a wrong password was not refused");
        lobby_enter(0, "abc");
    }
    until(in_room, "is in no room");
    if (!is_host) {
        lobby_say("hi there");
        lobby_ready(true);
    }
    until(heard, "did not hear the words");
    until(both_ready, "not both are ready");
    const RoomPlayer *p = lobby_room_now()->players;
    if (p[0].survivor != KEVIN || p[1].survivor != MARK || strcmp(p[1].name, "Reyes") != 0 || !p[0].is_host || p[is_host ? 0 : 1].is_me == false)
        fail("the players are told wrongly");
    if (is_host)
        lobby_start();
    until(begins, "no match began");
    if (match.players != 2 || match.me != !is_host || match.scenario != scenario_number(wanted_scenario) || match.difficulty != HARD || match.at.host != THIS_COMPUTER || strcmp(match.code, visit.session) != 0)
        fail("the match is told wrongly");
    if (is_host) {
        // Back from the match, which he has cleared with Mark. The server asks for it at the login.
        lobby_match_went(5400, 1234, 1u << MARK);
        lobby_open(&visit);
        until(is_inside, "did not come in again");
    }
    printf("%s: comes to the match\n", is_host ? "host" : "guest");
    return 0;
}
