#include "lobby.h"

#include <stdio.h>
#include <string.h>

#include "lines.h"
#include "the_game.h"

// The messages' numbers. The names are ours; the numbers and what is in them: the game's lobby program (cnlbs*.c of the decompilation).
enum {
    SHUTS = 0x6003, IS_LINE_THERE = 0x6001, GOODBYE = 0x6002, LOGIN = 0x6101, VERSION = 0x6103, INSIDE = 0x6104, WHO_PLAYS = 0x6131, I_PLAY = 0x6132,
    LAST_MATCH = 0x6138, LOGIN_DONE = 0x6141, ABOUT_ME = 0x6190, WAITING_TIMES = 0x61A0, WAITING_TIMES_2 = 0x61A1,
    TOWN_COUNT = 0x6203, TOWN_PLAYERS = 0x6205, TOWN_STATUS = 0x6206, ENTER_TOWN = 0x6207,
    AREA_COUNT = 0x6301, AREA_PLAYERS = 0x6303, AREA_STATUS = 0x6304, ENTER_AREA = 0x6305,
    ROOM_COUNT = 0x6401, ROOM_NAME = 0x6402, ROOM_PLAYERS = 0x6403, ROOM_STATUS = 0x6404, ROOM_LOCKED = 0x6405, ENTER_ROOM = 0x6406, MAKE_ROOM = 0x6407,
    ROOM_MEMBERS = 0x640A, ROOM_READY = 0x6413,
    LEAVE_ROOM = 0x6501, ROOM_CLOSES = 0x6505, READY = 0x6504, START = 0x6508, SET_SCENARIO = 0x6509, ROOM_SCENARIO = 0x650A,
    RULE_NOW = 0x6606, SET_NAME = 0x6609, SET_PASSWORD = 0x660A, SET_RULE = 0x660B, SET_DONE = 0x660C, CHAT = 0x6701, CHAT_HEARD = 0x6702,
    MATCH_BEGINS = 0x6910, MATCH_PLAYERS = 0x6911, MATCH_ME = 0x6912, MATCH_PLAYER = 0x6913, MATCH_RULES = 0x6914, MATCH_CODE = 0x6915, MATCH_SERVER = 0x6916,
    MATCH_STATUS = 0x6917,
};
enum { ANSWER_WITHIN = 15000, LOOK_AGAIN = 1500, MOST_AREAS = 20, MOST_ROOMS = 30, FREE = 1, ANSWERS_A_STEP = 32, CHAT_LINES = 20 };
enum { SCENARIO_TOWN = 1, OPEN = 3, RULE_PLAYERS = 0, RULE_DIFFICULTY = 2, FROM_DISC = 0x10000 };
enum { ABOUT_SIZE = 0xD0, ABOUT_CHARACTER = 0xC8, ABOUT_KIND = 0xCA };          // NetMiniData: the last eight bytes are what the others see

static LobbyState state;
static RoomReason reason;
static LobbyVisit visit;
static Line *line;
static uint16_t seed, sent, asked;           // `asked`: the question whose answer is awaited, 0 for none
static uint16_t asked_number;
static uint64_t asked_at, look_at;

typedef struct Listed { Room room; int32_t slot; bool used; } Listed;
static Listed rooms[MOST_ROOMS];
static int32_t room_count, place_count, step_of, fullest, most_there;
static Room mine;
static int32_t slot;                         // of the room the player is in, 0 for none
static bool is_host, on_the_way;             // into a room: asked for, and not in it yet
static char ids[PLAYERS][8], my_id[8];

static MatchSettings match;
static bool match_waits;
static int32_t match_players, match_me, match_step, match_difficulty;

// The match played last, for the server, which asks at the next login (record_battle_result and Lbs_AnswerMatchRecord of the game). It is told once.
enum { MATCH_NAME = 15, RESULT_VERSION = 0x3456, RESULT_VERSION_2 = 0x4567, TWO_BYTES_AT = 14, PARTNERS = PLAYERS - 1, CAME_THROUGH = 1, DID_NOT = 2 };
typedef struct Partner { int32_t survivor; char id[8], name[NAME_ROOM]; } Partner;
static struct {
    bool is_known, is_over;                  // it began; how it went is known too
    char name[MATCH_NAME + 1];
    int32_t scenario, survivor;
    uint32_t two_bytes;                      // File 2: the server's own, from the match's rules
    uint32_t time, points, came_through;     // a bit for each survivor
    Partner partners[PARTNERS];
} last;

// What the player wants next. It waits until the question before it is answered.
static struct { int32_t enter; bool make, leave, start, about_me; int32_t ready; char password[PASSWORD_ROOM]; } wanted;
static RoomWishes wishes;
static ChatLine chat[CHAT_LINES];
static int32_t chat_count;

LobbyState lobby_state(void) { return state; }
RoomReason lobby_reason(void) { return reason; }
bool lobby_is_host(void) { return is_host; }
// Something that the player asked for is under way.
bool lobby_is_busy(void) { return wanted.enter >= 0 || wanted.make || on_the_way; }
const Room *lobby_room_now(void) { return state == LOBBY_IN_ROOM ? &mine : NULL; }

// For the log: the last thing heard, and what was asked.
static char story[96];
static uint16_t last_heard;
const char *lobby_story(void) { return story; }

static void stop(LobbyState how, RoomReason why) {
    if (how == LOBBY_OVER)
        snprintf(story, sizeof story, "%s: last heard %04X, waiting for %04X, line %d", state == LOBBY_ENTERING ? "entering" : state == LOBBY_IN_ROOM ? "in a room" : "inside", last_heard, asked,
                 line ? (int)line_look(line).state : -1);
    if (line)
        line_close(line);
    line = NULL;
    state = how;
    reason = why;
}

void lobby_close(void) { stop(LOBBY_NONE, NO_REASON); }

void lobby_open(const LobbyVisit *wanted_visit) {
    lobby_close();
    visit = *wanted_visit;
    seed = sent = asked = last_heard = 0;
    memset(rooms, 0, sizeof rooms);
    memset(&wanted, 0, sizeof wanted);
    wanted.enter = wanted.ready = -1;
    slot = chat_count = room_count = place_count = 0;
    is_host = match_waits = on_the_way = false;
    asked_at = network_milliseconds();
    line = line_open(visit.at);
    state = LOBBY_ENTERING;
    if (!line)
        stop(LOBBY_OVER, CONNECTION_LOST);
}

// ---- Sending ----------------------------------------------------------------------------------------------------------------------------------------------------

static Writing out;

static Writing *begin(LobbyWay way, uint16_t command) {
    write_begin(&out, way, command, ++sent, seed);
    return &out;
}

static void send_it(void) {
    write_end(&out);
    line_send(line, out.bytes, out.size);
}

static void ask(void) {
    asked = (uint16_t)(out.bytes[2] << 8 | out.bytes[3]);
    asked_number = out.number;
    asked_at = network_milliseconds();
    send_it();
}

static void ask_plain(uint16_t command) {
    begin(LOBBY_ASKS, command);
    ask();
}

static void ask_about(uint16_t command, int32_t number) {
    write_number(begin(LOBBY_ASKS, command), (uint32_t)number, 2);
    ask();
}

static void ask_byte(uint16_t command, int32_t value) {
    write_number(begin(LOBBY_ASKS, command), (uint32_t)value, 1);
    ask();
}

static void ask_words(uint16_t command, const char *text) {
    write_scrambled(begin(LOBBY_ASKS, command), text, (int32_t)strlen(text));
    ask();
}

static void tell_about_me(void) {
    uint8_t about[ABOUT_SIZE] = {0};
    about[ABOUT_CHARACTER] = (uint8_t)visit.survivor;                   // kind 0: one of the eight
    write_scrambled(begin(LOBBY_ASKS, ABOUT_ME), about, sizeof about);
    ask();
}

static void answer_login(const LobbyHead *head, Reading *in) {
    seed = (uint16_t)read_number(in, 2);
    write_begin(&out, LOBBY_ANSWERS, LOGIN, head->number, seed);
    write_number(&out, 10, 2);
    write_session(&out, visit.session);
    write_scrambled(&out, "", 0);
    send_it();
}

// Three bytes, the version of the game's files, and eight numbers about the keyboard and the line. A console without the later files says ten zeros.
static void answer_version(const LobbyHead *head) {
    write_begin(&out, LOBBY_ANSWERS, VERSION, head->number, seed);
    write_number(&out, 0, 3);
    write_scrambled(&out, "0000000000", 10);
    for (int i = 0; i < 8; i++)
        write_number(&out, 0, 2);
    send_it();
}

// A room's scenario is a place in the game's own list. File 2's begins with the training, which the pages leave out.
static uint32_t first_entry(void) { return the_game() == FILE_2 ? 1 : 0; }

static void ask_to_set_scenario(void) {
    write_number(begin(LOBBY_ASKS, SET_SCENARIO), FROM_DISC | ((uint32_t)wishes.scenario + first_entry()), 4);
    ask();
}

// ---- Which town, and which area of it: where most players are, of those that are open -------------------------------------------------------------------------------

static void look_at_place(uint16_t status, int32_t number) { ask_about(status, step_of = number); }

static void hear_how_many_places(uint16_t status, Reading *in) {
    place_count = (int32_t)read_number(in, 2);
    place_count = place_count > MOST_AREAS ? MOST_AREAS : place_count;
    fullest = 1, most_there = -1;
    look_at_place(status, 1);
}

// The next place's status, or into the best one.
static void look_at_next_place(uint16_t status, uint16_t enter) {
    if (step_of < place_count)
        look_at_place(status, step_of + 1);
    else
        ask_about(enter, fullest);
}

static void hear_of_place(const LobbyHead *head, Reading *in) {
    bool town = head->command == TOWN_STATUS || head->command == TOWN_PLAYERS;
    uint16_t status = town ? TOWN_STATUS : AREA_STATUS, players = town ? TOWN_PLAYERS : AREA_PLAYERS, enter = town ? ENTER_TOWN : ENTER_AREA;
    read_number(in, 2);
    if (head->command == status && read_number(in, 1) == OPEN) {
        ask_about(players, step_of);
        return;
    }
    if (head->command == players) {
        int32_t there = (int32_t)read_number(in, 2);
        if (there > most_there)
            most_there = there, fullest = step_of;
    }
    look_at_next_place(status, enter);
}

// ---- The list of rooms ------------------------------------------------------------------------------------------------------------------------------------------

int32_t lobby_count(void) {
    int32_t count = 0;
    for (int32_t i = 0; i < MOST_ROOMS; i++)
        count += rooms[i].used;
    return count;
}

static Listed *listed(int32_t i) {
    for (int32_t k = 0; k < MOST_ROOMS; k++)
        if (rooms[k].used && i-- == 0)
            return &rooms[k];
    return NULL;
}

const Room *lobby_room(int32_t i) {
    Listed *found = listed(i);
    return found ? &found->room : NULL;
}

// One room after the other; a free one costs one question only.
static void look_at_next(void) {
    if (++step_of <= room_count) {
        ask_about(ROOM_STATUS, step_of);
        return;
    }
    step_of = 0;
    look_at = network_milliseconds() + LOOK_AGAIN;
}

static void hear_of_room(const LobbyHead *head, Reading *in) {
    Listed *l = &rooms[step_of - 1];
    if (head->command != RULE_NOW)
        read_number(in, 2);                                             // its number, which we asked for
    switch (head->command) {
    case ROOM_STATUS:
        if (read_number(in, 1) == FREE || in->short_of) {
            l->used = false;
            look_at_next();
            return;
        }
        ask_about(ROOM_NAME, step_of);
        return;
    case ROOM_NAME:
        read_words(in, l->room.name, sizeof l->room.name);
        ask_about(ROOM_PLAYERS, step_of);
        return;
    case ROOM_PLAYERS: {
        int32_t here = (int32_t)read_number(in, 2);
        read_number(in, 2);
        uint32_t places = read_number(in, 2);
        l->room.places = places >= 2 && places <= PLAYERS ? (int8_t)places : PLAYERS;
        for (int32_t i = 0; i < PLAYERS; i++)                           // who they are is only told inside
            l->room.players[i] = (RoomPlayer){.survivor = NOBODY, .here = i < here};
        ask_about(ROOM_LOCKED, step_of);
        return;
    }
    case ROOM_LOCKED:
        l->room.locked = read_number(in, 1) != 0;
        ask_about(ROOM_SCENARIO, step_of);
        return;
    case ROOM_SCENARIO: {
        uint32_t scenario = (read_number(in, 4) & 0xFF) - first_entry();
        l->room.scenario = scenario < (uint32_t)scenario_count() ? (int8_t)scenario : 0;
        write_number(begin(LOBBY_ASKS, RULE_NOW), (uint32_t)step_of, 2);
        write_number(&out, RULE_DIFFICULTY, 1);
        ask();
        return;
    }
    default: {
        read_number(in, 1);
        uint32_t difficulty = read_number(in, 1);
        l->room.difficulty = difficulty < DIFFICULTIES ? (int8_t)difficulty : NORMAL;
        l->room.bars = BARS;
        l->slot = step_of;
        l->used = l->room.name[0] != '\0';
        look_at_next();
    }
    }
}

// ---- A room -----------------------------------------------------------------------------------------------------------------------------------------------------

static void look_at_members(void) { ask_about(ROOM_MEMBERS, slot); }

// Two cannot play the same character: whoever stands further back takes the next free one.
static void take_a_free_survivor(void) {
    int32_t me = 0;
    while (me < PLAYERS && !mine.players[me].is_me)
        me++;
    bool taken[SURVIVORS] = {false};
    for (int32_t i = 0; i < PLAYERS; i++)
        if (i != me && mine.players[i].here && mine.players[i].survivor != NOBODY && (i < me || mine.players[i].survivor != visit.survivor))
            taken[mine.players[i].survivor] = true;
    int32_t free = visit.survivor;
    for (int32_t k = 0; k < SURVIVORS && taken[free]; k++)
        free = (free + 1) % SURVIVORS;
    if (me < PLAYERS && free != visit.survivor)
        lobby_survivor(free);
}

static void hear_members(Reading *in) {
    read_number(in, 2);
    read_number(in, 1);
    uint32_t count = read_number(in, 1);
    for (uint32_t i = 0; i < PLAYERS; i++) {
        RoomPlayer *p = &mine.players[i];
        bool was_ready = p->here && p->ready, was_muted = p->muted;
        char before[8];
        memcpy(before, ids[i], sizeof before);
        *p = (RoomPlayer){.survivor = NOBODY};
        ids[i][0] = '\0';
        if (i >= count || in->short_of)
            continue;
        read_words(in, ids[i], sizeof ids[i]);
        read_words(in, p->name, sizeof p->name);
        int32_t size = (int32_t)read_number(in, 2);
        if (size >= ABOUT_KIND + 2 && in->end - in->at >= size) {
            uint32_t character = in->at[ABOUT_CHARACTER] | (uint32_t)in->at[ABOUT_CHARACTER + 1] << 8;
            p->survivor = character < SURVIVORS && !in->at[ABOUT_KIND] ? (int8_t)character : NOBODY;
            in->at += size;
        } else {
            in->short_of = true;
        }
        p->here = !in->short_of;
        p->ready = was_ready;
        p->muted = was_muted && strcmp(before, ids[i]) == 0;           // another player in the same place is heard
        p->is_host = i == 0;
        p->is_me = strcmp(ids[i], my_id) == 0;
    }
    take_a_free_survivor();
    ask_about(ROOM_READY, slot);
}

static void hear_ready(Reading *in) {
    read_number(in, 2);
    uint32_t count = read_number(in, 1);
    for (uint32_t k = 0; k < count && k < PLAYERS && !in->short_of; k++) {
        char id[8];
        read_words(in, id, sizeof id);
        bool ready = read_number(in, 1) != 0;
        for (int i = 0; i < PLAYERS; i++)
            if (mine.players[i].here && strcmp(ids[i], id) == 0)
                mine.players[i].ready = ready;
    }
    look_at = network_milliseconds() + LOOK_AGAIN;
}

static void left_room(void) {
    chat_count = 0;
    slot = step_of = 0;
    is_host = on_the_way = false;
    state = LOBBY_INSIDE;
    look_at = 0;
}

static void ask_for_a_room(void) {
    for (int32_t i = 1; i <= room_count; i++)
        if (!rooms[i - 1].used) {
            ask_about(MAKE_ROOM, i);
            return;
        }
    on_the_way = false;
    reason = ROOM_IS_FULL;
}

static void hear_making(uint16_t command, Reading *in) {
    switch (command) {
    case MAKE_ROOM:
        slot = (int32_t)read_number(in, 2);
        ask_words(SET_NAME, wishes.name);
        return;
    case SET_NAME:
        if (wishes.password[0]) {
            ask_words(SET_PASSWORD, wishes.password);
            return;
        }
        // fallthrough
    case SET_PASSWORD:
        step_of = RULE_PLAYERS;
        write_number(begin(LOBBY_ASKS, SET_RULE), RULE_PLAYERS << 8 | (uint32_t)(wishes.places - 1), 2);
        ask();
        return;
    case SET_RULE:
        if (step_of == RULE_PLAYERS) {
            step_of = RULE_DIFFICULTY;
            write_number(begin(LOBBY_ASKS, SET_RULE), RULE_DIFFICULTY << 8 | (uint32_t)wishes.difficulty, 2);
            ask();
            return;
        }
        ask_plain(SET_DONE);
        return;
    case SET_DONE:
        ask_to_set_scenario();
        return;
    case SET_SCENARIO:
        if (!slot) {                                                    // File 2 says the scenario before it makes the room, and once more in it
            ask_for_a_room();
            return;
        }
        mine = (Room){.scenario = (int8_t)wishes.scenario, .difficulty = (int8_t)wishes.difficulty, .places = (int8_t)wishes.places, .bars = BARS, .locked = wishes.password[0]};
        copy_plain(mine.name, wishes.name, sizeof mine.name);
        is_host = true;
        on_the_way = false;
        state = LOBBY_IN_ROOM;
        ask_byte(READY, 1);
        return;
    }
}

static void make_room(void) {
    wanted.make = false;
    on_the_way = true;
    if (the_game() == FILE_2)
        ask_to_set_scenario();
    else
        ask_for_a_room();
}

static void enter_room(void) {
    Listed *l = &rooms[wanted.enter - 1];
    wanted.enter = -1;
    slot = l->slot;
    mine = l->room;
    on_the_way = true;
    write_number(begin(LOBBY_ASKS, ENTER_ROOM), (uint32_t)slot, 2);
    write_scrambled(&out, wanted.password, (int32_t)strlen(wanted.password));
    ask();
}

// ---- The match --------------------------------------------------------------------------------------------------------------------------------------------------

// The server's address as it gives it, but only when it is the one we are at already or a network we may reach (line_open looks again).
static void hear_match_server(Reading *in) {
    uint32_t host = 0, door = 0;
    if (read_number(in, 2) == 4)
        host = read_number(in, 4);
    if (read_number(in, 2) == 2)
        door = read_number(in, 2);
    match = (MatchSettings){.at = {host, (uint16_t)door}, .me = match_me, .players = match_players, .scenario = scenario_number(mine.scenario), .file = 1, .difficulty = match_difficulty,
                            .character = visit.survivor};
    memcpy(match.code, visit.session, CODE_DIGITS);
    if (in->short_of || !door || !match_is_sound(&match)) {
        stop(LOBBY_OVER, CONNECTION_LOST);
        return;
    }
    ask_plain(GOODBYE);
}

static void remember_partners(void) {
    int32_t count = 0;
    last.is_known = true;
    last.is_over = false;
    last.scenario = mine.scenario;
    last.survivor = visit.survivor;
    memset(last.partners, 0, sizeof last.partners);
    for (int32_t i = 0; i < PLAYERS; i++) {
        const RoomPlayer *p = &mine.players[i];
        if (!p->here || p->is_me || count == PARTNERS)
            continue;
        last.partners[count].survivor = p->survivor == NOBODY ? 0 : p->survivor;
        memcpy(last.partners[count].id, ids[i], sizeof ids[i]);
        copy_plain(last.partners[count++].name, p->name, NAME_ROOM);
    }
}

void lobby_match_went(uint32_t time, uint32_t points, uint32_t came_through) {
    if (!last.is_known || state != LOBBY_MATCH)
        return;                              // that match was not a server's
    last.is_over = true;
    last.time = time, last.points = points, last.came_through = came_through;
}

static void tell_last_match(const LobbyHead *head) {
    write_begin(&out, LOBBY_ANSWERS, LAST_MATCH, head->number, seed);
    if (!last.is_known || !last.is_over) {
        write_refusal(&out);
        send_it();
        return;
    }
    write_number(&out, the_game() == FILE_2 ? RESULT_VERSION_2 : RESULT_VERSION, 2);
    write_scrambled(&out, last.name, MATCH_NAME);
    write_number(&out, last.two_bytes, 2);
    write_number(&out, 1, 1);                                          // there is a match to tell of
    write_number(&out, last.time != 0, 1);                             // it was cleared: the game notes a time only then
    write_number(&out, 0, 1);                                          // in the scenario town
    write_number(&out, (uint32_t)last.scenario, 1);
    write_number(&out, (uint32_t)last.survivor, 1);
    write_number(&out, last.time, 4);
    write_number(&out, last.points, 4);
    for (int32_t i = 0; i < PARTNERS; i++) {
        const Partner *p = &last.partners[i];
        write_number(&out, !p->id[0] ? 0 : last.came_through >> p->survivor & 1 ? CAME_THROUGH : DID_NOT, 1);
        write_number(&out, (uint32_t)p->survivor, 1);
        write_scrambled(&out, p->id, 6);
        write_scrambled(&out, p->name, (int32_t)strlen(p->name));
    }
    for (int32_t i = 0; i < 8; i++)                                    // faults of the line
        write_number(&out, 0, 2);
    send_it();
    last.is_known = false;
}

static void hear_match(uint16_t command, Reading *in) {
    switch (command) {
    case MATCH_PLAYERS:
        match_players = (int32_t)read_number(in, 1);
        ask_byte(MATCH_ME, 0);
        return;
    case MATCH_ME:
        match_me = (int32_t)read_number(in, 1) - 1;
        ask_byte(MATCH_PLAYER, match_step = 1);
        return;
    case MATCH_PLAYER:
    case MATCH_STATUS:
        if (++match_step <= match_players && match_step <= PLAYERS)
            ask_byte(command, match_step);
        else if (command == MATCH_PLAYER)
            ask_byte(MATCH_STATUS, match_step = 1);
        else
            ask_plain(MATCH_CODE);
        return;
    case MATCH_CODE:
        read_words(in, last.name, sizeof last.name);
        ask_plain(MATCH_RULES);
        return;
    case MATCH_RULES:
        read_number(in, 2);
        last.two_bytes = the_game() == FILE_2 && in->end - in->at >= TWO_BYTES_AT + 2 ? (uint32_t)in->at[TWO_BYTES_AT] << 8 | in->at[TWO_BYTES_AT + 1] : 0;
        read_number(in, 1);
        match_difficulty = (int32_t)read_number(in, 1);
        ask_plain(MATCH_SERVER);
        return;
    case MATCH_SERVER:
        hear_match_server(in);
        return;
    case GOODBYE:
        remember_partners();
        match_waits = true;
        stop(LOBBY_MATCH, NO_REASON);
        return;
    }
}

bool lobby_take_match(MatchSettings *settings) {
    if (!match_waits)
        return false;
    match_waits = false;
    *settings = match;
    return true;
}

// ---- What comes in ----------------------------------------------------------------------------------------------------------------------------------------------

static void hear_chat(Reading *in) {
    ChatLine heard;
    char id[8];
    read_words(in, id, sizeof id);
    read_words(in, heard.name, sizeof heard.name);
    read_words(in, heard.text, sizeof heard.text);
    for (int32_t i = 0; i < PLAYERS; i++)
        if (mine.players[i].muted && strcmp(ids[i], id) == 0)
            return;
    if (in->short_of || !heard.text[0])
        return;
    memmove(chat + 1, chat, sizeof chat - sizeof chat[0]);
    chat[0] = heard;
    chat_count += chat_count < CHAT_LINES;
}

const ChatLine *lobby_chat(int32_t back) { return back >= 0 && back < chat_count ? &chat[back] : NULL; }

static void hear_refusal(uint16_t command) {
    on_the_way = false;
    switch (command) {
    case ENTER_ROOM:
        slot = 0;
        reason = mine.locked ? WRONG_PASSWORD : ROOM_IS_FULL;          // the server says it in words of its own
        return;
    case MAKE_ROOM:
    case SET_SCENARIO:
        slot = 0;
        reason = ROOM_IS_FULL;
        return;
    case READY:
    case ROOM_MEMBERS:
    case ROOM_READY:
        look_at = network_milliseconds() + LOOK_AGAIN;
        return;
    case WAITING_TIMES:
    case WAITING_TIMES_2:
        return;
    case TOWN_STATUS:
    case TOWN_PLAYERS:
        look_at_next_place(TOWN_STATUS, ENTER_TOWN);
        return;
    case AREA_STATUS:
    case AREA_PLAYERS:
        look_at_next_place(AREA_STATUS, ENTER_AREA);
        return;
    case RULE_NOW:
    case ROOM_NAME:
    case ROOM_PLAYERS:
    case ROOM_LOCKED:
    case ROOM_SCENARIO:
    case ROOM_STATUS:
        look_at_next();
        return;
    default:
        stop(LOBBY_OVER, CONNECTION_LOST);
    }
}

static void hear_answer(const LobbyHead *head, Reading *in) {
    asked = 0;
    if (head->refused) {
        hear_refusal(head->command);
        return;
    }
    switch (head->command) {
    case I_PLAY:
        read_words(in, my_id, sizeof my_id);
        return;                                                         // INSIDE follows by itself
    case ABOUT_ME:
        if (state == LOBBY_ENTERING && the_game() == FILE_2)
            ask_plain(TOWN_COUNT);
        else if (state == LOBBY_ENTERING)
            ask_about(ENTER_TOWN, SCENARIO_TOWN);
        look_at = 0;
        return;
    case ENTER_TOWN:
        ask_plain(AREA_COUNT);
        return;
    case TOWN_COUNT:
        hear_how_many_places(TOWN_STATUS, in);
        return;
    case AREA_COUNT:
        hear_how_many_places(AREA_STATUS, in);
        return;
    case TOWN_STATUS:
    case TOWN_PLAYERS:
    case AREA_STATUS:
    case AREA_PLAYERS:
        hear_of_place(head, in);
        return;
    case WAITING_TIMES:
    case WAITING_TIMES_2:
        return;
    case ENTER_AREA:
        ask_plain(ROOM_COUNT);
        return;
    case ROOM_COUNT:
        room_count = (int32_t)read_number(in, 2);
        room_count = room_count > MOST_ROOMS ? MOST_ROOMS : room_count;
        step_of = 0;
        state = LOBBY_INSIDE;
        look_at_next();
        return;
    case ROOM_STATUS:
    case ROOM_NAME:
    case ROOM_PLAYERS:
    case ROOM_LOCKED:
    case ROOM_SCENARIO:
    case RULE_NOW:
        hear_of_room(head, in);
        return;
    case ENTER_ROOM:
        on_the_way = false;
        state = LOBBY_IN_ROOM;
        look_at_members();
        return;
    case ROOM_MEMBERS:
        hear_members(in);
        return;
    case ROOM_READY:
        hear_ready(in);
        return;
    case READY:
        look_at = 0;
        return;
    case LEAVE_ROOM:
        left_room();
        return;
    default:
        if (head->command >= MATCH_PLAYERS || head->command == GOODBYE)
            hear_match(head->command, in);
        else
            hear_making(head->command, in);
    }
}

static void hear(const LobbyHead *head, Reading *in) {
    switch (head->command) {
    case LOGIN:
        answer_login(head, in);
        if (the_game() == FILE_2)
            ask_byte(WAITING_TIMES, 0);
        return;
    case VERSION:
        answer_version(head);
        if (the_game() == FILE_2)
            ask_plain(WAITING_TIMES_2);
        return;
    case LAST_MATCH:
        tell_last_match(head);
        return;
    case IS_LINE_THERE:
        write_begin(&out, LOBBY_ANSWERS, head->command, head->number, seed);
        send_it();
        return;
    case WHO_PLAYS:
        write_scrambled(begin(LOBBY_ASKS, I_PLAY), "******", 6);       // a new one; the server gives it its number
        write_scrambled(&out, visit.name, (int32_t)strlen(visit.name));
        ask();
        return;
    case INSIDE:
        begin(LOBBY_TELLS, LOGIN_DONE);
        send_it();
        tell_about_me();
        return;
    case SHUTS:
        stop(LOBBY_OVER, CONNECTION_LOST);
        return;
    case ROOM_CLOSES:
        if (slot) {
            asked = 0;
            left_room();
            reason = ROOM_CLOSED;
        }
        return;
    case CHAT_HEARD:
        hear_chat(in);
        return;
    case MATCH_BEGINS:
        if (state == LOBBY_IN_ROOM) {
            state = LOBBY_MATCH;
            ask_plain(MATCH_PLAYERS);
        }
        return;
    }
}

// ---- Each step --------------------------------------------------------------------------------------------------------------------------------------------------

static void do_what_is_wanted(void) {
    if (state == LOBBY_INSIDE && (wanted.enter >= 0 || wanted.make)) {
        step_of = 0;
        wanted.make ? make_room() : enter_room();
    } else if (state == LOBBY_IN_ROOM && wanted.leave) {
        wanted.leave = false;
        ask_plain(LEAVE_ROOM);
    } else if (state == LOBBY_IN_ROOM && wanted.about_me) {
        wanted.about_me = false;
        tell_about_me();
    } else if (state == LOBBY_IN_ROOM && wanted.ready >= 0) {
        ask_byte(READY, wanted.ready);
        wanted.ready = -1;
    } else if (state == LOBBY_IN_ROOM && wanted.start) {
        wanted.start = false;
        begin(LOBBY_TELLS, START);
        send_it();
    } else if (network_milliseconds() >= look_at) {
        state == LOBBY_IN_ROOM ? look_at_members() : look_at_next();
    }
}

void lobby_step(void) {
    uint8_t bytes[LOBBY_MOST];
    for (int i = 0; line && i < ANSWERS_A_STEP; i++) {
        LobbyHead head;
        int32_t count = line_peek(line, bytes, sizeof bytes), size = lobby_head_read(bytes, count, &head);
        if (size < 0) {
            stop(LOBBY_OVER, CONNECTION_LOST);
            return;
        }
        if (size == 0) {
            LineState how = line_look(line).state;
            if (how == LINE_BROKEN || how == LINE_ENDED || (asked && network_is_past(asked_at, ANSWER_WITHIN)) ||
                (state == LOBBY_ENTERING && network_is_past(asked_at, ANSWER_WITHIN)))
                stop(LOBBY_OVER, CONNECTION_LOST);
            break;
        }
        line_receive(line, bytes, size);
        last_heard = head.command;
        Reading in = {bytes + LOBBY_HEAD, bytes + size, false};
        if (head.way != LOBBY_ANSWERS)
            hear(&head, &in);
        else if (asked && head.command == asked && head.number == asked_number)
            hear_answer(&head, &in);
    }
    if (line && !asked && (state == LOBBY_INSIDE || state == LOBBY_IN_ROOM))
        do_what_is_wanted();
}

// ---- What the player does ---------------------------------------------------------------------------------------------------------------------------------------

void lobby_enter(int32_t i, const char *password) {
    Listed *l = listed(i);
    reason = l ? NO_REASON : ROOM_CLOSED;
    wanted.enter = l ? l->slot : -1;                // its number: the list can change before its turn comes
    copy_plain(wanted.password, password, sizeof wanted.password);
}

void lobby_make(const RoomWishes *w) {
    reason = NO_REASON;
    wishes = *w;
    wanted.make = true;
}

void lobby_leave(void) { wanted.leave = true; }

void lobby_survivor(int32_t survivor) {
    visit.survivor = survivor;
    wanted.about_me = true;
}

void lobby_mute(int32_t seat) { mine.players[seat].muted = !mine.players[seat].muted; }
void lobby_ready(bool ready) { wanted.ready = ready; }
void lobby_start(void) { wanted.start = is_host; }

void lobby_say(const char *text) {
    if (state != LOBBY_IN_ROOM || !text[0])
        return;
    write_scrambled(begin(LOBBY_TELLS, CHAT), text, (int32_t)strlen(text));
    write_number(&out, 0, 1);
    send_it();
}
