// ROOM: who is here, as four cards side by side, under the scenario's picture. The chat is one line until somebody writes.
#include <stddef.h>
#include <stdio.h>

#include "../network/room_code.h"
#include "../platform/port.h"
#include "../platform/voice_chat.h"
#include "../port/menus/pointer.h"
#include "online_parts.h"
#include "pages.h"
#include "question.h"
#include "rules.h"
#include "voice_signs.h"
#include "written_line.h"

enum { MIDDLE_X = 320, KEYS_Y = 420, LEFT = 32, WIDTH = 576, BAND_Y = 24, BAND_HEIGHT = 84 };
enum { CARD_Y = 122, CARD_WIDTH = 138, CARD_APART = 146, CARD_HEIGHT = 230, FACE_HEIGHT = 170, CHAT_Y = 364, CHAT_HEIGHT = 28 };
static const WordsLook BIG = {{.letters = LETTERS_WIDE, .colour = {0xFF, 0xFF, 0xFF, 0x80}, .edge = {0x30, 0x20, 0xC8, 0x80}}, 1.3f};

static const Room *room;
static int32_t marked;
static bool found_myself;                    // who is in the room comes a moment after it

static void open(void) {
    room = rooms_are_real() && rooms_now() ? rooms_now() : room_chosen();
    marked = 0;
    found_myself = false;
}

static const RoomPlayer *myself(void) {
    for (int i = 0; i < PLAYERS; i++)
        if (room->players[i].is_me)
            return &room->players[i];
    return NULL;
}

static void say_no_way_in(void);
static void step(void) {
    if (!rooms_are_real())
        return;
    say_no_way_in();
    if (rooms_begin_match()) {
        pages_leave(PAGES_MATCH);
        return;
    }
    RoomAnswer answer = rooms_answer();
    if (answer == ANSWER_CONNECTED)              // left a server's room
        page_back();
    else if (answer == ANSWER_NO)
        page_replace(PAGE_JOINING);              // it says why
    else if (rooms_now())
        room = rooms_now();
    for (int32_t i = 0; i < PLAYERS && !found_myself; i++)
        if (room->players[i].is_me)
            marked = i, found_myself = true;
}

static void mark(int32_t item) {
    if (question_is_up()) {
        question_mark(item);
        return;
    }
    if (item != marked)
        page_sound(SOUND_OF_MOVING);
    marked = item;
}

static void removed(bool yes) {
    if (yes)
        rooms_remove(marked);
}
static const Question remove_him = {"Remove this player?", NULL, "Yes", "No", 0, false, removed};

static bool has_rules(void) {
    RuleSet set;
    return rules_unpack(room->rules, &set) && !rules_are_normal(&set);
}

static bool said_no_way_in;
static void understood(bool yes) { (void)yes; }
static void say_no_way_in(void) {
    static char ports[64];
    static const Question closed = {ports, "Players in your home network can join.", "OK", "Back", 0, true, understood},
                          blocked = {"Your internet provider blocks incoming players.", "Players in your home network can join.", "OK", "Back", 0, true, understood};
    WayIn way = rooms_way_in();
    if (way == WAY_OPENING)
        said_no_way_in = false;
    if ((way != WAY_CLOSED && way != WAY_BLOCKED) || said_no_way_in || question_is_up() || written_line_is_up())
        return;
    said_no_way_in = true;
    snprintf(ports, sizeof ports, "Open TCP ports %d and %d on your router.", (int)rooms_door(), (int)rooms_match_door());
    question_ask(way == WAY_CLOSED ? &closed : &blocked);
}

static int32_t next_free(int32_t survivor) {
    for (int32_t k = 0; k < SURVIVORS; k++) {
        survivor = (survivor + 1) % SURVIVORS;
        bool taken = false;
        for (int32_t i = 0; i < PLAYERS; i++)
            taken |= room->players[i].here && !room->players[i].is_me && room->players[i].survivor == survivor;
        if (!taken)
            break;
    }
    return survivor;
}

// What keeps the host's match from beginning; NULL: nothing
static const char *waits_for(void) {
    int32_t here = 0;
    bool all_ready = true;
    for (int32_t i = 0; i < PLAYERS; i++) {
        here += room->players[i].here;
        all_ready &= !room->players[i].here || room->players[i].is_me || room->players[i].ready;
    }
    return here < 2 ? "Waiting for Players" : all_ready ? NULL : "Not Everyone Is Ready";
}

static void press(uint16_t buttons) {
    if (question_is_up()) {
        question_press(buttons);
        return;
    }
    const RoomPlayer *me = myself();
    if (buttons & PAD_SQUARE && has_rules()) {
        RuleSet set;
        rules_unpack(room->rules, &set);
        page_sound(SOUND_OF_CHOOSING);
        rules_to_look_at(room->scenario, &set, room->difficulty);
        page_open(PAGE_RULES);
        return;
    }
    if (buttons & PAD_CROSS) {
        if (rooms_are_real())
            rooms_leave();
        if (!rooms_are_real() || rooms_answer() != ANSWER_IN)            // a server is told first
            page_back();
        return;
    }
    if (buttons & (PAD_LEFT | PAD_RIGHT))
        mark((marked + (buttons & PAD_LEFT ? PLAYERS - 1 : 1)) % PLAYERS);
    if (!rooms_are_real() || !me)
        return;
    bool another = room->players[marked].here && !room->players[marked].is_me;
    if (buttons & PAD_R1 && another && rooms_can_remove()) {
        page_sound(SOUND_OF_CHOOSING);
        rooms_mute(marked);
        return;
    }
    if (buttons & PAD_CIRCLE && another) {
        page_sound(SOUND_OF_CHOOSING);
        if (rooms_can_remove())
            question_ask(&remove_him);
        else
            rooms_mute(marked);
    } else if (buttons & (PAD_CIRCLE | PAD_START) && rooms_mine() && waits_for()) {
        page_sound(SOUND_OF_GOING_BACK);
    } else if (buttons & (PAD_CIRCLE | PAD_START)) {
        page_sound(SOUND_OF_CHOOSING);
        rooms_mine() ? rooms_start() : rooms_ready(!me->ready);
    } else if (buttons & PAD_SELECT) {
        page_sound(SOUND_OF_MOVING);
        rooms_survivor(next_free(me->survivor));
    } else if (buttons & PAD_TRIANGLE) {
        page_sound(SOUND_OF_CHOOSING);
        written_line_ask(&(WrittenLine){"CHAT", "", 79, rooms_say, false, NULL});
    }
}

static void draw_player(const RoomPlayer *p, Box b, bool open_place, bool lit, bool speaks) {
    enum { SEEN = 160 };
    static const int16_t middle_of[SURVIVORS] = {134, 152, 108, 136, 146, 105, 116, 126};       // of the head in each portrait
    draw_box((Box){b.x + 3, b.y + 3, b.width - 6, b.height - 6}, 0x040818, p->here ? 0.9f : 0.5f);
    if (p->here && p->survivor >= 0) {
        int32_t left = middle_of[p->survivor] - SEEN / 2;
        left = left < 0 ? 0 : left + SEEN > 256 ? 256 - SEEN : left;
        DiscPiece portrait = {"select.tex", (int16_t)(7 + p->survivor), (int16_t)left, 0, SEEN, SEEN * FACE_HEIGHT / (CARD_WIDTH - 6)};
        Box face = {b.x + 3, b.y + 3, b.width - 6, FACE_HEIGHT};
        draw_blend(face, 0x20306C, 1, 0x0C1230, 1);
        draw_piece(&portrait, face, WHITE, 1, TURNED_NOT);
        draw_fitted(p->name, b.x + b.width / 2, b.y + FACE_HEIGHT + 18, b.width - 12, WORDS_CENTRE, &PLAIN_WORDS, LIGHT);
        if (speaks)
            voice_sign(b.x + b.width - 18, b.y + FACE_HEIGHT - 8);
        draw_words(p->muted ? "Muted" : p->ready ? "Ready" : "Choosing", b.x + b.width / 2, b.y + FACE_HEIGHT + 42, WORDS_CENTRE, &PLAIN_WORDS, p->ready ? GREEN : DIM, 1);
    } else {
        draw_words(open_place ? "Open" : "Closed", b.x + b.width / 2, b.y + b.height / 2, WORDS_CENTRE, &PLAIN_WORDS, DIM, 1);
    }
    part_frame(b, lit, p->here ? 1 : 0.6f);
    if (p->is_host) {
        part_plate((Box){b.x + 8, b.y - 10, 64, 22}, WHITE, 1);
        draw_words("HOST", b.x + 40, b.y + 1, WORDS_CENTRE, &PLAIN_WORDS, LIGHT, 1);
    }
}

// The host's address on the internet, for friends who would rather type that than the code, which holds the same.
static bool write_address(char *text, size_t size) {
    Address at;
    if (!room_code_read(room_code(), &at))
        return false;
    int length = snprintf(text, size, "IP %u.%u.%u.%u", at.host >> 24, at.host >> 16 & 255, at.host >> 8 & 255, at.host & 255);
    if (at.port != FIRST_DOOR)
        snprintf(text + length, size - (size_t)length, ":%u", at.port);
    return true;
}

static void draw(void) {
    const RoomPlayer *me = myself();
    bool real = rooms_are_real(), host = !real || rooms_mine(), another = room->players[marked].here && !room->players[marked].is_me && real;
    const char *does = another ? (rooms_can_remove() ? "{circle} Remove" : room->players[marked].muted ? "{circle} Unmute" : "{circle} Mute") : host ? (real && waits_for() ? waits_for() : "{circle} Start") : me && me->ready ? "{circle} Not Ready" : "{circle} Ready";
    KeyHint keys[6] = {{does, PAD_CIRCLE}, {"{select} Character", PAD_SELECT}, {"{triangle} Chat", PAD_TRIANGLE}};
    int32_t key_count = 3;
    if (another && rooms_can_remove())
        keys[key_count++] = (KeyHint){room->players[marked].muted ? "{pages:r1} Unmute" : "{pages:r1} Mute", PAD_R1};
    if (has_rules())
        keys[key_count++] = (KeyHint){"{pages:square} Rules", PAD_SQUARE};
    keys[key_count++] = (KeyHint){"{cross} Leave", PAD_CROSS};
    online_backdrop(room->scenario);
    if (question_is_up()) {
        question_draw();
        return;
    }
    Box band = {LEFT, BAND_Y, WIDTH, BAND_HEIGHT};
    Box inside = {band.x + 3, band.y + 3, band.width - 6, band.height - 6};
    scenario_view(room->scenario, inside, WHITE, 1);
    draw_blend((Box){inside.x, inside.y, inside.width * 0.7f, inside.height}, 0x040818, 0.9f, 0x040818, 0);
    if (real && room_code()[0])                  // the code has to be read out: nothing bright behind it
        draw_blend((Box){inside.x + inside.width * 0.5f, inside.y, inside.width * 0.5f, inside.height}, 0x040818, 0, 0x040818, 0.95f);
    part_frame(band, false, 1);
    enum { BETWEEN = 16 };
    bool has_code = real && room_code()[0];
    float right_of_name = has_code ? LEFT + WIDTH - 130 - words_width("Code", &PLAIN_WORDS) - BETWEEN : LEFT + WIDTH - 20;
    draw_fitted(room->name, LEFT + 20, BAND_Y + 30, right_of_name - LEFT - 20, WORDS_LEFT, &BIG, LIGHT);
    if (has_code) {
        draw_words("Code", LEFT + WIDTH - 130, BAND_Y + 30, WORDS_RIGHT, &PLAIN_WORDS, PALE, 1);
        draw_words(room_code(), LEFT + WIDTH - 20, BAND_Y + 30, WORDS_RIGHT, &PLAIN_WORDS, LIGHT, 1);
    }
    static const char *const ways[] = {"", "Opening Router", "Internet Open", "Home Only", "Home Only"};
    WayIn way = real ? rooms_way_in() : WAY_NOT_ASKED;
    char address[32];
    const char *shown_way = way == WAY_OPEN && write_address(address, sizeof address) ? address : ways[way];
    float right_of_scenario = LEFT + WIDTH - 130 - words_width(shown_way, &PLAIN_WORDS) - BETWEEN;
    draw_fitted(scenario_name(room->scenario), LEFT + 20, BAND_Y + 60, right_of_scenario - LEFT - 20, WORDS_LEFT, &PLAIN_WORDS, PALE);
    draw_words(shown_way, LEFT + WIDTH - 130, BAND_Y + 60, WORDS_RIGHT, &PLAIN_WORDS, way == WAY_OPEN ? GREEN : PALE, 1);
    draw_words(room_difficulty(room), LEFT + WIDTH - 20, BAND_Y + 60, WORDS_RIGHT, &PLAIN_WORDS, LIGHT, 1);
    for (int32_t i = 0; i < PLAYERS; i++)
        draw_player(&room->players[i], (Box){(float)(LEFT + i * CARD_APART), CARD_Y, CARD_WIDTH, CARD_HEIGHT}, i < room->places, i == marked, real && voice_chat_speaks(i));
    Box chat = {LEFT, CHAT_Y, WIDTH, CHAT_HEIGHT};
    part_box(chat, 1);
    RoomWords line = {"tofu_4th", "on my way, one minute"};
    if (!real || rooms_words(&line)) {
        enum { MOST_OF_NAME = 200 };
        float name = words_width(line.name, &PLAIN_WORDS);
        name = name < MOST_OF_NAME ? name : MOST_OF_NAME;
        draw_fitted(line.name, chat.x + 14, chat.y + 14, name, WORDS_LEFT, &PLAIN_WORDS, 0x8FA8FF);
        draw_name(line.text, chat.x + 28 + name, chat.y + 14, WIDTH - 42 - name, 0, &PLAIN_WORDS, PALE);
    }
    part_keys(keys, key_count, MIDDLE_X, KEYS_Y, 592);
}

static void places(void) {
    if (question_is_up()) {
        question_places();
        return;
    }
    for (int32_t i = 0; i < PLAYERS; i++)
        page_place(i, (float)(LEFT + i * CARD_APART), CARD_Y, CARD_WIDTH, CARD_HEIGHT, POINT_ROW, 0, 1);
}

const Page room_page = {"room", MODE_PAGES, open, press, step, draw, places, mark, NULL};
