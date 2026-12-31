// The room before a match, on this computer: as its host, or as a guest in somebody else's. Everything here begins something and comes back at once;
// room_step, once a step of the game, carries it on. The host decides, and tells everybody how the room is; a guest only says what he wants.
#pragma once

#include "match.h"
#include "room_words.h"
#include "sockets.h"

typedef enum RoomState { ROOM_NONE, ROOM_ENTERING, ROOM_ENTERED, ROOM_MATCH, ROOM_OVER } RoomState;      // MATCH: it has begun; room_take_match has it

typedef struct RoomWishes {
    char name[28], password[PASSWORD_ROOM];      // no password: ""
    int32_t scenario, difficulty, places;
    uint8_t rules[RULES_PACKED];                 // as rules_pack makes them
    bool voices;                                 // the players can talk to each other
    bool seen;                                   // it is found in the player's own network; else only who has its code comes in
    bool from_the_internet;                      // the router is asked to let players through (router.h)
} RoomWishes;

bool room_host(const RoomWishes *wishes, const char *player, int32_t survivor);       // false when no door is free
void room_enter(Address at, const char *password, const char *player);
void room_leave(void);                            // a host's room is closed for everybody
void room_step(void);

RoomState room_state(void);
RoomReason room_reason(void);                     // why it is OVER
const Room *room_now(void);                       // NULL unless ENTERED
bool room_is_mine(void);                          // this computer is the host
Address room_address(void);                       // of a room of ours, for its code: as the internet sees it once the router has opened

void room_ready(bool ready);
void room_survivor(int32_t survivor);
void room_say(const char *text);
void room_mute(int32_t seat);                     // here only: what he writes is not shown, and he is not heard
// For the host. A match begins when two are there and all are ready.
bool room_can_start(void);
void room_start(void);
void room_remove(int32_t seat);
void room_lock(bool locked);                      // nobody else comes in

// Voices go over the line of the room, before the match and in it, so the match's own packets never wait for them. A line that is behind gets none.
void room_speak(const uint8_t packet[VOICE_PACKET]);
bool room_heard(int32_t *seat, uint8_t packet[VOICE_PACKET]);        // the next one that came; false when there is none
int32_t room_my_seat(void);
int32_t room_seat_of(int32_t number);             // of a player of the match, by his number in it

typedef struct ChatLine {
    char name[NAME_ROOM], text[CHAT_ROOM];
} ChatLine;
const ChatLine *room_chat(int32_t back);          // 0: the last line; NULL when there is none so far back

bool room_take_match(MatchSettings *settings);    // once after it has begun
void room_match_is_over(void);                    // back in the room, if it still stands
