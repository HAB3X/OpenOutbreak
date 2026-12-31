#include "relay.h"

#include "lines.h"
#include "records.h"
#include "strangers.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { AT_THE_DOOR = 8, ANSWER_LIMIT = 10000, REST = 2 };      // knocking at once; milliseconds to say who one is; and between two looks
// A player is left out when his packets are broken again and again: one fault is forgiven each second, and this many at once are too many. The same
// for how much he sends: a match of two on this computer had 608 bytes and 23 packets of one player in its
// fullest second. What three can send at once has room in the fourth one's line, so that a
// flood costs the one who makes it his place and not the one who cannot read so fast.
enum { REPORT_MOST = 128 };                   // the packet in which a player says which character he plays
enum { MOST_FAULTS = 10, BYTES_A_SECOND = 8000, BYTES_AT_ONCE = 8000, PACKETS_A_SECOND = 200, PACKETS_AT_ONCE = 400 };
_Static_assert((MOST_PLAYERS - 1) * (BYTES_AT_ONCE + PACKED_MOST) < LINE_ROOM, "a flood must not fill another player's line");

typedef struct Visitor {
    Line *line;
    uint64_t since;
    uint16_t question;
    uint32_t host;
} Visitor;

typedef struct Player {
    Line *line;
    int faults;
    int32_t sent, packets;   // bytes and packets that count against what he may send
    uint64_t second;         // when these were last lowered
    int reported;            // how often he has told the others which character he plays, and the packet with it
    uint8_t report[REPORT_MOST];
    int32_t report_size;
} Player;

struct Relay {
    RelaySettings settings;
    Socket listening;
    pthread_t thread;
    atomic_bool stop;
    atomic_int here;
    atomic_uint passed_on, refused;
    Visitor door[AT_THE_DOOR];
    Strangers strangers;
    Player players[MOST_PLAYERS];
    Inspector inspector;
    uint16_t questions;
    uint64_t first_report;
    bool all_reported;
    FILE *kept;
};

bool relay_read(const char *text, RelaySettings *settings) {
    RelaySettings r = {0};
    int at = address_read(text, &r.at);
    for (; at && text[at] == ',' && r.players < MOST_PLAYERS; at += 1 + CODE_DIGITS)
        if (sscanf(text + at, ",%8[0-9]", r.codes[r.players]) != 1 || strlen(r.codes[r.players++]) != CODE_DIGITS)
            return false;
    if (!at || text[at] || r.players < 2)
        return false;
    *settings = r;
    return true;
}

static void open_the_door(Relay *relay) {
    for (int k = 0; k < AT_THE_DOOR; k++) {
        Address from;
        Socket s = socket_accept(relay->listening, &from);
        if (s == NO_SOCKET)
            return;
        int of_his = 0;
        Visitor *visitor = NULL;
        for (int i = 0; i < AT_THE_DOOR; i++) {
            of_his += relay->door[i].line && relay->door[i].host == from.host;
            visitor = relay->door[i].line ? visitor : &relay->door[i];
        }
        bool welcome = visitor && of_his < FROM_ONE_ADDRESS && !stranger_is_out(&relay->strangers, from.host);
        if (!welcome)
            socket_close(s);
        Line *line = welcome ? line_take_over(s) : NULL;
        if (!line)
            continue;
        uint8_t question[QUESTION_SIZE];
        *visitor = (Visitor){line, network_milliseconds(), ++relay->questions, from.host};
        write_question(question, visitor->question);
        line_send(line, question, sizeof question);
    }
}

// The player whose code this is, unless somebody sits there already; -1 for nobody.
static int seat_of(const Relay *relay, const char *code) {
    for (int i = 0; i < relay->settings.players; i++)
        if (strcmp(relay->settings.codes[i], code) == 0 && !relay->players[i].line)
            return i;
    return -1;
}

static void hear_the_door(Relay *relay) {
    for (int i = 0; i < AT_THE_DOOR; i++) {
        Visitor *visitor = &relay->door[i];
        if (!visitor->line)
            continue;
        uint8_t answer[ANSWER_SIZE];
        char code[CODE_DIGITS + 1];
        if (line_look(visitor->line).waiting >= ANSWER_SIZE) {
            line_receive(visitor->line, answer, ANSWER_SIZE);
            int seat = read_answer(answer, visitor->question, code) ? seat_of(relay, code) : -1;
            if (seat >= 0) {
                relay->players[seat] = (Player){.line = visitor->line, .second = network_milliseconds()};
                relay->inspector.parts[seat].going_on = false;
            } else {
                stranger_was_wrong(&relay->strangers, visitor->host);
                line_close(visitor->line);
            }
            visitor->line = NULL;
        } else if (line_look(visitor->line).state != LINE_OPEN || network_milliseconds() - visitor->since > ANSWER_LIMIT) {
            line_close(visitor->line);
            visitor->line = NULL;
        }
    }
}

static void leave_out(Player *player) {
    line_close(player->line);
    player->line = NULL;
}

static void pass_on(Relay *relay, int from, const uint8_t *packets, int32_t size) {
    for (int i = 0; i < relay->settings.players; i++)
        if (i != from && relay->players[i].line && !line_send(relay->players[i].line, packets, size))
            leave_out(&relay->players[i]);        // he does not take what is sent to him
    relay->passed_on++;
}

static void keep(FILE *kept, int from, const uint8_t *frame, int32_t size) {
    fprintf(kept, "%d ", from);
    for (int32_t i = 0; i < size; i++)
        fprintf(kept, "%02X", frame[i]);
    fputc('\n', kept);
}

static void forgive(Player *player) {
    uint64_t now = network_milliseconds();
    for (; now - player->second >= 1000; player->second += 1000) {
        player->faults -= player->faults > 0;
        player->sent = player->sent > BYTES_A_SECOND ? player->sent - BYTES_A_SECOND : 0;
        player->packets = player->packets > PACKETS_A_SECOND ? player->packets - PACKETS_A_SECOND : 0;
        if (!player->faults && !player->sent && !player->packets) {
            player->second = now;
            return;
        }
    }
}

// Before a match begins the game waits until each player has said which character he plays, and again that he is ready. Somebody who never does would keep the
// others waiting: after half a minute he is left out, and this is said for him. He then stands there like one whose line broke.
static bool is_report(const uint8_t *packets, int32_t size) {
    enum { RECORD = 4, LENGTH = 3, HEAD = 12, START_CHANNEL = 6, A_CHARACTER = 1 };
    if ((packets[1] & 0xF0) != FRAME_DATA)
        return false;
    for (int32_t at = RECORD; at + HEAD < size && packets[at + LENGTH] >= HEAD; at += (packets[at + LENGTH] + 3) / 4 * 4)
        if (packets[at] == START_CHANNEL && packets[at + HEAD] == A_CHARACTER)
            return true;
    return false;
}

// The game says it until it knows everybody, and then stops. Somebody who empties his list a moment after another's word came has lost it: he goes on asking,
// and nobody says it again. So whoever says it a third time, a second or two later, hears from here what the others have said.
static void hear_report(Relay *relay, int number, const uint8_t *packets, int32_t size) {
    enum { ASKS_AGAIN = 3 };
    Player *player = &relay->players[number];
    player->reported++;
    if (size <= REPORT_MOST) {
        memcpy(player->report, packets, (size_t)size);
        player->report_size = size;
    }
    relay->first_report = relay->first_report ? relay->first_report : network_milliseconds();
    for (int i = 0; i < relay->settings.players && player->reported >= ASKS_AGAIN; i++)
        if (i != number && relay->players[i].report_size)
            line_send(player->line, relay->players[i].report, relay->players[i].report_size);
}

static void speak_for(Relay *relay, int number) {
    enum { SIZE = 24, KINDS = 2 };
    static const uint8_t kinds[KINDS] = {1, 0};
    for (int i = 0; i < KINDS; i++) {
        uint8_t me = (uint8_t)number, packet[SIZE] = {SIZE, FRAME_DATA | me, SIZE - 4, (uint8_t)(me << 4), 6, 0, 4, SIZE - 4, [12] = 6, [14] = 1, [15] = me,
                                                      [16] = kinds[i], 8, me, 0, me};
        pass_on(relay, number, packet, SIZE);
    }
}

static void look_for_silent_ones(Relay *relay) {
    enum { WAIT_FOR = 30000 };
    if (relay->all_reported || !relay->first_report || network_milliseconds() - relay->first_report < WAIT_FOR)
        return;
    relay->all_reported = true;
    for (int i = 0; i < relay->settings.players; i++)
        if (!relay->players[i].reported) {
            leave_out(&relay->players[i]);
            speak_for(relay, i);
        }
}

static void hear_player(Relay *relay, int number) {
    Player *player = &relay->players[number];
    uint8_t frame[FRAME_MOST], sound[PACKED_MOST];
    forgive(player);
    while (player->line) {
        int32_t count = line_peek(player->line, frame, sizeof frame), size = frame_size(frame, count);
        if (size == 0) {
            if (line_look(player->line).state != LINE_OPEN)
                leave_out(player);
            return;
        }
        if (size < 0) {                           // without a length nobody knows where the next packet begins
            relay->refused++;
            leave_out(player);
            return;
        }
        line_receive(player->line, frame, size);
        player->sent += size;
        player->packets++;
        if (relay->kept)
            keep(relay->kept, number, frame, size);
        int32_t made = inspect(&relay->inspector, number, frame, size, sound);
        if (made > 0) {
            if (is_report(sound, made))
                hear_report(relay, number, sound, made);
            pass_on(relay, number, sound, made);
        } else if (made == INSPECTOR_REFUSES) {
            relay->refused++;
            player->faults++;
        }
        if (player->faults >= MOST_FAULTS || player->sent > BYTES_AT_ONCE || player->packets > PACKETS_AT_ONCE)
            leave_out(player);
    }
}

static void *run(void *argument) {
    Relay *relay = argument;
    while (!relay->stop) {
        open_the_door(relay);
        hear_the_door(relay);
        int here = 0;
        for (int i = 0; i < relay->settings.players; i++) {
            hear_player(relay, i);
            here += relay->players[i].line != NULL;
        }
        look_for_silent_ones(relay);
        relay->here = here;
        network_rest(REST);
    }
    for (int i = 0; i < AT_THE_DOOR; i++)
        line_close(relay->door[i].line);
    for (int i = 0; i < MOST_PLAYERS; i++)
        line_close(relay->players[i].line);
    return NULL;
}

Relay *relay_open(RelaySettings *settings) {
    if (settings->players < 2 || settings->players > MOST_PLAYERS)
        return NULL;
    Relay *relay = calloc(1, sizeof *relay);
    if (!relay)
        return NULL;
    relay->listening = socket_listen(&settings->at);
    relay->kept = settings->keep ? fopen(settings->keep, "w") : NULL;
    relay->settings = *settings;
    relay->inspector.players = settings->players;
    if (relay->listening == NO_SOCKET || pthread_create(&relay->thread, NULL, run, relay) != 0) {
        socket_close(relay->listening);
        if (relay->kept)
            fclose(relay->kept);
        free(relay);
        return NULL;
    }
    return relay;
}

void relay_close(Relay *relay) {
    if (!relay)
        return;
    relay->stop = true;
    pthread_join(relay->thread, NULL);
    socket_close(relay->listening);
    if (relay->kept)
        fclose(relay->kept);
    free(relay);
}

RelayCounts relay_counts(Relay *relay) { return (RelayCounts){relay->here, relay->passed_on, relay->refused}; }
