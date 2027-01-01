// The lobby of a server that speaks the Japanese way, for the game that is played: come in, see the rooms, enter or make one, and hear when the match begins. It asks one
// question at a time, as the console does, and never waits: lobby_step carries it on, once a step of the game.
#pragma once

#include "lobby_words.h"
#include "match.h"
#include "our_room.h"

typedef enum { LOBBY_NONE, LOBBY_ENTERING, LOBBY_INSIDE, LOBBY_IN_ROOM, LOBBY_MATCH, LOBBY_OVER } LobbyState;

typedef struct LobbyVisit {
    Address at;
    char session[SESSION_DIGITS + 1];        // what the server's login page gave; it is this player's code in a match too
    char name[NAME_ROOM];
    int32_t survivor;
} LobbyVisit;

void lobby_open(const LobbyVisit *visit);
void lobby_close(void);
void lobby_step(void);
LobbyState lobby_state(void);
RoomReason lobby_reason(void);               // why it is OVER, or why the last room could not be entered
const char *lobby_story(void);               // when OVER: where it stopped, for the log

int32_t lobby_count(void);                   // rooms that somebody has made
const Room *lobby_room(int32_t i);
void lobby_enter(int32_t i, const char *password);
void lobby_make(const RoomWishes *wishes);
void lobby_leave(void);                      // the room; back to the list

const Room *lobby_room_now(void);            // the one the player is in, else NULL
bool lobby_is_host(void);
bool lobby_is_busy(void);                    // entering or making a room is under way
void lobby_survivor(int32_t survivor);       // whom the player plays
void lobby_ready(bool ready);
void lobby_mute(int32_t seat);               // here only
void lobby_start(void);
void lobby_say(const char *text);
const ChatLine *lobby_chat(int32_t back);
bool lobby_take_match(MatchSettings *match); // once, when it begins
// How it went, from the game: time in frames (0: not cleared), points, and a bit for each survivor who came through. The server hears it at the next login.
void lobby_match_went(uint32_t time, uint32_t points, uint32_t came_through);
