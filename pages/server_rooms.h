// The servers a player knows, and being at one of them: login, its lobby, its rooms. The pages ask for all this through pages/rooms.h.
#pragma once

#include "../network/our_room.h"
#include "rooms.h"

int32_t servers_count(void);
const Server *servers_at(int32_t i);
bool servers_add(const char *name, const char *address);         // a DNS number, an address or a name. False when it is none, or there are too many
void servers_remove(int32_t i);
bool servers_stays(int32_t i);                // it is there from the start and cannot be removed
void servers_favorite(int32_t i);

void server_connect(int32_t i, const char *id, const char *password);
bool server_has_login(int32_t i);             // the player's login there is kept (platform/kept_login.h)
bool server_connect_again(int32_t i);        // with that one. False when it cannot be had
void server_sign_out(int32_t i);             // it is kept no longer
void server_leave(void);
void server_step(void);
bool server_is_there(void);                  // the player is in its lobby
RoomAnswer server_answer(void);              // ANSWER_CONNECTED once the lobby is reached
const char *server_why_not(void);
// Nobody vouches for the server but itself. The player sees its fingerprint and may trust it: then the login goes on. To trust another
// key later, he has to remove the server and add it anew.
ServerKey server_key(char letters[20]);      // "1A2B 3C4D 5E6F 7081", the fingerprint's beginning
void server_trust(void);
bool server_wrong_password(void);            // of a room there
bool server_come_back(void);                 // after a match: into the lobby again, with the same login. False when no server was left for it
