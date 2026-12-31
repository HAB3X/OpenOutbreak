// Where a server is, from what the player wrote. Fan servers publish a DNS number: the consoles ask there where a name is. So that number is asked for the name that
// the game looks up. When nobody answers, the number is the server itself. The system's own DNS setting is not used for that, and not changed.
//
//   192.0.2.1        a DNS number, or the server: found out by asking
//   192.0.2.1:443    the server, at this door (port)
//   a.example        a name in place of the number, with or without a door; only this is looked up by the system
#pragma once

#include "sockets.h"

enum { PLACE_ROOM = 64 };                    // letters, with the end
typedef enum { PLACE_NONE, PLACE_ASKING, PLACE_FOUND, PLACE_NO } PlaceState;

bool server_place_can_be(const char *text);         // it has one of the forms above
void server_place_find(const char *text, const char *name, uint16_t door);          // begins. `name` is what the game looks up, `door` where the server listens
PlaceState server_place_step(void);                 // carries it on, and never waits
PlaceState server_place_state(void);
Address server_place_found(void);
void server_place_forget(void);

// For the tests: other doors for DNS and server, and only on this computer, where the real ones are not free to use.
void server_place_doors_here(uint16_t dns, uint16_t server);
