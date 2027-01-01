// The rooms that the online pages show, whoever finds them. A page asks a source and knows nothing of servers or addresses.
#pragma once

#include "../network/room_facts.h"

typedef enum { KEY_FINE, KEY_NEW, KEY_CHANGED } ServerKey;       // CHANGED: the player has trusted another key there, and this one is not taken

typedef enum RoomList { LIST_ROOMS, LIST_LOCAL, ROOM_LISTS } RoomList;

// A server that speaks as the console's own did, with its login and lobby.
typedef struct Server {
    char name[28];
    bool tried, online, favorite;            // whether it answers is only known once it was tried
} Server;

typedef struct RoomSource {
    int32_t (*count)(RoomList list);
    const Room *(*at)(RoomList list, int32_t i);
    int32_t (*server_count)(void);
    const Server *(*server)(int32_t i);
} RoomSource;

const char *scenario_name(int32_t scenario);         // of the game that is played here
bool room_is_for_us(const Room *room);               // and not for the other game
extern const char *const survivor_names[SURVIVORS], *const difficulty_names[DIFFICULTIES];
const char *room_difficulty(const Room *room);       // "Custom" when the host has rules of his own
// The room that the player joins or is in.
void room_choose(const Room *room);
const Room *room_chosen(void);

// Which of the two the pages show. Lists of events that open a page by its name see made-up rooms; NETWORK PLAY shows the real ones.
void rooms_use(const RoomSource *source);
const RoomSource *rooms_source(void);
bool rooms_are_real(void);
extern const RoomSource real_rooms;          // pages/real_rooms.c

// What the pages ask for, of a real room. How it goes on is asked each step: rooms_answer.
typedef enum RoomAnswer { ANSWER_NONE, ANSWER_WAIT, ANSWER_CONNECTED, ANSWER_IN, ANSWER_MATCH, ANSWER_NO } RoomAnswer;
RoomAnswer rooms_answer(void);
const char *rooms_why_not(void);             // the words for the plate
void rooms_want(const Room *room);           // the one to enter; the list may change afterwards
void rooms_enter(const char *password);
bool rooms_enter_code(const char *text);     // false when it is neither a code nor an address
bool rooms_is_final(void);                   // trying the same again leads nowhere: put out by the host, or a login that has to be typed again
bool rooms_wrong_password(void);             // that is why not
bool rooms_gave_password(void);              // one was given the last time
void rooms_enter_again(const char *password);        // NULL: the same as before
// HERE: in the home's network. FROM_THE_INTERNET: there too, and the router lets players through to this computer. BY_CODE: in no list, and no router is asked.
typedef enum SeenBy { SEEN_HERE, SEEN_FROM_THE_INTERNET, SEEN_BY_CODE, SEEN_AT_SERVER } SeenBy;
bool rooms_open(int32_t scenario, int32_t difficulty, int32_t places, const char *password, SeenBy seen, bool voices, const RuleSet *rules);
void rooms_connect(int32_t server, const char *id, const char *password);
ServerKey rooms_server_key(char letters[20]);         // the server is safe to talk to, but only vouches for itself
void rooms_trust_server(void);
bool rooms_come_in(void);                    // on the way into a server's lobby
bool rooms_has_login(int32_t server);        // it needs no ID and password
bool rooms_connect_again(int32_t server);    // with the login that is kept
void rooms_sign_out(int32_t server);
bool rooms_connected(void);                  // the player is at a server; its rooms are LIST_ROOMS
// In the room, whichever kind it is.
const Room *rooms_now(void);
bool rooms_mine(void);
bool rooms_can_remove(void);                 // a server's room knows no removing
void rooms_ready(bool ready);
void rooms_survivor(int32_t survivor);
void rooms_start(void);
void rooms_say(const char *text);
void rooms_remove(int32_t seat);
void rooms_mute(int32_t seat);
typedef struct RoomWords { const char *name, *text; } RoomWords;
bool rooms_words(RoomWords *last);           // the last line of the chat
bool rooms_come_back(void);                  // after a match at a server
void rooms_leave(void);
void rooms_leave_all(void);                  // the room and the server: nothing listens or is connected any more
bool room_is_open(void);                     // the player is in one
bool room_all_ready(void);                   // two or more, and nobody still chooses
const char *room_code(void);                 // of the player's own room, else ""; also "" while the router is asked
typedef enum WayIn { WAY_NOT_ASKED, WAY_OPENING, WAY_OPEN, WAY_CLOSED, WAY_BLOCKED } WayIn;          // BLOCKED: by the provider, behind the router
WayIn rooms_way_in(void);                    // how it went with the router
int32_t rooms_door(void);                    // the two ports that a player can open himself
int32_t rooms_match_door(void);
bool rooms_begin_match(void);                // once, when the match has begun: the game is to go there

extern const RoomSource made_up_rooms;       // for looking at the pages, and for tests
