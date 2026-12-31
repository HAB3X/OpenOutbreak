#include "our_room.h"

#include <stdio.h>
#include <string.h>

#include "chance.h"
#include "finder.h"
#include "lines.h"
#include "relay.h"
#include "room_code.h"
#include "router.h"
#include "strangers.h"
#include "the_game.h"
#include "voice_post.h"

enum { AT_THE_DOOR = 12, KNOCKING_FOR = 5000, TELL_EVERY = 1000, SILENT_FOR = 10000, ANSWER_FOR = 30000, WORDS_A_SECOND = 20, MOST_VOICES = 500, LINES_KEPT = 20 };
enum { HOST = 0 };

// Somebody whose line comes in here. A guest has only the first of them: his host.
typedef struct Caller {
    Line *line;
    uint64_t heard, second;
    int32_t words, voices;           // in this second
    uint32_t host, visitor;          // where he is; the number that his program gave itself
    bool said_here;                  // he has answered that he is there: the match can begin with him
} Caller;

static RoomState state;
static RoomReason reason;
static bool mine;
static Room room;
static char password[PASSWORD_ROOM], my_name[NAME_ROOM];
static Address at;
static Socket listening = NO_SOCKET;
static Caller callers[PLAYERS], door[AT_THE_DOOR];         // by seat; those who have not said who they are
static int32_t me;
enum { MOST_REMOVED = 32 };
static struct { uint32_t visitor, host; char name[NAME_ROOM]; } removed[MOST_REMOVED];      // they stay out as long as the room stands
static int32_t removed_count;
static bool shut, seen, muted[PLAYERS], changed;
static uint64_t told, asked;                               // when everybody was told how the room is; when they were asked for the match
static ChatLine chat[LINES_KEPT];
static int32_t chat_count;
static MatchSettings match;
static bool match_waits;
static Relay *relay;
static VoicePost voices;
static uint8_t seat_of_number[PLAYERS];
static Strangers strangers;

static const RoomPlayer nobody = {.survivor = NOBODY};

RoomState room_state(void) { return state; }
RoomReason room_reason(void) { return reason; }
bool room_is_mine(void) { return mine && state != ROOM_NONE; }
Address room_address(void) { return mine && router_state() == ROUTER_OPEN ? router_outside() : at; }
const Room *room_now(void) { return state == ROOM_ENTERED || state == ROOM_MATCH ? &room : NULL; }

static void say(Caller *to, const RoomWord *word) {
    uint8_t bytes[ROOM_WORD_MOST];
    if (to->line)
        line_send(to->line, bytes, room_word_write(word, bytes));
}

static void say_number(Caller *to, WordKind kind, int32_t number) { say(to, &(RoomWord){.kind = kind, .number = number}); }

static void say_to_guests(const RoomWord *word) {
    for (int i = HOST + 1; i < PLAYERS; i++)
        say(&callers[i], word);
}

static void hang_up(Caller *caller) {
    if (caller->line)
        line_close(caller->line);
    *caller = (Caller){0};
}

static void close_all(void) {
    for (int i = 0; i < PLAYERS; i++)
        hang_up(&callers[i]);
    for (int i = 0; i < AT_THE_DOOR; i++)
        hang_up(&door[i]);
    finder_answer_no_more();
    router_close();
    socket_close(listening);
    listening = NO_SOCKET;
    relay_close(relay);
    relay = NULL;
}

static void end(RoomReason why) {
    close_all();
    state = ROOM_OVER;
    reason = why;
}

static void begin(const char *player) {
    room_leave();
    memset(&room, 0, sizeof room);
    for (int i = 0; i < PLAYERS; i++)
        room.players[i] = nobody;
    memset(muted, 0, sizeof muted);
    chat_count = removed_count = 0;
    match_waits = shut = false;
    voices = (VoicePost){0};
    asked = 0;
    me = 0;
    reason = NO_REASON;
    copy_plain(my_name, player, sizeof my_name);
}

void room_leave(void) {
    if (mine && state == ROOM_ENTERED)
        for (int i = HOST + 1; i < PLAYERS; i++) {
            say_number(&callers[i], WORD_REFUSED, ROOM_CLOSED);
            if (callers[i].line)
                line_look(callers[i].line);              // what was said goes out before the line is closed
        }
    close_all();
    state = ROOM_NONE;
    mine = false;
}

// The room's door, when the match's is free too.
static Socket listen_at(Address *door_of_room) {
    Address of_match = {door_of_room->host, (uint16_t)(door_of_room->port + ROOM_TO_MATCH)};
    Socket tried = socket_listen(&of_match);
    socket_close(tried);
    return tried == NO_SOCKET ? NO_SOCKET : socket_listen(door_of_room);
}

bool room_host(const RoomWishes *w, const char *player, int32_t survivor) {
    begin(player);
    strangers = (Strangers){0};
    uint32_t host = network_may_reach(0) ? 0 : THIS_COMPUTER;                 // 0: from wherever they come
    for (int i = 0; i < DOORS && listening == NO_SOCKET; i++) {
        at = (Address){host, (uint16_t)(FIRST_DOOR + i)};
        listening = listen_at(&at);
    }
    if (listening == NO_SOCKET)
        return false;
    at.host = network_own_host();
    copy_plain(room.name, w->name, sizeof room.name);
    copy_plain(password, w->password, sizeof password);
    room.scenario = (int8_t)w->scenario, room.difficulty = (int8_t)w->difficulty, room.places = (int8_t)w->places;
    memcpy(room.rules, w->rules, RULES_PACKED);
    room.bars = BARS;
    room.voices = w->voices;
    seen = w->seen;
    room.locked = password[0] != '\0';
    me = HOST;
    room.players[HOST] = (RoomPlayer){.survivor = (int8_t)survivor, .here = true, .ready = true, .is_host = true, .is_me = true};
    copy_plain(room.players[HOST].name, my_name, NAME_ROOM);
    mine = changed = true;
    state = ROOM_ENTERED;
    if (w->from_the_internet)
        router_open(at.port);
    return true;
}

void room_enter(Address to, const char *word, const char *player) {
    begin(player);
    copy_plain(password, word, sizeof password);
    at = to;
    callers[HOST] = (Caller){.line = line_open(to), .heard = network_milliseconds()};
    state = ROOM_ENTERING;
    if (!callers[HOST].line)
        end(CONNECTION_LOST);
}

// ---- What is said ---------------------------------------------------------------------------------------------------------------------------------------------

static void keep_chat(int32_t seat, const char *text) {
    if (!room.players[seat].here || muted[seat] || !text[0])
        return;
    memmove(chat + 1, chat, sizeof chat - sizeof chat[0]);
    copy_plain(chat[0].name, room.players[seat].name, NAME_ROOM);
    copy_plain(chat[0].text, text, CHAT_ROOM);
    chat_count += chat_count < LINES_KEPT;
}

const ChatLine *room_chat(int32_t back) { return back >= 0 && back < chat_count ? &chat[back] : NULL; }

// Two of the same character cannot play. The first free one after what is wanted.
static int32_t free_survivor(int32_t wanted, int32_t seat) {
    for (int k = 0; k < SURVIVORS; k++) {
        int32_t s = (wanted + k) % SURVIVORS;
        bool taken = false;
        for (int i = 0; i < PLAYERS; i++)
            taken |= i != seat && room.players[i].here && room.players[i].survivor == s;
        if (!taken)
            return s;
    }
    return wanted;
}

static void empty_seat(int32_t seat) {
    hang_up(&callers[seat]);
    room.players[seat] = nobody;
    muted[seat] = false;
    changed = true;
}

static void hear_guest(int32_t seat, const RoomWord *w) {
    RoomPlayer *p = &room.players[seat];
    switch (w->kind) {
    case WORD_READY:
        p->ready = w->number;
        break;
    case WORD_SURVIVOR:
        p->survivor = (int8_t)free_survivor(w->number, seat);
        break;
    case WORD_HERE:
        callers[seat].said_here = true;
        return;
    default:
        return;
    }
    changed = true;
}

static void pass_chat(int32_t seat, const char *text) {
    RoomWord said = {.kind = WORD_SAID, .number = seat};
    copy_plain(said.text, text, CHAT_ROOM);
    say_to_guests(&said);
}

// The next whole message of a line. False when there is none; a caller who sends what is none, or too many, is hung up on.
static bool next_word(Caller *from, RoomWord *word) {
    uint8_t bytes[ROOM_WORD_MOST];
    uint64_t now = network_milliseconds();
    if (!from->line)
        return false;
    int32_t count = line_peek(from->line, bytes, sizeof bytes), size = room_word_size(bytes, count);
    if (size == 0) {
        LineState line = line_look(from->line).state;
        if (line == LINE_BROKEN || line == LINE_ENDED)
            hang_up(from);
        return false;
    }
    if (now - from->second >= 1000)
        from->second = now, from->words = from->voices = 0;
    bool read = size > 0 && room_word_read(bytes, size, word), is_voice = read && word->kind == WORD_VOICE;
    from->words += !is_voice, from->voices += is_voice;
    if (!read || from->words > WORDS_A_SECOND || from->voices > MOST_VOICES) {
        hang_up(from);
        return false;
    }
    line_receive(from->line, bytes, size);
    from->heard = now;
    return true;
}

// Only when the line has sent what it was given before: a voice that comes late is worth nothing, and would keep the other words waiting.
static void say_voice(Caller *to, const RoomWord *word) {
    enum { MAY_WAIT = 2 * ROOM_WORD_MOST };
    if (to->line && line_look(to->line).room > LINE_ROOM - MAY_WAIT)
        say(to, word);
}

static void pass_voice(int32_t seat, const uint8_t packet[VOICE_PACKET]) {
    RoomWord word = {.kind = WORD_VOICE, .number = seat};
    memcpy(word.voice, packet, VOICE_PACKET);
    for (int i = HOST + 1; i < PLAYERS; i++)
        if (i != seat)
            say_voice(&callers[i], &word);
}

static void hear_voice(int32_t seat, const uint8_t packet[VOICE_PACKET]) {
    if (!room.voices || seat == me || !room.players[seat].here || !voice_may_come(&voices, seat, network_milliseconds()))
        return;
    if (!muted[seat])
        voice_put(&voices, seat, packet);
    if (mine)
        pass_voice(seat, packet);
}

void room_speak(const uint8_t packet[VOICE_PACKET]) {
    if (!room_now() || !room.voices)
        return;
    if (mine) {
        pass_voice(HOST, packet);
        return;
    }
    RoomWord word = {.kind = WORD_VOICE, .number = me};
    memcpy(word.voice, packet, VOICE_PACKET);
    say_voice(&callers[HOST], &word);
}

bool room_heard(int32_t *seat, uint8_t packet[VOICE_PACKET]) { return voice_next(&voices, seat, packet); }
int32_t room_my_seat(void) { return me; }
int32_t room_seat_of(int32_t number) { return number >= 0 && number < PLAYERS ? seat_of_number[number] : HOST; }

// ---- The host ---------------------------------------------------------------------------------------------------------------------------------------------------

// By the number of his program, or by address and name together: others in the same home have the same address.
static bool was_removed(const Caller *caller, const RoomWord *hello) {
    for (int32_t i = 0; i < removed_count; i++)
        if (removed[i].visitor == hello->visitor || (removed[i].host == caller->host && strcmp(removed[i].name, hello->name) == 0))
            return true;
    return false;
}

static RoomReason let_in(Caller *caller, const RoomWord *hello) {
    if (!hello->number)
        return OTHER_VERSION;
    if (hello->game != the_game())
        return OTHER_GAME;
    if (was_removed(caller, hello))
        return REMOVED;
    if (strcmp(hello->password, password) != 0)
        return WRONG_PASSWORD;
    for (int seat = HOST + 1; seat < room.places && !shut && !asked; seat++) {
        if (room.players[seat].here)
            continue;
        callers[seat] = *caller;
        callers[seat].visitor = hello->visitor;
        *caller = (Caller){0};
        RoomPlayer *p = &room.players[seat];
        *p = (RoomPlayer){.here = true};
        copy_plain(p->name, hello->name[0] ? hello->name : "Player", NAME_ROOM);
        p->survivor = (int8_t)free_survivor(KEVIN, seat);
        say_number(&callers[seat], WORD_WELCOME, seat);
        changed = true;
        return NO_REASON;
    }
    return ROOM_IS_FULL;
}

// Whoever knocks gets a place at the door. Too many from one address, and one who was wrong too often, are hung up on at once.
static void open_the_door(void) {
    enum { AT_ONCE = 32 };
    Address from;
    for (int k = 0; k < AT_ONCE; k++) {
        Socket s = socket_accept(listening, &from);
        if (s == NO_SOCKET)
            return;
        int32_t of_his = 0, place = -1;
        for (int i = 0; i < AT_THE_DOOR; i++) {
            of_his += door[i].line && door[i].host == from.host;
            if (!door[i].line)
                place = i;
        }
        if (place < 0 || of_his >= FROM_ONE_ADDRESS || stranger_is_out(&strangers, from.host))
            socket_close(s);
        else
            door[place] = (Caller){.line = line_take_over(s), .heard = network_milliseconds(), .host = from.host};
    }
}

static void look_at_the_door(void) {
    open_the_door();
    for (int i = 0; i < AT_THE_DOOR; i++) {
        Caller *c = &door[i];
        RoomWord word;
        if (next_word(c, &word)) {
            RoomReason why = word.kind == WORD_HELLO ? let_in(c, &word) : OTHER_VERSION;
            if (why != NO_REASON) {
                if (why == WRONG_PASSWORD)
                    stranger_was_wrong(&strangers, c->host);
                say_number(c, WORD_REFUSED, why);
                line_look(c->line);
                hang_up(c);
            }
        } else if (c->line && network_is_past(c->heard, KNOCKING_FOR)) {
            hang_up(c);
        }
    }
}

bool room_can_start(void) {
    bool ready = mine && state == ROOM_ENTERED && room_players(&room) >= 2;
    for (int i = 0; i < PLAYERS; i++)
        ready &= !room.players[i].here || room.players[i].ready;
    return ready;
}

void room_start(void) {
    if (!room_can_start() || asked)
        return;
    asked = network_milliseconds();
    for (int i = HOST + 1; i < PLAYERS; i++)
        callers[i].said_here = false;
    say_to_guests(&(RoomWord){.kind = WORD_ARE_YOU_THERE});
}

static MatchSettings settings_for(Address where, const char *code, int32_t number, int32_t players, int32_t survivor, const uint8_t rules[RULES_PACKED]) {
    MatchSettings m = {.at = where, .me = number, .players = players, .scenario = scenario_number(room.scenario), .file = 1, .difficulty = room.difficulty,
                       .character = survivor};
    memcpy(m.code, code, CODE_DIGITS);
    memcpy(m.rules, rules, RULES_PACKED);
    return m;
}

// Everybody who is still there has said so, or half a minute is over: those who are silent stay behind, and the others begin.
static void begin_match(void) {
    RelaySettings middle = {.at = {network_may_reach(0) ? 0 : THIS_COMPUTER, (uint16_t)(at.port + ROOM_TO_MATCH)}};
    int32_t seats[PLAYERS];
    for (int i = 0; i < PLAYERS; i++) {
        if (i != HOST && room.players[i].here && !callers[i].said_here)
            empty_seat(i);
        if (!room.players[i].here)
            continue;
        seats[middle.players] = i;
        snprintf(middle.codes[middle.players], sizeof middle.codes[0], "%08u", (unsigned)(chance_number() % 100000000u));
        middle.players++;
    }
    asked = 0;
    if (middle.players < 2)
        return;
    relay_close(relay);
    relay = relay_open(&middle);
    if (!relay)
        return;
    memset(seat_of_number, 0, sizeof seat_of_number);
    for (int32_t number = 0; number < middle.players; number++)
        seat_of_number[number] = (uint8_t)seats[number];
    for (int32_t number = 1; number < middle.players; number++) {
        RoomWord start = {.kind = WORD_START, .start = {.door = middle.at.port, .me = number, .players = middle.players}};
        memcpy(start.start.code, middle.codes[number], CODE_DIGITS);
        memcpy(start.start.rules, room.rules, RULES_PACKED);
        memcpy(start.start.seats, seat_of_number, PLAYERS);
        say(&callers[seats[number]], &start);
    }
    match = settings_for((Address){THIS_COMPUTER, middle.at.port}, middle.codes[0], 0, middle.players, room.players[HOST].survivor, room.rules);
    match_waits = true;
    state = ROOM_MATCH;
}

static void step_as_host(void) {
    uint64_t now = network_milliseconds();
    look_at_the_door();
    if (state == ROOM_ENTERED && seen && !shut)
        finder_answer(&room, at.port, router_state() == ROUTER_OPEN ? router_outside() : (Address){0});
    else
        finder_answer_no_more();
    bool all_answered = true;
    for (int seat = HOST + 1; seat < PLAYERS; seat++) {
        RoomWord word;
        while (next_word(&callers[seat], &word)) {
            if (word.kind == WORD_CHAT) {
                keep_chat(seat, word.text);
                pass_chat(seat, word.text);
            } else if (word.kind == WORD_VOICE) {
                hear_voice(seat, word.voice);
            } else {
                hear_guest(seat, &word);
            }
        }
        if (room.players[seat].here && (!callers[seat].line || (state == ROOM_ENTERED && network_is_past(callers[seat].heard, SILENT_FOR) && !asked)))
            empty_seat(seat);
        all_answered &= !room.players[seat].here || callers[seat].said_here;
    }
    if (state == ROOM_ENTERED && asked && (all_answered || network_is_past(asked, ANSWER_FOR)))
        begin_match();
    if (changed || network_is_past(told, TELL_EVERY)) {
        say_to_guests(&(RoomWord){.kind = WORD_ROOM, .room = room});
        told = now;
        changed = false;
    }
}

void room_remove(int32_t seat) {
    if (!mine || seat <= HOST || seat >= PLAYERS || !callers[seat].line)
        return;
    int32_t place = removed_count < MOST_REMOVED ? removed_count++ : MOST_REMOVED - 1;
    removed[place].visitor = callers[seat].visitor;
    removed[place].host = callers[seat].host;
    copy_plain(removed[place].name, room.players[seat].name, NAME_ROOM);
    say_number(&callers[seat], WORD_REFUSED, REMOVED);
    line_look(callers[seat].line);
    empty_seat(seat);
}

void room_lock(bool locked) { shut = locked; }

// ---- The guest --------------------------------------------------------------------------------------------------------------------------------------------------

static void take_room(const Room *told_room) {
    if (told_room->game != the_game()) {
        end(OTHER_GAME);
        return;
    }
    room = *told_room;
    room.bars = BARS;
    for (int i = 0; i < PLAYERS; i++) {
        room.players[i].is_me = i == me;
        room.players[i].muted = muted[i];
    }
}

static void hear_host(const RoomWord *w) {
    switch (w->kind) {
    case WORD_WELCOME:
        me = w->number;
        break;
    case WORD_REFUSED:
        end((RoomReason)w->number);
        break;
    case WORD_ROOM:
        if (me > HOST && w->room.players[me].here) {
            take_room(&w->room);
            if (state == ROOM_ENTERING)
                state = ROOM_ENTERED;
        }
        break;
    case WORD_SAID:
        keep_chat(w->number, w->text);
        break;
    case WORD_VOICE:
        hear_voice(w->number, w->voice);
        break;
    case WORD_ARE_YOU_THERE:
        say_number(&callers[HOST], WORD_HERE, 0);
        break;
    case WORD_START:
        if (state == ROOM_ENTERED) {
            // Not the door that the host names: his router may have given him another number for it. It is as far from the room's either way.
            match = settings_for((Address){at.host, (uint16_t)(at.port + ROOM_TO_MATCH)}, w->start.code, w->start.me, w->start.players, room.players[me].survivor, w->start.rules);
            memcpy(seat_of_number, w->start.seats, PLAYERS);
            match_waits = true;
            state = ROOM_MATCH;
        }
        break;
    default:
        break;
    }
}

static void step_as_guest(void) {
    Caller *host = &callers[HOST];
    uint64_t now = network_milliseconds();
    if (state == ROOM_ENTERING && !me && host->line && line_look(host->line).state == LINE_OPEN) {
        static uint32_t visitor;
        if (!visitor)
            visitor = chance_number();
        RoomWord hello = {.kind = WORD_HELLO, .visitor = visitor};
        copy_plain(hello.name, my_name, NAME_ROOM);
        copy_plain(hello.password, password, PASSWORD_ROOM);
        say(host, &hello);
        me = -1;                                          // said; the answer gives the seat
    }
    RoomWord word;
    while ((state == ROOM_ENTERING || state == ROOM_ENTERED || state == ROOM_MATCH) && next_word(host, &word))
        hear_host(&word);
    if ((state == ROOM_ENTERED || state == ROOM_MATCH) && network_is_past(told, TELL_EVERY)) {              // so that the host knows that we are there
        say_number(host, WORD_HERE, 0);
        told = now;
    }
    if ((state == ROOM_ENTERING || state == ROOM_ENTERED) && (!host->line || network_is_past(host->heard, SILENT_FOR)))
        end(CONNECTION_LOST);
}

// ---- Both -------------------------------------------------------------------------------------------------------------------------------------------------------

void room_step(void) {
    if (state == ROOM_NONE || state == ROOM_OVER)
        return;
    mine ? step_as_host() : step_as_guest();
}

void room_ready(bool ready) {
    if (mine || state != ROOM_ENTERED)
        return;
    say_number(&callers[HOST], WORD_READY, ready);
}

void room_survivor(int32_t survivor) {
    if (state != ROOM_ENTERED || survivor < 0 || survivor >= SURVIVORS)
        return;
    if (!mine) {
        say_number(&callers[HOST], WORD_SURVIVOR, survivor);
        return;
    }
    room.players[HOST].survivor = (int8_t)free_survivor(survivor, HOST);
    changed = true;
}

void room_say(const char *text) {
    if (state != ROOM_ENTERED)
        return;
    if (mine) {
        keep_chat(HOST, text);
        pass_chat(HOST, text);
        return;
    }
    RoomWord word = {.kind = WORD_CHAT};
    copy_plain(word.text, text, CHAT_ROOM);
    say(&callers[HOST], &word);
}

void room_mute(int32_t seat) {
    if (seat >= 0 && seat < PLAYERS && seat != me)
        room.players[seat].muted = muted[seat] = !muted[seat];
}

bool room_take_match(MatchSettings *settings) {
    if (!match_waits)
        return false;
    match_waits = false;
    *settings = match;
    return true;
}

void room_match_is_over(void) {
    if (state != ROOM_MATCH)
        return;
    state = ROOM_ENTERED;
    for (int i = 0; i < PLAYERS; i++)
        callers[i].heard = network_milliseconds();
    if (mine)
        for (int i = HOST + 1; i < PLAYERS; i++)
            room.players[i].ready = false;
    changed = true;
}
