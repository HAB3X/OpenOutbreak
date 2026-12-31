// Tests of the network side alone, on this computer only: sockets, lines, packets, the middle of a match. No game code runs here.
#include "../network/gate.h"
#include "../network/match.h"
#include "../network/certificate_key.h"
#include "../network/finder.h"
#include "../network/name_question.h"
#include "../network/our_room.h"
#include "../network/router.h"
#include "../network/router_words.h"
#include "../network/strangers.h"
#include "../network/records.h"
#include "../network/relay.h"
#include "../network/room_code.h"
#include "../network/room_words.h"
#include "../network/server_place.h"
#include "../network/the_game.h"
#include "../network/voice_post.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int passed, failed;

static void check(bool right, const char *what) {
    printf("  %s: %s\n", right ? "ok" : "WRONG", what);
    if (right)
        passed++;
    else
        failed++;
}

// Looks at a line until it is in this state or two seconds have gone by.
// Hung up on, one way or the other: a line that is still being written to when that happens breaks.
static bool is_out(Line *line) {
    for (int i = 0; i < 2000 && line_look(line).state == LINE_OPEN; i++)
        network_rest(1);
    return line_look(line).state != LINE_OPEN;
}

static bool becomes(Line *line, LineState state) {
    for (uint64_t start = network_milliseconds(); network_milliseconds() - start < 2000;)
        if (line_look(line).state == state)
            return true;
    return false;
}

static int32_t receive_all(Line *line, uint8_t *to, int32_t size) {
    int32_t done = 0;
    for (uint64_t start = network_milliseconds(); done < size && network_milliseconds() - start < 2000;)
        done += line_receive(line, to + done, size - done);
    return done;
}

static Line *accept_line(Socket listening) {
    Address from;
    for (uint64_t start = network_milliseconds(); network_milliseconds() - start < 2000;) {
        Socket s = socket_accept(listening, &from);
        if (s != NO_SOCKET)
            return line_take_over(s);
    }
    return NULL;
}

static void only_this_computer(void) {
    check(line_open((Address){0xC0000201, 9}) == NULL, "another computer cannot be reached as long as nobody allowed it");
    Address everywhere = {0, 0};
    check(socket_listen(&everywhere) == NO_SOCKET, "nor can this one be reached from outside");
    network_allow_outside(true);
    check(network_may_reach(0xC0000201), "after it was allowed, it may");
    network_allow_outside(false);
}

static void two_ends(void) {
    Address door = {THIS_COMPUTER, 0};
    Socket listening = socket_listen(&door);
    Line *near = line_open(door), *far = accept_line(listening);
    check(near != NULL && far != NULL && becomes(near, LINE_OPEN) && becomes(far, LINE_OPEN), "a line opens between two ends");

    static uint8_t sent[100000], got[sizeof sent];
    for (uint32_t i = 0; i < sizeof sent; i++)
        sent[i] = (uint8_t)(i * 7 + i / 251);
    int32_t given = 0, taken = 0;
    for (uint64_t start = network_milliseconds(); taken < (int32_t)sizeof got && network_milliseconds() - start < 5000;) {
        int32_t part = (int32_t)sizeof sent - given < 977 ? (int32_t)sizeof sent - given : 977;
        if (part && line_send(near, sent + given, part))
            given += part;
        taken += line_receive(far, got + taken, (int32_t)sizeof got - taken < 613 ? (int32_t)sizeof got - taken : 613);
    }
    check(taken == (int32_t)sizeof got && memcmp(sent, got, sizeof sent) == 0, "100,000 bytes in odd pieces arrive whole and in order");

    check(!line_send(near, sent, LINE_ROOM + 1), "more than a line has room for is refused as a whole");
    check(!line_send(near, sent, -1) && line_receive(far, got, 10) == 0, "nothing of it goes out");

    int32_t stuffed = 0;
    while (stuffed < 100000000 && line_send(near, sent, 10000))
        stuffed += 10000;
    check(line_look(near).state == LINE_OPEN, "a side that does not read fills the line, and it stays open");
    network_skip_time(SENDING_LIMIT + 1000);
    check(line_look(near).state == LINE_BROKEN, "after 20 seconds without a byte going out it is given up");
    line_close(near);
    line_close(far);

    near = line_open(door), far = accept_line(listening);
    check(becomes(near, LINE_OPEN) && line_send(far, "last words", 10), "a new line opens in the same place");
    line_close(far);
    check(becomes(near, LINE_ENDED) && receive_all(near, got, 10) == 10 && memcmp(got, "last words", 10) == 0,
          "what was said before hanging up can still be read");
    check(!line_send(near, "x", 1), "nothing can be said to someone who has hung up");
    line_close(near);
    line_close(NULL);
    check(line_receive(NULL, got, 1) == 0 && !line_send(NULL, got, 0) && line_look(NULL).state == LINE_BROKEN, "a line that is not there does no harm");
    socket_close(listening);
}

static void nobody_answers(void) {
    Address door = {THIS_COMPUTER, 0};
    Socket listening = socket_listen(&door);
    socket_close(listening);
    Line *line = line_open(door);
    check(line == NULL || becomes(line, LINE_BROKEN), "a closed door is noticed at once");
    line_close(line);

    // A listener that lets nobody in: when its queue is full, the next one that knocks hears nothing.
    listening = socket_listen(&door);
    Socket queue[200];
    int count = 0;
    while (count < 200 && (queue[count] = socket_connect(door)) != NO_SOCKET) {
        for (uint64_t start = network_milliseconds(); socket_state(queue[count]) == SOCKET_BUSY && network_milliseconds() - start < 50;)
            ;
        if (socket_state(queue[count++]) == SOCKET_BUSY)
            break;
    }
    line = line_open(door);
    check(line_look(line).state == LINE_OPENING, "someone who does not answer keeps a line opening");
    network_skip_time(OPENING_LIMIT - 1000);
    check(line_look(line).state == LINE_OPENING, "for nine seconds");
    network_skip_time(2000);
    check(line_look(line).state == LINE_BROKEN, "after ten it is given up");
    line_close(line);
    while (count)
        socket_close(queue[--count]);
    socket_close(listening);
}

static void packets(void) {
    static const struct { uint8_t bytes[8]; int32_t count, size; bool sound; const char *what; } cases[] = {
        {{2, 0xF1}, 2, 2, true, "still here"},
        {{3, 0x91, 0}, 3, 3, true, "a step of the start"},
        {{3, 0x91, 9}, 3, 3, false, "a step there is not"},
        {{7, 0x21, 7, 1, 2, 3, 4}, 7, 7, true, "a ping of the last round"},
        {{7, 0x21, 8, 1, 2, 3, 4}, 7, 7, false, "a ping of a round there is not"},
        {{8, 0x31, 0, 7, 1, 2, 3, 4}, 8, 8, true, "its answer"},
        {{8, 0x31, 0, 200, 1, 2, 3, 4}, 8, 8, false, "an answer that would be written past the game's list"},
        {{8, 0x41, 0, 0, 0, 0, 0, 0}, 8, 8, true, "a record"},
        {{3, 0x41, 0}, 3, 3, false, "a record without its heading"},
        {{2, 0x71}, 2, 2, false, "a padded record of two bytes"},
        {{3, 0xA1, 0}, 3, 3, false, "a kind that does not exist"},
        {{2, 0xF2}, 2, 2, false, "somebody else's name on it"},
        {{0}, 1, -1, false, "a length of 0"},
        {{1, 0xF1}, 2, -1, false, "a length of 1"},
        {{201, 0x41}, 2, -1, false, "a length of 201"},
        {{40, 0x41}, 2, -1, false, "a player's packet of 40 bytes"},
        {{8, 0x41, 0}, 3, 0, false, "half a packet"},
        {{0}, 0, 0, false, "nothing yet"},
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
        int32_t size = frame_size(cases[i].bytes, cases[i].count);
        check(size == cases[i].size && (size <= 0 || frame_is_sound(cases[i].bytes, size, 1) == cases[i].sound), cases[i].what);
    }
    uint8_t question[QUESTION_SIZE], answer[ANSWER_SIZE];
    uint16_t number;
    char code[CODE_DIGITS + 1];
    static const uint8_t as_the_console_does[ANSWER_SIZE] = {0x82, 2, 0x10, 0x31, 0, 10, 0xFF, 0xFE, 0, 0xFF, 0xFF, 0xFF,
                                                             '6', '6', '7', '6', '8', '7', '1', '2', '1', '2'};
    write_question(question, 0xFFFE);
    check(read_question(question, &number) && number == 0xFFFE, "the server's question can be read");
    write_answer(answer, number, "12345678");
    check(memcmp(answer, as_the_console_does, 8) == 0 && memcmp(answer + SERVER_HEAD, as_the_console_does + SERVER_HEAD, 10) == 0,
          "the answer is the console's: each half of the code and the question's number");
    check(read_answer(answer, number, code) && strcmp(code, "12345678") == 0, "and gives the code back");
    answer[15] = 'x';
    check(!read_answer(answer, number, code) && !read_answer(as_the_console_does, 7, code), "a letter in it, or the answer to another question, does not");
}

static Line *enter(Address at, const char *code) {
    Line *line = line_open(at);
    uint8_t question[QUESTION_SIZE], answer[ANSWER_SIZE];
    uint16_t number;
    if (receive_all(line, question, sizeof question) != sizeof question || !read_question(question, &number))
        return NULL;
    write_answer(answer, number, code);
    line_send(line, answer, sizeof answer);
    return line;
}

static bool comes_to(Relay *relay, int here) {
    for (uint64_t start = network_milliseconds(); network_milliseconds() - start < 2000; network_rest(1))
        if (relay_counts(relay).here == here)
            return true;
    return false;
}

static bool hears(Line *line, const void *bytes, int32_t size) {
    uint8_t got[64];
    return receive_all(line, got, size) == size && memcmp(got, bytes, (size_t)size) == 0;
}

static void middle_of_a_match(void) {
    RelaySettings settings;
    check(!relay_read("127.0.0.1:1,1234567,11111111", &settings) && !relay_read("127.0.0.1:1,11111111", &settings) &&
          !relay_read("127.0.0.999:1,11111111,22222222", &settings) && relay_read("127.0.0.1:1,11111111,22222222,33333333", &settings) &&
          settings.players == 3, "a match is read from its line of text");
    settings.at.port = 0;
    Relay *relay = relay_open(&settings);
    Line *one = enter(settings.at, "11111111"), *two = enter(settings.at, "22222222"), *three = enter(settings.at, "33333333");
    check(comes_to(relay, 3), "three players come in with their codes");
    Line *stranger = enter(settings.at, "44444444"), *twin = enter(settings.at, "22222222");
    check(becomes(stranger, LINE_ENDED) && becomes(twin, LINE_ENDED) && relay_counts(relay).here == 3, "a stranger, and a second one with the same code, do not");

    uint8_t good[] = {7, 0x20, 3, 1, 2, 3, 4}, other[] = {2, 0xF2}, nothing;
    enum { GOOD = sizeof good };
    check(line_send(one, good, GOOD) && hears(two, good, GOOD) && hears(three, good, GOOD), "what one says all the others hear");
    network_rest(50);
    check(line_receive(one, &nothing, 1) == 0, "he does not hear himself");

    uint8_t as_somebody_else[] = {2, 0xF1};
    line_send(one, as_somebody_else, 2);
    line_send(one, good, GOOD);
    check(hears(two, good, GOOD) && hears(three, good, GOOD), "a packet in another player's name is dropped, the next one arrives");
    network_skip_time(5000);
    for (int i = 0; i < 9; i++)
        line_send(one, as_somebody_else, 2);
    line_send(one, good, GOOD);
    check(hears(two, good, GOOD) && hears(three, good, GOOD), "a fault now and then is forgiven");
    for (int i = 0; i < 10; i++)
        line_send(one, as_somebody_else, 2);
    check(comes_to(relay, 2) && becomes(one, LINE_ENDED), "ten at once cost him his place");
    check(line_send(three, other, 2) && hears(two, other, 2), "the others play on");
    line_send(two, "", 1);
    check(comes_to(relay, 1), "a packet of length 0 ends that player's line, and only his");
    Line *back = enter(settings.at, "22222222");
    check(comes_to(relay, 2) && line_send(back, "\2\361", 2) && hears(three, "\2\361", 2), "he can come back with his code");
    check(relay_counts(relay).refused == 1 + 9 + 1 + 1, "every broken packet was counted");
    check(comes_to(relay, 2), "two are left");
    static uint8_t flood[70000];
    for (unsigned i = 0; i < sizeof flood; i += 7)
        memcpy(flood + i, (uint8_t[]){7, 0x22, 3, 1, 2, 3, 4}, 7);
    for (uint32_t given = 0; given < sizeof flood && line_look(three).state == LINE_OPEN;)
        if (line_send(three, flood + given, 700))
            given += 700;
    check(comes_to(relay, 1) && is_out(three) && line_look(back).state == LINE_OPEN, "somebody who floods the others is left out, and not the one who reads slowly");
    network_skip_time(60000);
    for (int i = 0; i < 230; i++)                 // ten times what the game sent in its fullest second
        line_send(back, "\2\361", 2);
    check(comes_to(relay, 1) && line_look(back).state == LINE_OPEN, "ten times as many packets as the game sends are taken");
    for (int i = 0; i < 400; i++)
        line_send(back, "\2\361", 2);
    check(comes_to(relay, 0) && is_out(back), "many tiny packets cost him his place too");
    Line *last = enter(settings.at, "33333333");
    check(comes_to(relay, 1), "there is still room for the next one");
    relay_close(relay);
    check(becomes(last, LINE_ENDED), "at the end everybody is hung up on");
    line_close(last);
    line_close(one), line_close(two), line_close(three), line_close(stranger), line_close(twin), line_close(back);
}

// The game has room for 4,096 bytes of each player: a burst comes to it in parts, and nothing is lost or out of order.
static void a_burst(void) {
    Address door = {THIS_COMPUTER, 0};
    Socket listening = socket_listen(&door);
    Line *near = line_open(door), *far = accept_line(listening);
    static Gate gate;
    gate_open(&gate, near, 0, 2);
    enum { PINGS = 400, SIZE = 7 };
    uint8_t ping[SIZE] = {SIZE, 0x21, 3}, got[GATE_ROOM];
    for (int i = 0; i < PINGS; i++) {
        ping[3] = (uint8_t)i, ping[4] = (uint8_t)(i >> 8);
        line_send(far, ping, SIZE);
    }
    for (int i = 0; i < 1000 && line_look(near).waiting < PINGS * SIZE; i++)
        line_look(far), network_rest(1);
    int most = 0, given = 0;
    bool in_order = true;
    for (int step = 0; step < 40; step++) {
        gate_next_step(&gate);
        int of_step = 0;
        for (int32_t size; (size = gate_receive(&gate, got, sizeof got)) > 0; of_step += size)
            for (int32_t at = 0; at < size; at += SIZE, given++)
                in_order &= got[at + 3] == (uint8_t)given && got[at + 4] == given >> 8;
        most = of_step > most ? of_step : most;
    }
    check(given == PINGS && in_order, "a burst comes to the game whole and in order");
    check(most == STEP_PACKETS * SIZE, "but only so much of it in one step");
    line_close(near), line_close(far), socket_close(listening);
}

// A guest was put out the moment he came in: he was heard a millisecond after the clock was read, and "now minus then" went below nothing.
static void time_that_has_passed(void) {
    uint64_t now = network_milliseconds();
    check(!network_is_past(now + 5, 1000), "somebody heard a moment later than now is not silent");
    check(!network_is_past(now, 60000) && network_is_past(now - 60001, 60000), "time that has gone by counts");
}

// File 2 writes a hit in another form: the same bytes are right for one game and refused for the other.
static void the_other_game(void) {
    enum { BODY = 12, UPDATE = 2 + BODY + 4, SIZE_2 = 0x38, ROOM = 20, OWNER = 24, WAY = 36, ADDRESS = 48, LONG = BODY + 4 + SIZE_2 };
    uint8_t record[2 + LONG] = {LONG, 0, 1, 0, 4, LONG, 0, 0, 0, 0, 1};
    record[2 + BODY + 1] = 4 + SIZE_2;
    uint8_t *u = record + UPDATE + 4;
    record[UPDATE] = 5, record[UPDATE + 1] = SIZE_2;
    u[ROOM] = 3, u[OWNER] = 0, u[OWNER + 1] = 2;
    memset(u + ADDRESS, 0xEE, 4);
    check(!record_check(record, sizeof record, 0, 2), "a hit of File 2 is none in File 1");
    the_game_is(FILE_2);
    bool good = record_check(record, sizeof record, 0, 2);
    uint32_t address = u[ADDRESS] | (uint32_t)u[ADDRESS + 1] << 8 | (uint32_t)u[ADDRESS + 2] << 16;
    check(good && address == 0x47BD30 + 2 * 0x1100, "in File 2 it is, and who did it is found by his number");
    u[ROOM] = 128;
    check(good && !record_check(record, sizeof record, 0, 2), "a room there is not, in File 2");
    the_game_is(FILE_1);
}

// A player who has lost another's word goes on saying his own, and nobody says the other again: the relay does, at the third time and not before.
static void a_lost_word(void) {
    RelaySettings settings = {{THIS_COMPUTER, 0}, 2, {"11111111", "22222222"}, NULL};
    Relay *relay = relay_open(&settings);
    Line *one = enter(settings.at, "11111111"), *two = enter(settings.at, "22222222");
    comes_to(relay, 2);
    uint8_t of_one[24] = {24, 0x40, 20, 0, 6, 0, 4, 20, [12] = 6, [14] = 1, [16] = 1, 8}, of_two[24], got[24];
    memcpy(of_two, of_one, sizeof of_two);
    of_two[1] = 0x41, of_two[3] = 0x10, of_two[15] = 1, of_two[18] = 1, of_two[20] = 1;
    line_send(two, of_two, sizeof of_two);
    bool first = hears(one, of_two, sizeof of_two);              // and lets it fall
    for (int i = 0; i < 2; i++) {
        line_send(one, of_one, sizeof of_one);
        first &= hears(two, of_one, sizeof of_one);
    }
    network_rest(20);
    check(first && line_receive(one, got, sizeof got) == 0, "who says his word twice hears nothing again");
    line_send(one, of_one, sizeof of_one);
    check(hears(two, of_one, sizeof of_one) && hears(one, of_two, sizeof of_two), "who says it a third time hears the others' once more");
    relay_close(relay);
    line_close(one), line_close(two);
}

static void codes_and_words(void) {
    char code[ROOM_CODE + 1], spoken[24];
    Address at, back;
    bool same = true;
    int not_noticed = 0;
    for (uint32_t i = 0; i < 2000; i++) {
        at = (Address){0xC0A80000 + i * 2654435, (uint16_t)(FIRST_DOOR + i % DOORS)};
        room_code_write(at, code);
        same &= room_code_read(code, &back) && back.host == at.host && back.port == at.port;
        code[i % ROOM_CODE] = code[i % ROOM_CODE] == '7' ? '8' : '7';
        not_noticed += room_code_read(code, &back) && back.host != at.host;
    }
    check(same, "a room's code gives its address back");
    check(not_noticed < 2000 / 32, "a slip of the finger is noticed, but for one in 64");
    room_code_write((Address){0xC0A80114, FIRST_DOOR}, code);
    snprintf(spoken, sizeof spoken, "%.4s-%.4s", code, code + 4);
    for (char *c = spoken; *c; c++)
        *c = *c >= 'A' && *c <= 'Z' ? (char)(*c + 32) : *c;
    check(room_code_read(spoken, &back) && back.host == 0xC0A80114, "in small letters with a line between them too");
    check(room_code_read("192.168.1.20", &back) && back.port == FIRST_DOOR && room_code_read("192.168.1.20:8700", &back) && back.port == 8700 && !room_code_read("hello", &back),
          "an address does as well, and nonsense does not");
    RoomWord word = {.kind = WORD_ROOM, .room = {.name = "Marlowe's Room", .scenario = THE_HIVE, .difficulty = HARD, .places = 4}}, read;
    for (int i = 0; i < PLAYERS; i++)
        word.room.players[i].survivor = NOBODY;
    word.room.players[2] = (RoomPlayer){"Reyes", JIM, true, true, false, false, false};
    RuleSet custom = rules_normal(), back_again;
    custom.choice[RULE_ENEMY_HEALTH]++, custom.choice[RULE_FRIENDLY_FIRE] = 1, custom.choice[RULE_INFECTION] = 0;
    rules_pack(&custom, word.room.rules);
    uint8_t bytes[ROOM_WORD_MOST];
    int32_t size = room_word_write(&word, bytes);
    check(room_word_size(bytes, size - 1) == 0 && room_word_size(bytes, size) == size && room_word_read(bytes, size, &read) && strcmp(read.room.name, "Marlowe's Room") == 0 &&
              read.room.players[2].here && read.room.players[2].survivor == JIM && !read.room.players[1].here,
          "how a room is comes over whole");
    check(rules_unpack(read.room.rules, &back_again) && memcmp(&custom, &back_again, sizeof custom) == 0, "with the host's rules");
    word.room.rules[RULES_PACKED - 1] = 1;
    check(!rules_are_sound(word.room.rules), "a byte that no rule has yet must be 0");
    word.room.rules[RULES_PACKED - 1] = 0;
    RoomWord start = {.kind = WORD_START, .start = {.door = 8690, .code = "12345678", .me = 1, .players = 2}}, begun;
    uint8_t begins[ROOM_WORD_MOST];
    int32_t begins_size = room_word_write(&start, begins);
    check(room_word_read(begins, begins_size, &begun) && rules_unpack(begun.start.rules, &back_again) && rules_are_normal(&back_again), "a match without them begins as ever");
    memcpy(start.start.rules, word.room.rules, RULES_PACKED);
    room_word_write(&start, begins);
    check(room_word_read(begins, begins_size, &begun) && memcmp(begun.start.rules, word.room.rules, RULES_PACKED) == 0, "a match with them brings them along");
    uint8_t *rules_there = begins + begins_size - PLAYERS - RULES_PACKED;            // the seats come last
    for (int32_t i = 0; i < RULES_PACKED; i++) {
        uint8_t kept = rules_there[i];
        rules_there[i] = 200;
        check(!room_word_read(begins, begins_size, &begun), "a rule there is not does not begin one");
        rules_there[i] = kept;
    }
    begins[begins_size - 1] = PLAYERS;
    check(!room_word_read(begins, begins_size, &begun), "a seat there is not does not begin one");
    bytes[2 + 28] = 9;
    check(!room_word_read(bytes, size, &read), "a scenario there is not");
    bytes[0]++;
    check(room_word_size(bytes, sizeof bytes) == -1, "a message of a wrong length");
}

// Three are in the match and one never says who he plays. What is said for him has to pass the others' own checker.
static void somebody_never_reports(void) {
    RelaySettings settings = {{THIS_COMPUTER, 0}, 3, {"11111111", "22222222", "33333333"}, NULL};
    Relay *relay = relay_open(&settings);
    Line *one = enter(settings.at, "11111111"), *two = enter(settings.at, "22222222"), *three = enter(settings.at, "33333333");
    comes_to(relay, 3);
    uint8_t report[24] = {24, 0x40, 20, 0, 6, 0, 4, 20, [12] = 6, [14] = 1, [16] = 1, 8}, got[48];
    line_send(one, report, sizeof report);
    hears(two, report, sizeof report);
    report[1] = 0x41, report[3] = 0x10, report[15] = 1, report[18] = 1, report[20] = 1;
    line_send(two, report, sizeof report);
    network_skip_time(29000);
    network_rest(20);
    check(relay_counts(relay).here == 3, "for half a minute everybody waits for him");
    network_skip_time(2000);
    check(comes_to(relay, 2) && is_out(three), "then he is left out");
    for (int i = 0; i < 1000 && line_look(two).waiting < (int32_t)sizeof got; i++)
        network_rest(1);
    int32_t count = line_receive(two, got, sizeof got);
    check(count == 48 && got[1] == 0x42 && got[16] == 1 && got[25] == 0x42 && got[40] == 0 && record_check(got + 2, 22, 2, 3) && record_check(got + 26, 22, 2, 3),
          "and his character and that he is ready are said for him");
    relay_close(relay);
    line_close(one), line_close(two), line_close(three);
}

static void gate_of_the_game(void) {
    Address door = {THIS_COMPUTER, 0};
    Socket listening = socket_listen(&door);
    Line *near = line_open(door), *far = accept_line(listening);
    static Gate gate;
    gate_open(&gate, near, 1, 3);
    const uint8_t sent[] = {
        2, 0xF0,                       // sound
        2, 0xF1,                       // from ourselves
        2, 0xF3,                       // from a fourth player, where there are three
        8, 0x32, 1, 99, 0, 0, 0, 0,    // a ping round there is not
        0x28, 1, 0x10, 0x21, 0, 0, 0, 1, 0, 0xFF, 0xFF, 0xFF,    // the server asks whether we are there
        3, 0x92, 1,                    // sound
        7, 0x22, 1,                    // half of one
    };
    static const uint8_t expected[] = {2, 0xF0, 0x28, 1, 0x10, 0x21, 0, 0, 0, 1, 0, 0xFF, 0xFF, 0xFF, 3, 0x92, 1};
    line_send(far, sent, sizeof sent);
    for (uint64_t start = network_milliseconds(); gate_look(&gate).waiting < (int32_t)sizeof expected && network_milliseconds() - start < 2000;)
        ;
    uint8_t got[64];
    check(gate_receive(&gate, got, 10) == 10 && gate_receive(&gate, got + 10, 54) == sizeof expected - 10 && memcmp(got, expected, sizeof expected) == 0,
          "the game gets the sound packets and nothing else");
    check(gate.refused == 3 && gate_look(&gate).state == LINE_OPEN, "three were refused, and the line stays open");
    line_send(far, "\2\3\4\5\0", 5);
    network_rest(50);
    check(gate_look(&gate).waiting == 7 && gate_look(&gate).state == LINE_BROKEN, "a length of 0 ends it; what came before can still be read");
    line_close(near);
    line_close(far);
    socket_close(listening);
}

// ---- What is inside. Each message here is one that the game sent in a match on this computer (tests/match/packets.txt), and then with one thing changed.

typedef struct Kept {
    int sender;
    int32_t size;
    uint8_t bytes[FRAME_MOST];
} Kept;
static Kept kept[4096];
static int kept_count;

static void read_packets(const char *path) {
    FILE *file = fopen(path, "r");
    char line[2 * FRAME_MOST + 16];
    while (file && kept_count < 4096 && fgets(line, sizeof line, file)) {
        Kept *k = &kept[kept_count];
        if (line[0] < '0' || line[0] > '3')
            continue;
        k->sender = line[0] - '0';
        unsigned byte;
        for (k->size = 0; k->size < FRAME_MOST && sscanf(line + 2 + 2 * k->size, "%2x", &byte) == 1; k->size++)
            k->bytes[k->size] = (uint8_t)byte;
        kept_count++;
    }
    if (file)
        fclose(file);
}

// Finds a kept record with a message of this channel whose body begins with `kind`; for a bundle, whose first update has it.
static uint8_t *find_message(uint8_t *record, int32_t *size, int *sender, int channel, int kind) {
    for (int i = 0; i < kept_count; i++) {
        if ((kept[i].bytes[1] & 0xF0) != FRAME_DATA)
            continue;
        *size = kept[i].size - 2;
        *sender = kept[i].sender;
        memcpy(record, kept[i].bytes + 2, (size_t)*size);
        for (int32_t at = 2; at + 16 <= *size; at += (record[at + 3] + 3) / 4 * 4) {
            uint8_t *body = record + at + 12;
            bool bundle = record[at] >= 1 && record[at] <= 4;
            int here = record[at + 11] & 0x80 ? 0 : bundle ? 1 : record[at];
            if (here == channel && (bundle ? body[4] : body[0]) == kind)
                return body;
            if (record[at + 3] < 12)
                break;
        }
    }
    return NULL;
}

static void change(int channel, int kind, int place, int value, bool stays_sound, const char *what) {
    uint8_t record[RECORD_MOST];
    int32_t size;
    int sender;
    uint8_t *body = find_message(record, &size, &sender, channel, kind);
    if (!body) {
        check(false, what);
        return;
    }
    bool sound = record_check(record, size, sender, 2);
    body[place] = (uint8_t)value;
    check(sound && record_check(record, size, sender, 2) == stays_sound, what);
}

static void inside(void) {
    static Inspector inspector;
    inspector.players = 2;
    int refused = 0, changed = 0;
    for (int i = 0; i < kept_count; i++) {
        uint8_t out[PACKED_MOST];
        int32_t made = inspect(&inspector, kept[i].sender, kept[i].bytes, kept[i].size, out);
        refused += made == INSPECTOR_REFUSES;
        changed += made > 0 && (made != kept[i].size || memcmp(out, kept[i].bytes, (size_t)made) != 0);
    }
    printf("  %d packets of a real match: %d refused, %d changed\n", kept_count, refused, changed);
    check(kept_count > 100 && refused == 0, "every packet of a real match is let through");

    enum { NOT_A_NUMBER = 0x7F, BUNDLE = 1, UPDATE = 4, WHAT = 8 };       // where an update begins in a bundle, and where its values do
    change(BUNDLE, 1, UPDATE + 1, 0, false, "an update of length 0");
    change(BUNDLE, 1, UPDATE + 1, 200, false, "an update longer than its bundle");
    change(BUNDLE, 1, 2, 3, false, "a bundle in another player's name");
    change(BUNDLE, 1, WHAT + 32, 200, false, "a room there is not");
    change(BUNDLE, 1, WHAT + 7, NOT_A_NUMBER, false, "a place out of the world");
    change(BUNDLE, 1, WHAT + 24, 255, true, "any number of an item is a row of the game's list");
    change(6, 1, 4, 9, false, "a ninth player");

    // Pieces: a record of 600 bytes, taken apart and put together
    uint8_t record[600], packed[PACKED_MOST];
    RecordParts parts = {0};
    for (unsigned i = 0; i < sizeof record; i++)
        record[i] = (uint8_t)(i * 3);
    bool whole = true;
    for (int32_t size = 3; size <= 600; size++) {
        int32_t made = record_pack(record, size, 2, packed), at = 0;
        RecordState state = RECORD_GOES_ON;
        for (; at < made && state == RECORD_GOES_ON; at += packed[at])
            state = frame_size(packed + at, made - at) == packed[at] && frame_is_sound(packed + at, packed[at], 2) ? record_add(&parts, packed + at, packed[at]) : RECORD_BROKEN;
        whole &= state == RECORD_WHOLE && at == made && parts.count == size && memcmp(parts.bytes, record, (size_t)size) == 0;
    }
    check(whole, "records of 3 to 600 bytes come back whole from their pieces, none of 40 bytes among them");
    uint8_t piece[FRAME_MOST] = {FRAME_MOST, FRAME_PIECE | 2};
    int taken = 0;
    while (taken < 100 && record_add(&parts, piece, sizeof piece) == RECORD_GOES_ON)
        taken++;
    check(taken == 5, "pieces without an end are cut off");
}

// One message by itself, from the second of two players: sound as it is, and no longer when one byte is changed. A place of -1 changes nothing.
static bool message_is_sound(int channel, int marks, int to, const uint8_t *body, int size, int place, int value) {
    uint8_t record[RECORD_MOST] = {0};
    int length = 12 + size, whole = (length + 3) / 4 * 4;
    record[0] = (uint8_t)whole;
    record[1] = (uint8_t)(0x10 | whole >> 8);
    uint8_t *message = record + 2;
    message[0] = (uint8_t)channel;
    message[2] = 4;
    message[3] = (uint8_t)length;
    message[8] = (uint8_t)to;
    message[11] = (uint8_t)(marks | 1);
    memcpy(message + 12, body, (size_t)size);
    if (place >= 0)
        message[12 + place] = (uint8_t)value;
    return record_check(record, 2 + whole, 1, 2);
}

static void one_byte(int channel, const uint8_t *body, int size, int place, int value, const char *what) {
    check(message_is_sound(channel, 0, channel, body, size, -1, 0) && !message_is_sound(channel, 0, channel, body, size, place, value), what);
}

static void tables(void) {
    enum { TO_ALL = 0x80 };
    one_byte(5, (uint8_t[]){9, 8, 1, 0, 0xFF, 0, 0, 0}, 8, 5, 1, "an item past the end of the list");
    one_byte(5, (uint8_t[]){0, 8, 1, 0, 0xFF, 1, 0, 0}, 8, 5, 2, "a flag past the end of its list");
    one_byte(5, (uint8_t[]){9, 8, 1, 0, 0, 0, 0, 0}, 8, 1, 9, "a message that says it is longer than it is");
    one_byte(8, (uint8_t[]){9, 6, 1, 3, 0, 0}, 6, 0, 10, "an enemy's message of another kind's length");
    one_byte(8, (uint8_t[]){9, 6, 1, 3, 0, 0}, 6, 0, 200, "an enemy's message of a kind there is not");
    one_byte(2, (uint8_t[]){0, 12, 1, 0, 9, 8, 0, 0, 31, 0, 0, 0}, 12, 8, 32, "a thing to push past the end of the list");
    one_byte(2, (uint8_t[]){0, 12, 1, 0, 9, 8, 0, 0, 31, 0, 0, 0}, 12, 4, 13, "an update of a kind there is not");

    // Whom an enemy goes for, and who is spoken to
    uint8_t enemy[40] = {0x29, sizeof enemy, 1, 3, [37] = 3};
    one_byte(8, enemy, sizeof enemy, 37, 10, "an enemy that goes for the eleventh of ten");
    check(message_is_sound(8, 0, 8, enemy, sizeof enemy, 37, 0x89), "the last of the computer characters");
    uint8_t thanatos[40] = {0x40, sizeof thanatos, 1, 3, [30] = 3};
    one_byte(8, thanatos, sizeof thanatos, 30, 4, "an enemy that goes for a fifth player");
    uint8_t moves[14] = {0x33, sizeof moves, 1, 3, 127};
    one_byte(8, moves, sizeof moves, 4, 128, "an enemy that goes into a room there is not");
    uint8_t talk[4 + 0x14] = {0, sizeof talk, 1, 0, 11, 0x14, 0, 0, 5, 0, 0, 0, 3, 0, 0xFF, 0xFF};
    one_byte(2, talk, sizeof talk, 12, 4, "a fifth player is spoken to");
    one_byte(2, talk, sizeof talk, 10, 1, "a line of speech far outside of the file");
    talk[12] = talk[13] = 0xFF;
    check(message_is_sound(2, 0, 2, talk, sizeof talk, -1, 0), "somebody speaks to nobody");

    uint8_t place[4 + 0x18] = {0, sizeof place, 1, 0, 2, 0x18};
    one_byte(2, place, sizeof place, 4 + 4 + 3, 0x7F, "a place far away");
    memcpy(place + 8, (uint8_t[]){0, 0, 0xC0, 0x7F}, 4);
    check(!message_is_sound(2, 0, 2, place, sizeof place, -1, 0), "a place that is not a number");
    uint8_t cut[4 + 0x10] = {0, sizeof cut, 1, 0, 2, 0x18};
    check(!message_is_sound(2, 0, 2, cut, sizeof cut, -1, 0), "an update that goes on after the end of its message");

    // The host's news of who is in which room: 5 bytes a room
    uint8_t rooms[6 + 5 * 9] = {4, 6 + 5 * 8, 1, 4, 2, 0};
    for (int i = 0; i < 9; i++)
        memcpy(rooms + 6 + 5 * i, (uint8_t[]){(uint8_t)i, 1, 0, 0xFF, 0xFF}, 5);
    check(message_is_sound(7, TO_ALL, 2, rooms, 6 + 5 * 8, -1, 0) && !message_is_sound(7, TO_ALL, 2, rooms, 6 + 5 * 8, 6, 128), "news of a room there is not");
    check(!message_is_sound(7, TO_ALL, 2, rooms, 6 + 5 * 8, 7, 4), "news of a player there is not");
    rooms[1] = sizeof rooms;
    check(!message_is_sound(7, TO_ALL, 2, rooms, sizeof rooms, -1, 0), "news of nine rooms at once");
}

// The American way puts as many messages into one record as fit in 876 bytes, where the Japanese one sends each by itself. The same real messages, packed so.
static void packed_the_american_way(void) {
    enum { AMERICAN_MOST = 876 };
    int records = 0, refused = 0, messages = 0;
    for (int sender = 0; sender < 2; sender++) {
        uint8_t record[RECORD_MOST];
        int32_t size = 2;
        bool in_pieces = false;                                     // the end of a record in pieces looks like a whole one
        for (int i = 0; i <= kept_count; i++) {
            bool last = i == kept_count;
            if (!last && kept[i].sender != sender)
                continue;
            int kind = last ? 0 : kept[i].bytes[1] & 0xF0;
            bool of_pieces = in_pieces;
            in_pieces = kind == FRAME_PIECE || kind == FRAME_PIECE_PADDED || (in_pieces && kind != FRAME_DATA && kind != FRAME_DATA_PADDED);
            if (!last && (kind != FRAME_DATA || of_pieces))
                continue;
            int32_t more = last ? 0 : kept[i].size - 4;             // a packet's own 2 bytes and the record's
            if (size > 2 && (last || size + more > AMERICAN_MOST)) {
                record[0] = (uint8_t)(size - 2);
                record[1] = (uint8_t)(sender << 4 | (size - 2) >> 8);
                records++;
                refused += !record_check(record, size, sender, 2);
                size = 2;
            }
            if (last)
                break;
            memcpy(record + size, kept[i].bytes + 4, (size_t)more);
            size += more;
            messages++;
        }
    }
    printf("  the same packed the American way: %d records of %d packets, %d refused\n", records, messages, refused);
    check(records > 10 && refused == 0, "nor is any refused when they are packed the American way");
}

// A shot has thrown somebody back. The message as it leaves an American disc: the address at the end is one of its own memory.
static void the_shooter(void) {
    enum { SIZE = 2 + 12 + 4 + 0x34, UPDATE = 2 + 12 + 4, OWNER = UPDATE + 4 + 22, ADDRESS = UPDATE + 4 + 44 };
    uint8_t record[SIZE] = {[0] = SIZE - 2, [1] = 0x10, [2] = 2, [4] = 4, [5] = SIZE - 2, [10] = 2, [13] = 1, [14] = 0, [15] = 4 + 0x34, [16] = 1,
                            [UPDATE] = 5, [UPDATE + 1] = 0x34, [UPDATE + 4 + 14] = 1, [UPDATE + 4 + 20] = 9,
                            [ADDRESS] = 0x30, 0x5C, 0x4A, 0};
    check(record_check(record, SIZE, 1, 2) && memcmp(record + ADDRESS, (uint8_t[]){0xD0, 0x6D, 0x47, 0}, 4) == 0,
          "shot by the first player: his address here, not the American one");
    record[OWNER + 1] = 1;
    check(record_check(record, SIZE, 1, 2) && memcmp(record + ADDRESS, (uint8_t[]){0xB0, 0x7E, 0x47, 0}, 4) == 0, "shot by the second: 10E0 bytes further on");
    record[OWNER] = 2;
    memset(record + ADDRESS, 0xFF, 4);
    check(record_check(record, SIZE, 1, 2) && memcmp(record + ADDRESS, (uint8_t[4]){0}, 4) == 0, "shot by neither: nobody, whatever was sent");
    record[UPDATE + 4 + 20] = 0, record[UPDATE + 4 + 21] = 77;
    check(!record_check(record, SIZE, 1, 2), "hit by a player there is not");
    record[UPDATE + 4 + 20] = 9;
    record[OWNER] = 0, record[OWNER + 1] = 77;
    check(record_check(record, SIZE, 1, 2) && memcmp(record + ADDRESS, (uint8_t[4]){0}, 4) == 0, "shot by a player there is not: nobody");
    record[1] = 0x20;
    check(!record_check(record, SIZE, 1, 2), "a record in another player's name");
}

static void joining(void) {
    MatchSettings match;
    check(!match_read("127.0.0.1:5,12345678,0,2,3,1,1,0", &match) && !match_read("127.0.0.1:5,12345678,0,2,1,1,4,0", &match) &&
              !match_read("127.0.0.1:5,12345678,0,2,1,1,1,8", &match),
          "a scenario, a level and a character that the game does not have");
    check(!match_read("127.0.0.1:5,1234567,0,2,1,1,1,0", &match) && !match_read("127.0.0.1:5,12345678,2,2,1,1,1,0", &match) &&
          !match_read("127.0.0.1:5,12345678,0,2,1,1,1", &match) && match_read("127.0.0.1:5,12345678,1,2,1,1,1,3", &match) && match.character == 3,
          "what to join is read from its line of text");
    RelaySettings settings = {{THIS_COMPUTER, 0}, 2, {"12345678", "87654321"}, NULL};
    Relay *relay = relay_open(&settings);
    match.at = settings.at;
    check(match_look() == MATCH_NONE && !match_gate() && !match_begin_prepared(), "without settings there is no match");
    match_prepare(&match);
    check(match_begin_prepared() && match_look() != MATCH_FAILED, "with them it begins");
    for (uint64_t start = network_milliseconds(); match_look() == MATCH_JOINING && network_milliseconds() - start < 2000;)
        ;
    check(match_look() == MATCH_READY && match_gate() && comes_to(relay, 1), "the player is in");
    match_end();
    check(comes_to(relay, 0) && match_look() == MATCH_NONE, "and out again");
    relay_close(relay);
    match_begin(&match);
    for (uint64_t start = network_milliseconds(); match_look() == MATCH_JOINING && network_milliseconds() - start < 2000;)
        ;
    check(match_look() == MATCH_FAILED && strcmp(match_failure(), "nobody answered") == 0, "where nobody is, joining fails");
    match_end();
    Address door = {THIS_COMPUTER, 0};
    Socket listening = socket_listen(&door);
    match.at = door;
    match_begin(&match);
    line_close(accept_line(listening));
    for (uint64_t start = network_milliseconds(); match_look() == MATCH_JOINING && network_milliseconds() - start < 2000;)
        ;
    check(match_look() == MATCH_FAILED && strcmp(match_failure(), "it was hung up on us") == 0, "where somebody hangs up without a word, it fails too");
    match_end();
    socket_close(listening);
}

// ---- A DNS number -----------------------------------------------------------------------------------------------------------------------------------------------

// An answer in the making: the question comes back, then what is added.
typedef struct Reply { uint8_t bytes[QUESTION_ROOM]; int32_t size; } Reply;
static const char A_NAME[] = "www.a.jp";

static void add(Reply *r, const void *bytes, size_t size) {
    memcpy(r->bytes + r->size, bytes, size);
    r->size += (int32_t)size;
}
static Reply reply_to(uint8_t records) {
    Reply r;
    r.size = name_question_write(r.bytes, 0x1234, A_NAME);
    r.bytes[2] = 0x81, r.bytes[3] = 0x80, r.bytes[7] = records;
    return r;
}
static NameAnswer read_reply(const Reply *r, uint32_t *host) {
    // Exactly as large as it is, so that a look behind its end is caught
    uint8_t *exact = malloc((size_t)r->size + 1);
    memcpy(exact, r->bytes, (size_t)r->size);
    NameAnswer answer = name_answer_read(exact, r->size, 0x1234, A_NAME, host);
    free(exact);
    return answer;
}
static const uint8_t ITS_ADDRESS[] = {0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4, 127, 0, 0, 9};
static const uint8_t OTHER_NAME[] = {0xC0, 12, 0, 5, 0, 1, 0, 0, 0, 60, 0, 4, 1, 'b', 0xC0, 18};          // b.jp, whose end stands in the question
static const uint8_t ITS_ADDRESS_TOO[] = {1, 'B', 2, 'j', 'p', 0, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4, 127, 0, 0, 8};

static void where_a_name_is(void) {
    uint8_t question[QUESTION_ROOM];
    uint32_t host = 0;
    static const uint8_t right[] = {0x12, 0x34, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 3, 'w', 'w', 'w', 1, 'a', 2, 'j', 'p', 0, 0, 1, 0, 1};
    check(name_question_write(question, 0x1234, A_NAME) == sizeof right && memcmp(question, right, sizeof right) == 0, "the question for a name has the usual form");
    check(!name_question_write(question, 1, "") && !name_question_write(question, 1, "a..b") && !name_question_write(question, 1, "a b") && !name_question_write(question, 1, ".a"),
          "what is no name is not asked for");
    Reply plain = reply_to(1), other = reply_to(2);
    add(&plain, ITS_ADDRESS, sizeof ITS_ADDRESS);
    check(read_reply(&plain, &host) == NAME_FOUND && host == 0x7F000009, "the address is read from the answer");
    add(&other, OTHER_NAME, sizeof OTHER_NAME);
    add(&other, ITS_ADDRESS_TOO, sizeof ITS_ADDRESS_TOO);
    check(read_reply(&other, &host) == NAME_FOUND && host == 0x7F000008, "also when it is told by way of another name");
    Reply no = reply_to(0);
    check(read_reply(&no, &host) == NAME_UNKNOWN, "an answer without an address");
    no.bytes[3] = 0x83;
    check(read_reply(&no, &host) == NAME_UNKNOWN, "and one that says there is no such name");

    Reply r = plain;
    r.bytes[1]++;
    bool all = read_reply(&r, &host) == NAME_NOT_OURS;
    r = plain, r.bytes[2] = 1;
    all &= read_reply(&r, &host) == NAME_NOT_OURS;
    r = plain, r.bytes[17] = 'z';
    all &= read_reply(&r, &host) == NAME_NOT_OURS;
    check(all, "an answer with another number, a question, and the answer to another question do not count");
    all = true;
    for (int32_t size = 0; size < other.size; size++) {
        r = other, r.size = size;
        all &= read_reply(&r, &host) == NAME_NOT_OURS;
    }
    check(all, "an answer that is cut off anywhere is not read behind its end");
    r = plain;
    r.bytes[27] = 26;                        // the record's name stands where it stands itself
    all = read_reply(&r, &host) == NAME_NOT_OURS;
    r = other;
    r.bytes[r.size - (int32_t)sizeof ITS_ADDRESS_TOO - 1] = 38;        // the other name's end is that name again
    all &= read_reply(&r, &host) == NAME_NOT_OURS;
    check(all, "a name that leads to itself ends");
    r = reply_to(1);
    add(&r, OTHER_NAME, sizeof OTHER_NAME - 4);
    r.bytes[r.size - 1] = 2;
    add(&r, (const uint8_t[]){0xC0, 12}, 2);
    check(read_reply(&r, &host) == NAME_UNKNOWN, "and so does one that is another name for itself");
}

static void what_a_player_writes(void) {
    check(server_place_can_be("127.0.0.1") && server_place_can_be("127.0.0.1:443") && server_place_can_be("play.example") && server_place_can_be("play.example:8443") && server_place_can_be("localhost"),
          "a number, an address and a name can be a server's");
    check(!server_place_can_be("") && !server_place_can_be("192.0.2") && !server_place_can_be("192.0.2.400") && !server_place_can_be("192.0.2.1.5") && !server_place_can_be("192.0.2.1:") && !server_place_can_be("192.0.2.1:0") &&
              !server_place_can_be("192.0.2.1:99999") && !server_place_can_be("a=b") && !server_place_can_be("a;b") && !server_place_can_be("http://a") && !server_place_can_be("0.0.0.0") &&
              !server_place_can_be("a.example.of.a.name.that.is.much.longer.than.there.is.room.for.it"),
          "anything else cannot");
}

static bool place_ends(PlaceState how) {
    for (uint64_t start = network_milliseconds(); server_place_step() == PLACE_ASKING && network_milliseconds() - start < 3000;)
        network_rest(1);
    return server_place_state() == how;
}

static void a_dns_number(void) {
    enum { OF_THE_SERVER = 4430 };
    Address door = {THIS_COMPUTER, 0}, elsewhere = {THIS_COMPUTER, 0}, from[3];
    Socket dns = socket_open_post(&door), stranger = socket_open_post(&elsewhere);
    uint8_t asked[3][QUESTION_ROOM];
    int32_t size = 0;
    server_place_doors_here(door.port, OF_THE_SERVER);
    server_place_find("127.0.0.1", A_NAME, 443);
    for (int i = 0; i < 1000 && (size = socket_take_post(dns, &from[0], asked[0], QUESTION_ROOM)) == SOCKET_NOTHING; i++)
        network_rest(1);
    Reply r = {.size = 0};
    if (size > 0)
        add(&r, asked[0], (size_t)size);
    r.bytes[2] = 0x81, r.bytes[3] = 0x80, r.bytes[7] = 1;
    add(&r, ITS_ADDRESS, sizeof ITS_ADDRESS);
    socket_post(stranger, from[0], r.bytes, r.size);
    network_rest(20);
    check(size > 0 && server_place_step() == PLACE_ASKING, "a stranger's answer is not listened to");
    socket_post(dns, from[0], r.bytes, r.size);
    check(place_ends(PLACE_FOUND) && server_place_found().host == 0x7F000009 && server_place_found().port == OF_THE_SERVER, "the server is where the DNS says");

    server_place_find("127.0.0.1", A_NAME, 443);
    for (int i = 1; i < 3; i++) {
        network_skip_time(1100);
        server_place_step();
    }
    bool three = true;
    network_rest(50);
    for (int i = 0; i < 3; i++)
        three &= socket_take_post(dns, &from[i], asked[i], QUESTION_ROOM) > 0;
    check(three && from[0].port != from[1].port && from[1].port != from[2].port && from[0].port != from[2].port, "it is asked three times, each from a door of its own");
    check(server_place_step() == PLACE_ASKING, "and gets time to answer");
    network_skip_time(2500);
    check(server_place_step() == PLACE_FOUND && server_place_found().host == THIS_COMPUTER && server_place_found().port == OF_THE_SERVER, "when it says nothing, the number is the server itself");

    server_place_find("127.0.0.1:8443", A_NAME, 443);
    check(server_place_step() == PLACE_FOUND && server_place_found().port == 8443 && socket_take_post(dns, &from[0], asked[0], QUESTION_ROOM) == SOCKET_NOTHING, "with a door it is the server, and nobody is asked");
    server_place_find("localhost:8443", A_NAME, 443);
    check(place_ends(PLACE_FOUND) && server_place_found().host == THIS_COMPUTER && server_place_found().port == 8443, "a name in place of the number");
    server_place_find("play.example", A_NAME, 443);
    check(place_ends(PLACE_NO), "a name outside is not looked up as long as nobody allowed it");
    server_place_forget();
    server_place_doors_here(0, 0);
    socket_close(dns);
    socket_close(stranger);
}

// ---- A router, and an open door ------------------------------------------------------------------------------------------------------------------------------------

static void what_a_router_says(void) {
    uint8_t door[PMP_ASK_DOOR];
    static const uint8_t asked[] = {0, 2, 0, 0, 0x21, 0xF2, 0x21, 0xF3, 0, 0, 0x0E, 0x10}, address[] = {0, 128, 0, 0, 0, 0, 0, 1, 203, 0, 113, 5},
                         given[] = {0, 130, 0, 0, 0, 0, 0, 1, 0x21, 0xF2, 0x21, 0xF3, 0, 0, 0x0E, 0x10}, refused[] = {0, 130, 0, 2, 0, 0, 0, 1, 0x21, 0xF2, 0, 0, 0, 0, 0, 0};
    uint32_t host = 0;
    uint16_t outside = 0;
    pmp_write_door(door, 8690, 8691, 3600);
    check(memcmp(door, asked, sizeof asked) == 0 && pmp_read_address(address, sizeof address, &host) && host == 0xCB007105 && pmp_read_door(given, sizeof given, 8690, &outside) && outside == 8691,
          "a router is asked for a door in few bytes, and its answers are read");
    check(!pmp_read_door(refused, sizeof refused, 8690, &outside) && !pmp_read_door(given, sizeof given - 1, 8690, &outside) && !pmp_read_door(given, sizeof given, 8692, &outside) &&
              !pmp_read_address(address, 0, &host),
          "a refusal, a piece, and the answer about another door do not count");
    Address router = {0xC0A80101, 1900};
    UpnpPlace page, control;
    check(upnp_read_call("HTTP/1.1 200 OK\r\nST: x\r\nLocation: http://192.168.1.1:5000/root.xml\r\n\r\n", router, &page) && page.at.host == router.host && page.at.port == 5000 &&
              strcmp(page.path, "/root.xml") == 0,
          "a router's page is where it says");
    check(!upnp_read_call("HTTP/1.1 200 OK\r\nLocation: http://192.168.1.7:5000/root.xml\r\n\r\n", router, &page) && !upnp_read_call("HTTP/1.1 200 OK\r\n\r\n", router, &page),
          "but not on another computer");
    page = (UpnpPlace){{router.host, 5000}, "/root.xml", ""};
    static const char SERVICES[] = "HTTP/1.1 200 OK\r\n\r\n<root><service><serviceType>urn:schemas-upnp-org:service:Layer3Forwarding:1</serviceType><controlURL>/no</controlURL></service>"
                                   "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType><controlURL>ctl/IPConn</controlURL></service></root>";
    check(upnp_read_page(SERVICES, &page, &control) && strcmp(control.path, "/ctl/IPConn") == 0 && control.at.port == 5000 && strstr(control.kind, "WANIPConnection:1"),
          "the part of it that opens doors is found");
    char question[2048];
    check(upnp_write_question(question, sizeof question, &control, "GetExternalIPAddress", "") > 0 && strstr(question, "POST /ctl/IPConn HTTP/1.0\r\n") &&
              upnp_write_question(question, 100, &control, "GetExternalIPAddress", "") == 0,
          "and asked, when there is room for the question");
    check(upnp_read_address("<NewExternalIPAddress>203.0.113.5</NewExternalIPAddress>", &host) && host == 0xCB007105 && !upnp_read_address("<NewExternalIPAddress></NewExternalIPAddress>", &host) &&
              !upnp_read_address("<NewExternalIPAddress>203.0.113.5", &host),
          "the home's address is read from its answer");
    check(upnp_fault("HTTP/1.1 200 OK\r\n\r\n") == 0 && upnp_fault("HTTP/1.1 500 no\r\n\r\n<errorCode>718</errorCode>") == 718 && upnp_fault("HTTP/1.1 404 no\r\n\r\n") == -1 && upnp_fault("") == -1,
          "and so is why it does not");
    check(host_is_public(0xCB007105) && !host_is_public(0x0A000001) && !host_is_public(0xC0A80101) && !host_is_public(0x64400001) && !host_is_public(THIS_COMPUTER) && !host_is_public(0),
          "an address behind which nobody can be reached is known");
}

static int32_t room_steps_until_ended(Line **lines, int32_t count) {
    int32_t ended = 0;
    for (int i = 0; i < 200; i++) {
        room_step();
        network_rest(1);
    }
    for (int32_t i = 0; i < count; i++)
        ended += line_look(lines[i]).state != LINE_OPEN;
    return ended;
}

static void strangers_at_the_door(void) {
    RoomWishes wishes = {.name = "Marlowe's Room", .password = "abc", .scenario = OUTBREAK, .difficulty = NORMAL, .places = 4};
    check(room_host(&wishes, "Marlowe", KEVIN) && router_state() == ROUTER_NONE, "a room that is not for the internet asks no router");
    Address door = room_address();
    Line *lines[MOST_WRONG];
    for (int i = 0; i < 5; i++)
        lines[i] = line_open(door);
    check(room_steps_until_ended(lines, 5) == 5 - FROM_ONE_ADDRESS, "one address has three places at the door, and no more");
    for (int i = 0; i < 5; i++)
        line_close(lines[i]);
    room_steps_until_ended(NULL, 0);
    RoomWord hello = {.kind = WORD_HELLO, .name = "Reyes", .password = "wrong", .visitor = 7}, answer;
    uint8_t bytes[ROOM_WORD_MOST];
    bool refused = true;
    for (int i = 0; i <= MOST_WRONG; i++) {
        Line *line = line_open(door);
        if (i == MOST_WRONG)
            strcpy(hello.password, "abc");
        int32_t size = room_word_write(&hello, bytes);
        for (int k = 0; k < 50 && line_look(line).state == LINE_OPENING; k++)
            network_rest(1);
        line_send(line, bytes, size);
        room_steps_until_ended(NULL, 0);
        size = line_receive(line, bytes, sizeof bytes);
        refused &= i < MOST_WRONG ? room_word_read(bytes, size, &answer) && answer.kind == WORD_REFUSED && answer.number == WRONG_PASSWORD : size == 0;
        line_close(line);
    }
    check(refused, "who has guessed the password wrong eight times is not listened to, even when he is right");
    network_skip_time(OUT_FOR + 1000);
    Line *line = line_open(door);
    room_steps_until_ended(NULL, 0);
    line_send(line, bytes, room_word_write(&hello, bytes));
    room_steps_until_ended(NULL, 0);
    check(room_now()->players[1].here, "after a minute he is");
    line_close(line);
    room_leave();
    line = line_open(door);
    for (int k = 0; k < 50 && line_look(line).state == LINE_OPENING; k++)
        network_rest(1);
    check(line_look(line).state != LINE_OPEN, "after the room is closed nobody listens there");
    line_close(line);
}

// A guest who is only a line: what he says is heard, and he cannot say too much.
static void voices(void) {
    RoomWishes wishes = {.name = "Marlowe's Room", .scenario = OUTBREAK, .difficulty = NORMAL, .places = 4, .voices = true};
    RoomWord hello = {.kind = WORD_HELLO, .name = "Reyes", .visitor = 8}, voice = {.kind = WORD_VOICE, .number = 3, .voice = {1, 2, 3, 200}};
    uint8_t bytes[ROOM_WORD_MOST], packet[VOICE_PACKET];
    int32_t seat = -1, heard = 0;
    room_host(&wishes, "Marlowe", KEVIN);
    Line *line = line_open(room_address());
    room_steps_until_ended(NULL, 0);
    line_look(line);
    line_send(line, bytes, room_word_write(&hello, bytes));
    room_steps_until_ended(NULL, 0);
    line_send(line, bytes, room_word_write(&voice, bytes));
    room_steps_until_ended(NULL, 0);
    check(room_heard(&seat, packet) && seat == 1 && memcmp(packet, voice.voice, VOICE_PACKET) == 0, "a voice is of him who sits there, whoever he says he is; the wrong step in it is the player's to find");
    for (int i = 0; i < 300; i++)
        line_send(line, bytes, room_word_write(&voice, bytes));
    room_steps_until_ended(NULL, 0);
    while (room_heard(&seat, packet))
        heard++;
    check(heard >= VOICES_AT_ONCE - 1 && heard < 2 * VOICES_AT_ONCE && room_now()->players[1].here, "what is too much of a voice is left out, and he keeps his place");
    room_mute(1);
    network_skip_time(1000);
    line_send(line, bytes, room_word_write(&voice, bytes));
    room_steps_until_ended(NULL, 0);
    check(!room_heard(&seat, packet), "who is muted is not heard");
    line_receive(line, bytes, sizeof bytes);
    for (int i = 0; i < 900; i++) {
        line_send(line, bytes, room_word_write(&voice, bytes));
        room_step();
    }
    room_steps_until_ended(NULL, 0);
    check(!room_now()->players[1].here, "who floods the room is out of it");
    line_close(line);
    room_leave();
    wishes.voices = false;
    room_host(&wishes, "Marlowe", KEVIN);
    line = line_open(room_address());
    room_steps_until_ended(NULL, 0);
    line_look(line);
    line_send(line, bytes, room_word_write(&hello, bytes));
    room_steps_until_ended(NULL, 0);
    line_send(line, bytes, room_word_write(&voice, bytes));
    room_steps_until_ended(NULL, 0);
    check(room_now()->players[1].here && !room_heard(&seat, packet), "in a room without voices there are none");
    line_close(line);
    room_leave();
}

static void fingerprints(void) {
    static const uint8_t abc[32] = {0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
                                    0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};
    // The boxes of a certificate, nearly all empty: number, how signed, by whom, for how long, for whom, and the key
    static const uint8_t whole[] = {0x30, 21, 0x30, 19, 0xA0, 1, 0, 2, 1, 7, 0x30, 0, 0x30, 0, 0x30, 0, 0x30, 0, 0x30, 3, 3, 1, 9};
    uint8_t made[32], of_key[32];
    char letters[PRINT_LETTERS + 1];
    KeyPrint print, back;
    sha256((const uint8_t *)"abc", 3, made);
    check(memcmp(made, abc, 32) == 0, "SHA-256 gives what its description says");
    sha256(whole + sizeof whole - 5, 5, of_key);
    check(certificate_key(whole, sizeof whole, &print) && memcmp(print.bytes, of_key, 32) == 0, "a fingerprint is that of the key alone");
    bool all = true;
    for (int32_t size = 0; size < (int32_t)sizeof whole; size++) {
        uint8_t *exact = malloc((size_t)size + 1);
        memcpy(exact, whole, (size_t)size);
        all &= !certificate_key(exact, size, &back);
        free(exact);
    }
    check(all, "a certificate that is cut off anywhere has none");
    key_print_write(&print, letters);
    check(key_print_read(letters, PRINT_LETTERS, &back) && memcmp(&print, &back, sizeof print) == 0 && !key_print_read(letters, 63, &back) && !key_print_read("xx", 2, &back),
          "it is kept as letters, and read again");
}

static void an_answer_is_no_flood(void) {
    enum { A_DOOR = 8750 };
    Address own = {THIS_COMPUTER, 0}, from;
    Socket asks = socket_open_post(&own);
    Room room = {.name = "Marlowe's Room", .places = 4};
    uint8_t small[6] = {'O', 'O', 'B', 'K', 1, '?'}, question[264] = {'O', 'O', 'B', 'K', 1, '?'}, answer[600];
    finder_answer(&room, A_DOOR, (Address){0});
    socket_post(asks, (Address){THIS_COMPUTER, A_DOOR}, small, sizeof small);
    network_rest(20);
    finder_answer(&room, A_DOOR, (Address){0});
    network_rest(20);
    bool silent = socket_take_post(asks, &from, answer, sizeof answer) == SOCKET_NOTHING;
    socket_post(asks, (Address){THIS_COMPUTER, A_DOOR}, question, sizeof question);
    network_rest(20);
    finder_answer(&room, A_DOOR, (Address){0});
    network_rest(20);
    int32_t size = socket_take_post(asks, &from, answer, sizeof answer);
    check(silent && size > 0 && size <= (int32_t)sizeof question, "a host's answer is never longer than the question for it");
    finder_answer_no_more();
    socket_close(asks);
}

int main(int count, char **arguments) {
    read_packets(count > 1 ? arguments[1] : "tests/match/packets.txt");
    only_this_computer();
    two_ends();
    nobody_answers();
    packets();
    inside();
    packed_the_american_way();
    tables();
    the_shooter();
    middle_of_a_match();
    time_that_has_passed();
    a_lost_word();
    the_other_game();
    codes_and_words();
    somebody_never_reports();
    a_burst();
    gate_of_the_game();
    joining();
    where_a_name_is();
    what_a_player_writes();
    a_dns_number();
    what_a_router_says();
    strangers_at_the_door();
    voices();
    fingerprints();
    an_answer_is_no_flood();
    printf("%d right, %d wrong\n", passed, failed);
    return failed != 0;
}
