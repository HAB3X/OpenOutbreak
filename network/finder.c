#include "finder.h"

#include <string.h>

#include "room_code.h"
#include "room_words.h"

enum { MOST_ROOMS = 32, ASK_EVERY = 1000, FORGET_AFTER = 3500, ANSWERS_A_SECOND = 40, LOOKS_AT_ONCE = 64 };
static const uint8_t sign[] = {'O', 'O', 'B', 'K', 1, '?'};
// An answer: the same with ! for ?, the door, where the internet sees the room (0: nowhere), and the room. A question is as long as the longest answer, the rest of it empty: so nobody can write somebody
// else's address on a small question and have a host flood him with large answers.
enum { SIGN = sizeof sign, ANSWER_HEAD = SIGN + 2 + 6, QUESTION = ANSWER_HEAD + ROOM_WORD_MOST };

typedef struct Found {
    Room room;
    Address at, outside;
    uint64_t heard;
} Found;
static Found found[MOST_ROOMS];
static int32_t count;
static Socket asking = NO_SOCKET, answering = NO_SOCKET;
static uint64_t asked, second;
static int32_t answers;

void finder_stop(void) {
    socket_close(asking);
    asking = NO_SOCKET;
    count = 0;
}

static int32_t bars_for(uint64_t milliseconds) {
    return milliseconds < 60 ? 4 : milliseconds < 120 ? 3 : milliseconds < 200 ? 2 : 1;
}

static void hear_answer(const uint8_t *bytes, int32_t size, Address from) {
    RoomWord word;
    if (size <= ANSWER_HEAD || memcmp(bytes, sign, SIGN - 1) != 0 || bytes[SIGN - 1] != '!' ||
        !room_word_read(bytes + ANSWER_HEAD, size - ANSWER_HEAD, &word) || word.kind != WORD_ROOM)
        return;
    Address at = {from.host, (uint16_t)(bytes[SIGN] << 8 | bytes[SIGN + 1])};
    int32_t i = 0;
    while (i < count && !(found[i].at.port == at.port && (found[i].at.host == at.host || memcmp(found[i].room.name, word.room.name, sizeof word.room.name) == 0)))
        i++;                                             // a host on this computer answers from two addresses
    if (i == MOST_ROOMS)
        return;
    if (i == count)
        found[count++].at = at;
    word.room.bars = (int8_t)bars_for(network_milliseconds() - asked);
    found[i].room = word.room;
    const uint8_t *o = bytes + SIGN + 2;
    found[i].outside = (Address){(uint32_t)o[0] << 24 | (uint32_t)o[1] << 16 | (uint32_t)o[2] << 8 | o[3], (uint16_t)(o[4] << 8 | o[5])};
    found[i].heard = network_milliseconds();
}

void finder_look(void) {
    uint64_t now = network_milliseconds();
    if (asking == NO_SOCKET) {
        Address any = {network_may_reach(0) ? 0 : THIS_COMPUTER, 0};
        asking = socket_open_post(&any);
        asked = 0;
    }
    if (asking == NO_SOCKET)
        return;
    if (now - asked >= ASK_EVERY) {
        uint8_t question[QUESTION] = {0};
        memcpy(question, sign, SIGN);
        for (int i = 0; i < DOORS; i++) {
            socket_post(asking, (Address){THIS_COMPUTER, (uint16_t)(FIRST_DOOR + i)}, question, QUESTION);
            socket_post(asking, (Address){(uint32_t)EVERYBODY_HERE, (uint16_t)(FIRST_DOOR + i)}, question, QUESTION);
        }
        asked = now;
    }
    uint8_t bytes[ANSWER_HEAD + ROOM_WORD_MOST];
    Address from;
    for (int32_t i = 0, size; i < MOST_ROOMS && (size = socket_take_post(asking, &from, bytes, sizeof bytes)) > 0; i++)
        hear_answer(bytes, size, from);
    for (int32_t i = 0; i < count;)
        if (network_is_past(found[i].heard, FORGET_AFTER))
            memmove(&found[i], &found[i + 1], (size_t)(--count - i) * sizeof found[0]);
        else
            i++;
}

int32_t finder_count(void) { return count; }
const Room *finder_room(int32_t i) { return &found[i].room; }

bool finder_address(const Room *room, Address *at) {
    for (int32_t i = 0; i < count; i++)
        if (&found[i].room == room) {
            *at = found[i].at;
            return true;
        }
    return false;
}

bool finder_at_home(Address outside, Address *at) {
    for (int32_t i = 0; i < count; i++)
        if (found[i].outside.host && found[i].outside.host == outside.host && found[i].outside.port == outside.port) {
            *at = found[i].at;
            return true;
        }
    return false;
}

void finder_answer_no_more(void) {
    socket_close(answering);
    answering = NO_SOCKET;
}

void finder_answer(const Room *room, uint16_t door, Address outside) {
    if (answering == NO_SOCKET) {
        Address at = {network_may_reach(0) ? 0 : THIS_COMPUTER, door};
        answering = socket_open_post(&at);
    }
    if (answering == NO_SOCKET)
        return;
    uint64_t now = network_milliseconds();
    if (now - second >= 1000)
        second = now, answers = 0;
    uint8_t bytes[QUESTION + 1];             // one more, so that a longer one shows
    Address from;
    for (int32_t i = 0, asked_size; i < LOOKS_AT_ONCE && (asked_size = socket_take_post(answering, &from, bytes, sizeof bytes)) != SOCKET_NOTHING; i++) {
        bool of_our_network = network_is_home(from.host) || from.host >> 8 == network_own_host() >> 8;
        if (asked_size != QUESTION || memcmp(bytes, sign, SIGN) != 0 || !of_our_network || answers >= ANSWERS_A_SECOND)
            continue;
        bytes[SIGN - 1] = '!';
        bytes[SIGN] = (uint8_t)(door >> 8);
        bytes[SIGN + 1] = (uint8_t)door;
        const uint8_t place[] = {(uint8_t)(outside.host >> 24), (uint8_t)(outside.host >> 16), (uint8_t)(outside.host >> 8), (uint8_t)outside.host, (uint8_t)(outside.port >> 8), (uint8_t)outside.port};
        memcpy(bytes + SIGN + 2, place, sizeof place);
        int32_t size = room_word_write(&(RoomWord){.kind = WORD_ROOM, .room = *room}, bytes + ANSWER_HEAD);
        socket_post(answering, from, bytes, ANSWER_HEAD + size);
        answers++;
    }
}
