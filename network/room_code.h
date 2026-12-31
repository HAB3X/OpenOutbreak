// A room's code: the host's address and door in eight letters that can be read out. It needs no server; whoever has it can knock.
#pragma once

#include "sockets.h"

enum { ROOM_CODE = 8, FIRST_DOOR = 8690, DOORS = 4 };     // a host takes the first of these doors that is free
enum { ROOM_TO_MATCH = DOORS };                         // the match's door is always so many further, so that a router can open both beforehand
// Writes ROOM_CODE letters and the end. The door has to be one of the four.
void room_code_write(Address at, char *code);
// Reads a code, or "192.168.1.20", or the same with ":8690". Small letters and spaces do not matter. False when it is none of these.
bool room_code_read(const char *text, Address *at);
