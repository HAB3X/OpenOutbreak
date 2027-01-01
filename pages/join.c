// JOIN: at the left the rooms that can be entered, at the right the one that is lit. The third list has the servers that speak as the console's own did.
#include <stddef.h>
#include <stdio.h>

#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "online_parts.h"
#include "../network/finder.h"
#include "../network/server_place.h"
#include "../network/the_game.h"
#include "pages.h"
#include "server_rooms.h"
#include "written_line.h"

enum { MIDDLE_X = 320, KEYS_Y = 420, KEYS_WIDTH = 592 };
enum { LIST_X = 24, LIST_Y = 74, LIST_WIDTH = 298, LINE_HIGH = 38, LINE_APART = 46, VIEW_WIDTH = 58, NAME_X = VIEW_WIDTH + 14, LOCK_X = 64, COUNT_X = 12, SHOWN = 7 };
enum { CARD_X = 334, CARD_Y = 70, CARD_WIDTH = 280, CARD_HEIGHT = 210, UNDER_CARD = 296, FACES_Y = 314, FACE = 64, FACES_APART = 72, NAMES_Y = 390 };

enum { SERVERS = ROOM_LISTS, TABS };                     // after the lists of rooms
static const char *const tabs[TABS] = {"ROOMS", "LOCAL", "SERVERS"};
static int32_t tab, marked, first, lit_for;

// Favourites first, then those that answer; else as the source has them.
static const Server *server_at(int32_t wanted) {
    for (int rank = 0; rank < 4; rank++)
        for (int32_t i = 0; i < rooms_source()->server_count(); i++) {
            const Server *server = rooms_source()->server(i);
            if ((server->favorite ? 0 : 2) + (server->online ? 0 : 1) == rank && !wanted--)
                return server;
        }
    return NULL;
}

// Behind the servers there is a row more, to add one
static int32_t count(void) { return tab == SERVERS ? rooms_source()->server_count() + 1 : rooms_source()->count((RoomList)tab); }
static bool is_to_add(int32_t i) { return tab == SERVERS && i == rooms_source()->server_count(); }

static void go_to_tab(int32_t to) {
    tab = (to + TABS) % TABS;
    marked = first = lit_for = 0;
}

static void open(void) { go_to_tab(rooms_source()->count(LIST_ROOMS) || (rooms_are_real() && (rooms_connected() || rooms_come_in())) ? LIST_ROOMS : LIST_LOCAL); }

static void enter_with(const char *password) {
    rooms_enter(password);
    page_open(PAGE_JOINING);
}

static void enter(const Room *room) {
    if (!room_is_for_us(room)) {
        page_sound(SOUND_OF_GOING_BACK);
        return;
    }
    page_sound(SOUND_OF_CHOOSING);
    if (!rooms_are_real()) {
        room_choose(room);
        page_open(PAGE_JOINING);
        return;
    }
    rooms_want(room);
    if (room->locked)
        written_line_ask(&(WrittenLine){"PASSWORD", "", 19, enter_with, false, NULL});
    else
        enter_with("");
}

static void enter_any(void) {
    for (int list = 0; list < ROOM_LISTS; list++)
        for (int32_t i = 0; i < rooms_source()->count((RoomList)list); i++) {
            const Room *room = rooms_source()->at((RoomList)list, i);
            if (!room->locked && room_is_for_us(room) && room_players(room) < room->places) {
                enter(room);
                return;
            }
        }
}

static void code_written(const char *text) {
    if (rooms_enter_code(text))
        page_open(PAGE_JOINING);
}

// ---- Servers ----------------------------------------------------------------------------------------------------------------------------------------------------

static int32_t place_of(const Server *server) {
    int32_t i = 0;
    while (i < rooms_source()->server_count() && rooms_source()->server(i) != server)
        i++;
    return i;
}

enum { LONGEST_LOGIN = 40 };                 // the console's own line has 14 letters, a server's page may take more
static int32_t chosen_server;
static char id[LONGEST_LOGIN + 1], new_name[28];
static bool goes_there;

static void password_written(const char *password) {
    rooms_connect(chosen_server, id, password);
    goes_there = true;
    page_open(PAGE_JOINING);
}

static void id_written(const char *text) {
    snprintf(id, sizeof id, "%s", text);
    written_line_ask(&(WrittenLine){"PASSWORD", "", LONGEST_LOGIN, password_written, true, "Use a password you use nowhere else."});
}

static void connect(void) {
    if (rooms_has_login(chosen_server) && rooms_connect_again(chosen_server)) {
        goes_there = true;
        page_open(PAGE_JOINING);
    } else {
        written_line_ask(&(WrittenLine){"ID", id, LONGEST_LOGIN, id_written, false, NULL});
    }
}

static void address_written(const char *address) {
    if (!servers_add(new_name, address))
        page_sound(SOUND_OF_GOING_BACK);
}

static void name_written(const char *name) {
    snprintf(new_name, sizeof new_name, "%s", name);
    written_line_ask(&(WrittenLine){"DNS OR IP ADDRESS", "", PLACE_ROOM - 1, address_written, false, NULL});
}

static void press_on_servers(uint16_t buttons) {
    bool adds = buttons & PAD_SELECT || (is_to_add(marked) && buttons & PAD_CIRCLE);
    if (!adds && (is_to_add(marked) || !(buttons & (PAD_TRIANGLE | PAD_SQUARE | PAD_CIRCLE))))
        return;
    chosen_server = adds ? -1 : place_of(server_at(marked));
    bool signs_out = buttons & PAD_SQUARE && !adds && rooms_has_login(chosen_server);      // the first press; the next removes the server
    bool cannot = buttons & PAD_SQUARE && !adds && !signs_out && servers_stays(chosen_server);
    page_sound(cannot ? SOUND_OF_GOING_BACK : SOUND_OF_CHOOSING);
    if (adds) {
        written_line_ask(&(WrittenLine){"SERVER NAME", "", 27, name_written, false, NULL});
    } else {
        if (buttons & PAD_TRIANGLE)
            servers_favorite(chosen_server);
        else if (signs_out)
            rooms_sign_out(chosen_server);
        else if (buttons & PAD_SQUARE)
            servers_remove(chosen_server);
        else
            connect();
    }
}

static void mark(int32_t item) {
    if (item == marked)
        return;
    marked = item;
    lit_for = 0;
    if (marked < first)
        first = marked;
    if (marked >= first + SHOWN)
        first = marked - SHOWN + 1;
    page_sound(SOUND_OF_MOVING);
}

static void press(uint16_t buttons) {
    if (buttons & PAD_CROSS) {
        page_back();
    } else if (buttons & (PAD_L1 | PAD_R1)) {
        go_to_tab(tab + (buttons & PAD_L1 ? -1 : 1));
        page_sound(SOUND_OF_MOVING);
    } else if (buttons & (PAD_UP | PAD_DOWN) && count()) {
        mark((marked + (buttons & PAD_UP ? count() - 1 : 1)) % count());
    } else if (tab == SERVERS && rooms_are_real()) {
        press_on_servers(buttons);
    } else if (buttons & PAD_CIRCLE && count() && tab != SERVERS) {
        enter(rooms_source()->at((RoomList)tab, marked));
    } else if (buttons & PAD_TRIANGLE && tab != SERVERS) {
        enter_any();
    } else if (buttons & PAD_SELECT && tab != SERVERS && rooms_are_real()) {
        page_sound(SOUND_OF_CHOOSING);
        written_line_ask(&(WrittenLine){"CODE OR IP ADDRESS", "", 24, code_written, false, NULL});
    }
}

static void step(void) {
    lit_for++;
    if (goes_there && rooms_connected()) {
        go_to_tab(LIST_ROOMS);
        goes_there = false;
    }
    if (rooms_are_real())
        finder_look();
    if (marked >= count())                       // a room has gone from the list
        marked = count() ? count() - 1 : 0;
    if (first > marked)
        first = marked;
}

// ---- Its parts ------------------------------------------------------------------------------------------------------------------------------------------------------

static Box line_box(int32_t i) { return (Box){LIST_X, (float)(LIST_Y + i * LINE_APART), LIST_WIDTH, LINE_HIGH}; }

static void draw_line_ground(Box b, bool lit) {
    draw_box((Box){b.x + 3, b.y + 3, b.width - 6, b.height - 6}, 0x040818, 0.7f);
    if (lit)
        part_shine((Box){b.x + 4, b.y + 3, b.width - 8, b.height - 6}, 1);
}

static void draw_room_line(const Room *room, Box b, bool lit) {
    float middle = b.y + b.height / 2, right = b.x + b.width;
    char number[8];
    snprintf(number, sizeof number, "%d/%d", (int)room_players(room), room->places);
    draw_line_ground(b, lit);
    bool ours = room_is_for_us(room);
    if (ours)
        scenario_view(room->scenario, (Box){b.x + 4, b.y + 2, VIEW_WIDTH, b.height - 4}, lit ? WHITE : 0x909090, 1);
    else
        draw_words(room->game == FILE_2 ? "File 2" : "File 1", b.x + 4 + VIEW_WIDTH / 2.0f, middle, WORDS_CENTRE, &PLAIN_WORDS, DIM, 1);
    part_frame(b, lit, 1);
    draw_name(room->name, b.x + NAME_X, middle, LIST_WIDTH - NAME_X - LOCK_X - 14, lit ? lit_for : 0, &PLAIN_WORDS, !ours ? DIM : lit ? LIGHT : PALE);
    draw_words(number, right - COUNT_X, middle, WORDS_RIGHT, &PLAIN_WORDS, lit ? LIGHT : DIM, 1);
    if (room->locked)
        lock_sign(right - LOCK_X, middle, 1);
}

static void draw_server_line(const Server *server, Box b, bool lit) {
    float middle = b.y + b.height / 2;
    draw_line_ground(b, lit);
    part_frame(b, lit, 1);
    draw_name(server->name, b.x + 16, middle, LIST_WIDTH - 110, lit ? lit_for : 0, &PLAIN_WORDS, lit ? LIGHT : PALE);
    if (server->tried)
        draw_words(server->online ? "Online" : "Offline", b.x + b.width - 14, middle, WORDS_RIGHT, &PLAIN_WORDS, server->online ? GREEN : DIM, 1);
}

static void draw_add_line(Box b, bool lit) {
    draw_line_ground(b, lit);
    part_frame(b, lit, 1);
    draw_words("+  Add Server", b.x + b.width / 2, b.y + b.height / 2, WORDS_CENTRE, &PLAIN_WORDS, lit ? LIGHT : PALE, 1);
}

// The room that is lit: its scenario, how hard it is, and who is there.
static void draw_room_card(const Room *room) {
    static const WordsLook SMALL = {{.letters = LETTERS_TEXT, .colour = {0xFF, 0xFF, 0xFF, 0x80}, .edge = {0x04, 0x04, 0x10, 0x60}}, 0.75f};
    scenario_card(room->scenario, (Box){CARD_X, CARD_Y, CARD_WIDTH, CARD_HEIGHT}, WHITE, 1);
    draw_words(room_difficulty(room), CARD_X + 6, UNDER_CARD, WORDS_LEFT, &PLAIN_WORDS, LIGHT, 1);
    connection_bars(room->bars, CARD_X + CARD_WIDTH - 24, UNDER_CARD + 8, 1);
    for (int32_t i = 0; i < room->places; i++) {
        const RoomPlayer *p = &room->players[i];
        Box face = {(float)(CARD_X + i * FACES_APART), FACES_Y, FACE, FACE};
        survivor_face(p->here ? p->survivor : NOBODY, face, false, 1);
        if (p->here)
            draw_fitted(p->name, face.x + FACE / 2.0f, NAMES_Y, FACES_APART - 6, WORDS_CENTRE, &SMALL, PALE);
    }
}

static void draw_server_card(const Server *server) {
    server_card(server->online, (Box){CARD_X, CARD_Y, CARD_WIDTH, CARD_HEIGHT});
    draw_fitted(server->name, CARD_X + CARD_WIDTH / 2, UNDER_CARD + 6, CARD_WIDTH, WORDS_CENTRE, &HEADING_WORDS, LIGHT);
}

static void draw(void) {
    static const KeyHint of_rooms[] = {{"{circle} Join", PAD_CIRCLE}, {"{triangle} Quick Join", PAD_TRIANGLE}, {"{select} Code or IP", PAD_SELECT}, {"{cross} Back", PAD_CROSS}},
                         to_add[] = {{"{circle} Add", PAD_CIRCLE}, {"{cross} Back", PAD_CROSS}};
    bool signs_out = tab == SERVERS && !is_to_add(marked) && rooms_are_real() && rooms_has_login(place_of(server_at(marked)));
    const KeyHint of_servers[] = {{"{circle} Connect", PAD_CIRCLE}, {"{triangle} Favorite", PAD_TRIANGLE}, {"{select} Add", PAD_SELECT},
                                  {signs_out ? "{pages:square} Sign Out" : "{pages:square} Remove", PAD_SQUARE}, {"{cross} Back", PAD_CROSS}};
    const Room *room = tab != SERVERS && count() ? rooms_source()->at((RoomList)tab, marked) : NULL;
    online_backdrop(room && room_is_for_us(room) ? room->scenario : THE_TITLE);
    part_tabs(tabs, TABS, tab);
    for (int32_t i = first; i < first + SHOWN && i < count(); i++) {
        if (is_to_add(i))
            draw_add_line(line_box(i - first), i == marked);
        else if (tab == SERVERS)
            draw_server_line(server_at(i), line_box(i - first), i == marked);
        else
            draw_room_line(rooms_source()->at((RoomList)tab, i), line_box(i - first), i == marked);
    }
    if (room && room_is_for_us(room))
        draw_room_card(room);
    else if (room)
        server_card(false, (Box){CARD_X, CARD_Y, CARD_WIDTH, CARD_HEIGHT});
    else if (tab == SERVERS && !is_to_add(marked))
        draw_server_card(server_at(marked));
    else if (tab != SERVERS)
        draw_words("No Rooms Found", MIDDLE_X, 224, WORDS_CENTRE, &HEADING_WORDS, PALE, 1);
    if (is_to_add(marked))
        part_keys(to_add, COUNT(to_add), MIDDLE_X, KEYS_Y, KEYS_WIDTH);
    else if (tab == SERVERS)
        part_keys(of_servers, COUNT(of_servers), MIDDLE_X, KEYS_Y, KEYS_WIDTH);
    else
        part_keys(of_rooms, COUNT(of_rooms), MIDDLE_X, KEYS_Y, KEYS_WIDTH);
}

static void places(void) {
    part_tabs_places(tabs, TABS, tab);
    for (int32_t i = first; i < first + SHOWN && i < count(); i++) {
        Box box = line_box(i - first);
        page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, PAD_CIRCLE, 1);
    }
}

const Page join_page = {"join", MODE_PAGES, open, press, step, draw, places, mark, NULL};
