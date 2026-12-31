#include "room_words.h"

#include <string.h>

#include "the_game.h"

enum { VERSION = 3, HEAD = 2, A_SEAT = NAME_ROOM + 2, THE_ROOM = sizeof ((Room *)0)->name + 4 + PLAYERS * A_SEAT + RULES_PACKED + 2 };
enum { SEAT_HERE = 1, SEAT_READY = 2, SEAT_HOST = 4 };
static const uint8_t sizes[WORD_START + 1] = {
    [WORD_HELLO] = 1 + NAME_ROOM + PASSWORD_ROOM + 4 + 1, [WORD_READY] = 1, [WORD_SURVIVOR] = 1, [WORD_CHAT] = CHAT_ROOM, [WORD_HERE] = 1, [WORD_VOICE] = 1 + VOICE_PACKET,
    [WORD_WELCOME] = 1, [WORD_REFUSED] = 1, [WORD_ROOM] = THE_ROOM, [WORD_SAID] = 1 + CHAT_ROOM, [WORD_ARE_YOU_THERE] = 1, [WORD_START] = 2 + CODE_DIGITS + 2 + RULES_PACKED + PLAYERS,
};
_Static_assert(HEAD + THE_ROOM <= ROOM_WORD_MOST, "the longest message fits");

int32_t room_players(const Room *room) {
    int32_t here = 0;
    for (int i = 0; i < PLAYERS; i++)
        here += room->players[i].here;
    return here;
}

void copy_plain(char *to, const char *from, int32_t room) {
    int32_t i = 0;
    for (; i < room - 1 && from[i]; i++)
        to[i] = from[i] >= ' ' && from[i] <= '~' ? from[i] : '?';
    memset(to + i, 0, (size_t)(room - i));
}

static uint8_t *write_text(uint8_t *to, const char *text, int32_t room) {
    copy_plain((char *)to, text, room);
    return to + room;
}

static const uint8_t *read_text(const uint8_t *from, char *text, int32_t room) {
    char whole[CHAT_ROOM + 1] = {0};
    memcpy(whole, from, (size_t)room);
    copy_plain(text, whole, room);
    return from + room;
}

static void write_room(uint8_t *to, const Room *room) {
    to = write_text(to, room->name, sizeof room->name);
    *to++ = (uint8_t)room->scenario;
    *to++ = (uint8_t)room->difficulty;
    *to++ = (uint8_t)room->places;
    *to++ = room->locked;
    for (int i = 0; i < PLAYERS; i++) {
        const RoomPlayer *p = &room->players[i];
        to = write_text(to, p->name, NAME_ROOM);
        *to++ = (uint8_t)p->survivor;
        *to++ = (uint8_t)((p->here ? SEAT_HERE : 0) | (p->ready ? SEAT_READY : 0) | (p->is_host ? SEAT_HOST : 0));
    }
    memcpy(to, room->rules, RULES_PACKED);
    to += RULES_PACKED;
    *to++ = (uint8_t)(room->game ? room->game : the_game());
    *to = room->voices;
}

static bool read_room(const uint8_t *from, Room *room) {
    memset(room, 0, sizeof *room);
    from = read_text(from, room->name, sizeof room->name);
    room->scenario = (int8_t)*from++;
    room->difficulty = (int8_t)*from++;
    room->places = (int8_t)*from++;
    room->locked = *from++ != 0;
    if (room->scenario < 0 || room->difficulty < 0 || room->difficulty >= DIFFICULTIES || room->places < 2 || room->places > PLAYERS)
        return false;
    for (int i = 0; i < PLAYERS; i++) {
        RoomPlayer *p = &room->players[i];
        from = read_text(from, p->name, NAME_ROOM);
        p->survivor = (int8_t)*from++;
        uint8_t marks = *from++;
        p->here = marks & SEAT_HERE;
        p->ready = marks & SEAT_READY;
        p->is_host = marks & SEAT_HOST;
        if (p->survivor < NOBODY || p->survivor >= SURVIVORS)
            return false;
    }
    if (!rules_are_sound(from))
        return false;
    memcpy(room->rules, from, RULES_PACKED);
    from += RULES_PACKED;
    room->game = (int8_t)*from++;
    room->voices = *from != 0;
    return (room->game == FILE_1 && room->scenario < SCENARIOS_OF_FILE_1) || (room->game == FILE_2 && room->scenario < SCENARIOS_OF_FILE_2);
}

int32_t room_word_write(const RoomWord *w, uint8_t *to) {
    int32_t size = HEAD + sizes[w->kind];
    uint8_t *p = to + HEAD;
    memset(to, 0, (size_t)size);
    to[0] = (uint8_t)size;
    to[1] = (uint8_t)w->kind;
    switch (w->kind) {
    case WORD_HELLO:
        *p++ = VERSION;
        p = write_text(write_text(p, w->name, NAME_ROOM), w->password, PASSWORD_ROOM);
        memcpy(p, &w->visitor, sizeof w->visitor);
        p[sizeof w->visitor] = (uint8_t)the_game();
        break;
    case WORD_CHAT:
        write_text(p, w->text, CHAT_ROOM);
        break;
    case WORD_SAID:
        *p++ = (uint8_t)w->number;
        write_text(p, w->text, CHAT_ROOM);
        break;
    case WORD_VOICE:
        *p++ = (uint8_t)w->number;
        memcpy(p, w->voice, VOICE_PACKET);
        break;
    case WORD_ROOM:
        write_room(p, &w->room);
        break;
    case WORD_START:
        *p++ = (uint8_t)(w->start.door >> 8);
        *p++ = (uint8_t)w->start.door;
        memcpy(p, w->start.code, CODE_DIGITS);
        p[CODE_DIGITS] = (uint8_t)w->start.me;
        p[CODE_DIGITS + 1] = (uint8_t)w->start.players;
        memcpy(p + CODE_DIGITS + 2, w->start.rules, RULES_PACKED);
        memcpy(p + CODE_DIGITS + 2 + RULES_PACKED, w->start.seats, PLAYERS);
        break;
    default:
        *p = (uint8_t)w->number;
    }
    return size;
}

int32_t room_word_size(const uint8_t *bytes, int32_t count) {
    if (count < HEAD)
        return 0;
    if (bytes[1] > WORD_START || !sizes[bytes[1]] || bytes[0] != HEAD + sizes[bytes[1]])
        return -1;
    return count >= bytes[0] ? bytes[0] : 0;
}

bool room_word_read(const uint8_t *bytes, int32_t size, RoomWord *w) {
    if (room_word_size(bytes, size) != size || size == 0)
        return false;
    const uint8_t *p = bytes + HEAD;
    memset(w, 0, sizeof *w);
    w->kind = (WordKind)bytes[1];
    w->number = (int8_t)*p;
    switch (w->kind) {
    case WORD_HELLO:                                  // `number` is the version: the host answers another one, so it is not an error
        p = read_text(read_text(p + 1, w->name, NAME_ROOM), w->password, PASSWORD_ROOM);
        memcpy(&w->visitor, p, sizeof w->visitor);
        w->game = p[sizeof w->visitor];
        w->number = bytes[HEAD] == VERSION;
        return true;
    case WORD_READY:
        return w->number == 0 || w->number == 1;
    case WORD_SURVIVOR:
        return w->number >= 0 && w->number < SURVIVORS;
    case WORD_CHAT:
        read_text(p, w->text, CHAT_ROOM);
        return true;
    case WORD_WELCOME:
        return w->number > 0 && w->number < PLAYERS;
    case WORD_REFUSED:
        return w->number > NO_REASON && w->number < REASONS;
    case WORD_SAID:
        read_text(p + 1, w->text, CHAT_ROOM);
        return w->number >= 0 && w->number < PLAYERS;
    case WORD_VOICE:                                  // what is in it is looked at where it is played: a voice that is broken costs nobody his place
        memcpy(w->voice, p + 1, VOICE_PACKET);
        return w->number >= 0 && w->number < PLAYERS;
    case WORD_ROOM:
        return read_room(p, &w->room);
    case WORD_START:
        w->start.door = (uint16_t)(p[0] << 8 | p[1]);
        memcpy(w->start.code, p + 2, CODE_DIGITS);
        w->start.me = p[2 + CODE_DIGITS];
        w->start.players = p[3 + CODE_DIGITS];
        memcpy(w->start.rules, p + 4 + CODE_DIGITS, RULES_PACKED);
        for (int i = 0; i < CODE_DIGITS; i++)
            if (w->start.code[i] < '0' || w->start.code[i] > '9')
                return false;
        memcpy(w->start.seats, p + 4 + CODE_DIGITS + RULES_PACKED, PLAYERS);
        for (int i = 0; i < PLAYERS; i++)
            if (w->start.seats[i] >= PLAYERS)
                return false;
        return rules_are_sound(w->start.rules) && w->start.door && w->start.players >= 2 && w->start.players <= PLAYERS && w->start.me > 0 && w->start.me < w->start.players;
    case WORD_HERE:
    case WORD_ARE_YOU_THERE:
        return true;
    }
    return false;
}
