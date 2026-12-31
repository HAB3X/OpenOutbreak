// Rooms in the player's own network, found by themselves: a question to everybody there, and each host answers with how his room is.
#pragma once

#include "room_facts.h"
#include "sockets.h"

void finder_look(void);                                  // once a step while somebody looks for rooms
void finder_stop(void);
int32_t finder_count(void);
const Room *finder_room(int32_t i);                      // stays as it is until the next step
// The place in the home's network of a room that the internet sees at `outside`: not every router leads somebody at home out and in again.
bool finder_at_home(Address outside, Address *at);
bool finder_address(const Room *room, Address *at);      // of a room that finder_room gave

void finder_answer(const Room *room, uint16_t door, Address outside);     // once a step while a room of ours is open
void finder_answer_no_more(void);
