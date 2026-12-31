#include "records.h"

#include <math.h>
#include <string.h>

#include "the_game.h"

enum { RECORD_HEAD = 2, PIECE_MOST = FRAME_MOST - 2, LENGTH_BITS = 0x0FFF };

static int32_t short_at(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static int32_t word_at(const uint8_t *p) { return p[0] | p[1] << 8; }

static float decimal_at(const uint8_t *p) {
    float value;
    memcpy(&value, p, sizeof value);
    return value;
}

RecordState record_add(RecordParts *parts, const uint8_t *frame, int32_t size) {
    int kind = frame[1] & 0xF0;
    bool padded = kind == FRAME_DATA_PADDED || kind == FRAME_PIECE_PADDED, goes_on = kind == FRAME_PIECE || kind == FRAME_PIECE_PADDED;
    const uint8_t *from = frame + 2;
    int32_t count = size - 2 - padded;
    if (parts->going_on) {                       // every piece after the first has a heading of its own: how much is left
        from += RECORD_HEAD;
        count -= RECORD_HEAD;
    } else {
        parts->count = 0;
    }
    if (count <= 0 || parts->count + count > RECORD_MOST) {
        parts->going_on = false;
        return RECORD_BROKEN;
    }
    memcpy(parts->bytes + parts->count, from, (size_t)count);
    parts->count += count;
    parts->going_on = goes_on;
    return goes_on ? RECORD_GOES_ON : RECORD_WHOLE;
}

int32_t record_pack(const uint8_t *record, int32_t size, int sender, uint8_t *to) {
    int32_t made = 0;
    for (int32_t at = 0; at < size;) {
        int32_t left = size - at, head = at ? RECORD_HEAD : 0;
        int32_t part = left + head <= PIECE_MOST ? left : PIECE_MOST - head;
        int kind = part == left ? FRAME_DATA : FRAME_PIECE;
        int32_t length = 2 + head + part;
        bool padded = length == SERVER_FRAME;
        uint8_t *frame = to + made;
        frame[0] = (uint8_t)(length + padded);
        frame[1] = (uint8_t)((padded ? kind + (FRAME_DATA_PADDED - FRAME_DATA) : kind) | sender);
        if (head) {
            frame[2] = (uint8_t)left;
            frame[3] = (uint8_t)(0xF0 | left >> 8);
        }
        memcpy(frame + 2 + head, record + at, (size_t)part);
        frame[length] = 0;                       // the byte too many, when there is one
        made += length + padded;
        at += part;
    }
    return made;
}

// ---- The messages --------------------------------------------------------------------------------------------------------------------------------

enum { MESSAGE_HEAD = 12, SMALLEST_BODY = 4, CHANNELS = 9, TO_EVERYONE = 0x80, URGENCIES = 4 };
enum { ROOMS = 128, FLAGS = 512, CLAIMS = 16, ITEMS = 256, PUSHED_OBJECTS = 32, NPCS = 10, FLAG_KINDS = 6, BITS = 16, TIMERS = 4, NOBODY = 0xFF, A_MARK = 0x80 };

typedef struct Speaker {
    int number, players;
} Speaker;

static bool is_place(const uint8_t *p) {         // three decimals; the largest room is far smaller
    enum { FARTHEST = 1000000 };
    for (int i = 0; i < 3; i++) {
        float value = decimal_at(p + 4 * i);
        if (!isfinite(value) || fabsf(value) > FARTHEST)
            return false;
    }
    return true;
}

static bool is_player(int number) { return number < MOST_PLAYERS; }
static bool is_player_or_nobody(int number) { return number <= MOST_PLAYERS; }      // counted from 1; 0 is nobody

// In File 2 a person's place is two short numbers and only the height is a decimal.
static bool is_height(const uint8_t *p) {
    enum { HIGHEST = 1000000 };
    float value = decimal_at(p);
    return isfinite(value) && fabsf(value) <= HIGHEST;
}

// Where a person's state, place and hit have what is looked at, and where the Japanese edition of each game keeps its people.
typedef struct HitForm { int32_t room, hitter, owner, way, address; uint32_t first_player, player_size; } HitForm;
static const HitForm hit_forms[] = {{14, 20, 22, 32, 44, 0x476DD0, 0x10E0}, {20, 22, 24, 36, 48, 0x47BD30, 0x1100}};

// A player is hit. The last 4 bytes are the address of whoever did it, in the sender's memory. A shot's owner is also named by kind and number.
static bool check_hit(uint8_t *u) {
    enum { HEIGHT = 8, A_PLAYER = 0, AN_NPC = 1 };
    const HitForm *f = &hit_forms[the_game() - FILE_1];
    if (u[f->room] >= ROOMS || !is_place(u + f->way) || (the_game() == FILE_2 && !is_height(u + HEIGHT)))
        return false;
    if ((u[f->hitter] == A_PLAYER && !is_player(u[f->hitter + 1])) || (u[f->hitter] == AN_NPC && u[f->hitter + 1] >= NPCS))
        return false;
    uint32_t address = u[f->owner] == A_PLAYER && is_player(u[f->owner + 1]) ? f->first_player + f->player_size * (uint32_t)u[f->owner + 1] : 0;
    for (int i = 0; i < 4; i++)
        u[f->address + i] = (uint8_t)(address >> 8 * i);
    return true;
}

static bool check_items(const uint8_t *u) {
    enum { PICK_UP = 1, SWAP = 4, USE_ON = 0x30, COMBINE = 0x100 };
    int events = word_at(u), item = u[2], other = u[3], holder = u[4];
    return (!(events & PICK_UP) || is_player_or_nobody(other)) && (!(events & (SWAP | COMBINE)) || is_player_or_nobody(holder)) &&
           (!(events & USE_ON) || is_player(item));
}

// What somebody says, and to whom: a player, a computer character by its model, or nobody.
static bool check_talk(const uint8_t *u) {
    enum { LISTENER = 4, IS_NPC = 6, MOST_LINES = 0x12800 / 4 };      // a line's number is a place in its speaker's part of the speech file
    int listener = short_at(u + LISTENER);
    uint32_t line = (uint32_t)word_at(u) | (uint32_t)word_at(u + 2) << 16;
    return line <= MOST_LINES && listener >= -1 && listener < (short_at(u + IS_NPC) < 0 ? MOST_PLAYERS : 0x100);
}

// One of the updates in a player's bundle: its kind, its size, two bytes, then what `u` holds.
static bool check_update(uint8_t *update, int32_t size) {
    static const uint8_t sizes[][16] = {{[1] = 0x2C, 0x18, 0x20, 8, 0x34, 0x14, 0x0C, 0x0C, 8, 0x10, 0x14, 8, 0, 0x0C, 8},
                                        {[1] = 0x2C, 0x14, 0x20, 8, 0x38, 8, 0x0C, 0x0C, 8, 0x0C, 0x14, 8, 0, 0x0C, 8}};
    enum { STATE = 1, PLACE = 2, HIT = 5, MOVED = 6, ITEM = 7, JOINT = 8, PUSH = 9, TALK = 11, ROOM = 32, HEIGHT_2 = 8, ROOM_2 = 20, AN_NPC = 0x8000 };
    uint8_t *u = update + 4;
    bool file_2 = the_game() == FILE_2;
    if (update[0] >= 16 || sizes[file_2][update[0]] == 0 || size != sizes[file_2][update[0]])
        return false;
    switch (update[0]) {
    case STATE:
        return file_2 ? is_height(u + HEIGHT_2) && u[ROOM_2] < ROOMS : is_place(u + 4) && u[ROOM] < ROOMS;
    case PLACE:
        return file_2 ? is_height(u + HEIGHT_2) : is_place(u);
    case MOVED:
        return file_2 || is_place(u);        // in File 2 this is a shot: which item, and how many
    case HIT:
        return check_hit(u);
    case ITEM:
        return check_items(u);
    case JOINT:
        return (word_at(u + 2) & AN_NPC) || word_at(u + 2) < MOST_PLAYERS;
    case PUSH:
        return u[0] < PUSHED_OBJECTS;
    case TALK:
        return check_talk(u);
    }
    return true;
}

static bool check_bundle(uint8_t *body, int32_t size) {
    for (int32_t at = 4; at < size;) {
        int32_t length = at + 4 <= size ? body[at + 1] : 0;
        if (length < 4 || at + length > size || !check_update(body + at, length))
            return false;
        at += (length + 3) / 4 * 4;
    }
    return true;
}

// Flags, claims, doors and items of the scenario. `kind` stands in another byte when the message was passed on.
static bool check_flags(const uint8_t *body, int32_t size, int kind) {
    const int bits = the_game() == FILE_2 ? 32 : BITS, switches = the_game() == FILE_2 ? 32 : 24;
    static const uint8_t smallest[11] = {7, 8, 8, 10, 12, 4, 6, 7, 0, 8, 10};
    const uint8_t *u = body + 4;
    if (kind > 10 || smallest[kind] == 0 || size < smallest[kind])
        return false;
    switch (kind) {
    case 0:
        return word_at(u) < FLAGS;
    case 1:
        return u[0] < ROOMS && u[1] < bits && u[3] < FLAG_KINDS;
    case 2:
        return u[0] < CLAIMS;
    case 3:
        return u[0] < CLAIMS && (is_player(u[1]) || u[1] == NOBODY);
    case 4:
        for (int i = 0; i < u[0]; i++)
            if (8 + 4 * (i + 1) > size || u[4 + 4 * i] >= ROOMS || u[5 + 4 * i] >= switches)
                return false;
        return true;
    case 7:
        return u[0] < ROOMS && u[1] < bits;
    case 9:
        return word_at(u) < ITEMS;
    case 10:
        return u[1] < TIMERS;
    }
    return true;
}

static bool check_room_lists(const uint8_t *body, int32_t size) {
    if ((size - 6) % 5)
        return false;
    for (int32_t at = 6; at < size; at += 5) {
        if (body[at] >= ROOMS)
            return false;
        for (int i = 1; i < 5; i++)
            if (!is_player(body[at + i]) && body[at + i] != NOBODY)
                return false;
    }
    return true;
}

// Channel 6 has two meanings, before a scenario and in it, and nothing says which: it is sound when both are.
static bool check_start_and_notices(const uint8_t *body, int32_t size) {
    enum { CHARACTER = 1, HOW_MANY = 2, GONE = 4 };
    switch (body[0]) {
    case CHARACTER:
    case GONE:
        return size >= 5 && is_player(body[4]);
    case HOW_MANY:
        return size >= 5 && body[4] <= MOST_PLAYERS;
    }
    return size >= 5;
}

static bool check_answers(const uint8_t *body, int32_t size) {
    enum { ANSWER = 0, TIME = 1, WHERE = 2, FLAG = 3, ROOM = 4 };
    switch (body[0]) {
    case ANSWER:
        return size == 7;
    case TIME:
        return size == 10;
    case WHERE:
        return size == 0x18 && is_place(body + 4) && short_at(body + 0x14) >= 0 && short_at(body + 0x14) < MOST_PLAYERS;
    case FLAG:
        return check_flags(body, size, body[3]);
    case ROOM:
        return size == 8 && is_player(body[5]) && body[6] < ROOMS;
    }
    return false;
}

// Whom an enemy goes for: a player, or with the mark a computer character. Which byte holds it differs by kind.
static bool check_enemy_goal(const uint8_t *body) {
    static const uint8_t place[] = {[0] = 38, 28, [6] = 15, 15, [0x11] = 33, [0x28] = 27, 37, [0x2B] = 27, 37, [0x2E] = 21, 21, [0x37] = 8};
    // These kinds go to the players' table with the number as it is; the others keep its two lowest bits
    static const uint8_t place_of_player[] = {[0x12] = 16, 23, [0x40] = 30, [0x57] = 25, 4};
    // File 2 has one kind more with a goal, and another chase: its last byte says whether it goes for a player or for another enemy
    enum { GOAL_2 = 0x18, GOAL_2_AT = 20, CHASE_2 = 0x40, CHASED_AT = 38, WHAT_AT = 39, AN_ENEMY = 2, ENEMIES = 50 };
    if (the_game() == FILE_2 && body[0] == GOAL_2)
        return (body[GOAL_2_AT] & ~A_MARK) < NPCS;
    if (the_game() == FILE_2 && body[0] == CHASE_2)
        return body[CHASED_AT] < (body[WHAT_AT] == AN_ENEMY ? ENEMIES : MOST_PLAYERS);
    int kind = body[0], at = kind < (int)sizeof place ? place[kind] : 0, player_at = kind < (int)sizeof place_of_player ? place_of_player[kind] : 0;
    return (!at || (body[at] & ~A_MARK) < NPCS) && (!player_at || is_player(body[player_at]));
}

// The rows of File 1's three lists of attacks
enum { ATTACKS_MAIN = 512, ATTACKS_SECOND = 139, ATTACKS_THIRD = 15 };

static bool check_enemy_numbers(const uint8_t *body) {
    enum { HURT = 0x52, KILLED = 0x53, MOVES = 0x23, MOVES_2 = 0x33, MOVES_3 = 0x3A, BROUGHT_BACK = 0x50, MOVED = 0x51 };
    const uint8_t *m = body + 4;
    switch (body[0]) {
    case MOVES:
    case MOVES_2:
    case MOVES_3:
    case BROUGHT_BACK:
    case MOVED:
        return m[0] < ROOMS;
    case HURT:
    case KILLED: {
        if (the_game() == FILE_2)                // it has no reader for these
            return true;
        static const int rows[4] = {ATTACKS_MAIN, ATTACKS_SECOND, ATTACKS_THIRD, ATTACKS_MAIN};
        return m[2] < rows[m[3] >> 3 & 3];
    }
    }
    return true;
}

static bool check_enemy(const uint8_t *body, int32_t size) {
    static const uint8_t sizes[] = {
        40, 30, 30, 32, 8,  42, 42, 32, 6,  6,  26, 42, 42, 42, 30, 42, 42, 34, 18, 24, 6,  42, 42, 42, 22, 30, 42, 42, 8,  24, 12,
        28, 26, 18, 18, 16, 42, 42, 42, 42, 30, 40, 32, 30, 40, 32, 22, 22, 42, 42, 6,  14, 6,  12, 6,  14, 6,  6,  16, 36, 26, 18,
        30, 14, 40, 20, 6,  18, 22, 14, 14, 16, 8,  6,  18, 16, 12, 16, 16, 14, 6,  6,  10, 10, 6,  8,  10, 26, 6,  14, 14, 42,
    };
    if (body[2] & A_MARK)
        return size >= 6;
    return body[0] < sizeof sizes && size == sizes[body[0]] && check_enemy_goal(body) && check_enemy_numbers(body);
}

static bool check_npc(const uint8_t *body, int32_t size) {
    static const uint8_t smallest[9] = {0x14, 0x20, 0x1C, 0x0C, 0x1C, 0x20, 0x24, 0x18, 0x1C};
    enum { ROOM = 6 };
    if (body[0] > 8 || size < smallest[body[0]])
        return false;
    switch (body[0]) {
    case 0:
        return body[ROOM] < ROOMS;
    case 2:
    case 4:
    case 6:
    case 8:
        return body[ROOM] < ROOMS && is_place(body + (body[0] == 6 ? 12 : 8));
    case 1:
    case 5:
        return is_place(body + 8);
    }
    return true;
}

// A request to the host, or his news for everyone, in the marked list.
static bool check_request(const uint8_t *body, int32_t size) {
    enum { LONGEST = 0x20, ITEM = 0, TIME = 1, WHERE = 2, FLAG = 3, ROOM = 4, LISTS = 2 };
    if (body[3] == ROOM && size >= 6 && body[4] == LISTS)
        return size <= 46 && check_room_lists(body, size);
    if (size > LONGEST)
        return false;
    return body[3] == FLAG ? check_flags(body, size, body[0]) : body[3] <= ROOM;
}

static bool check_message(uint8_t *message, int32_t length, Speaker who) {
    static const uint8_t longest[CHANNELS + 1] = {0, 0xB0, 0xB0, 0xB0, 0xB0, 0x30, 0x10, 0x30, 0x50, 0xB0};
    int channel = word_at(message), to = word_at(message + 8), urgency = message[2] & 0x0F, marks = message[11];
    uint8_t *body = message + MESSAGE_HEAD;
    int32_t size = length - MESSAGE_HEAD;
    if (channel < 1 || channel > CHANNELS || to < 1 || to > CHANNELS || urgency < 1 || urgency > URGENCIES || (marks & 0x1F) != who.number)
        return false;
    if (size < SMALLEST_BODY || size > longest[channel] || body[1] != size)
        return false;
    if (marks & TO_EVERYONE)
        return channel == 7 && to == who.number + 1 && check_request(body, size);
    if (channel <= MOST_PLAYERS)
        return channel == who.number + 1 && body[2] == who.number && check_bundle(body, size);
    bool of_a_room = channel == 8 && body[2] & A_MARK;       // a mark in a room; its sender is given as FF
    if (!of_a_room && !is_player(body[2]))
        return false;
    switch (channel) {
    case 5:
        return check_flags(body, size, body[0]);
    case 6:
        return check_start_and_notices(body, size);
    case 7:
        return check_answers(body, size);
    case 8:
        return check_enemy(body, size);
    }
    return check_npc(body, size);
}

bool record_check(uint8_t *record, int32_t size, int sender, int players) {
    Speaker who = {sender, players};
    for (int32_t at = 0; at < size;) {
        if (size - at < RECORD_HEAD)
            return false;
        int32_t head = word_at(record + at), end = at + RECORD_HEAD + (head & LENGTH_BITS);
        if (head >> 12 != sender || end > size)
            return false;
        for (at += RECORD_HEAD; at < end;) {
            int32_t length = at + 4 <= end ? record[at + 3] : 0;
            if (length < MESSAGE_HEAD || at + (length + 3) / 4 * 4 > end || !check_message(record + at, length, who))
                return false;
            at += (length + 3) / 4 * 4;
        }
    }
    return size > 0;
}

int32_t inspect(Inspector *inspector, int sender, const uint8_t *frame, int32_t size, uint8_t *to) {
    if (sender < 0 || sender >= inspector->players || !frame_is_sound(frame, size, sender))
        return INSPECTOR_REFUSES;
    int kind = frame[1] & 0xF0;
    if (kind == FRAME_STEP || kind == FRAME_PING || kind == FRAME_PONG || kind == FRAME_STILL_HERE) {
        memcpy(to, frame, (size_t)size);
        return size;
    }
    RecordParts *parts = &inspector->parts[sender];
    switch (record_add(parts, frame, size)) {
    case RECORD_GOES_ON:
        return 0;
    case RECORD_WHOLE:
        return record_check(parts->bytes, parts->count, sender, inspector->players) ? record_pack(parts->bytes, parts->count, sender, to) : INSPECTOR_REFUSES;
    case RECORD_BROKEN:
        break;
    }
    return INSPECTOR_REFUSES;
}
