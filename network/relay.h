// The middle of a match on this computer: the players' lines meet here, and what one says goes to all the others. It has a thread of its own, so
// that it goes on while the host's game loads a room.
#pragma once

#include "frames.h"
#include "sockets.h"

typedef struct RelaySettings {
    Address at;                                       // where players come in; port 0: any free one
    int players;                                      // 2 to 4
    char codes[MOST_PLAYERS][CODE_DIGITS + 1];        // each player's own, eight digits; the place in the list is the player's number
    const char *keep;                                 // writes every packet that comes to this file, a line each: who, then its bytes. For tests
} RelaySettings;

bool relay_read(const char *text, RelaySettings *settings);      // "HOST:PORT,CODE,CODE", for tests

typedef struct Relay Relay;
Relay *relay_open(RelaySettings *settings);           // writes the port back; NULL when the place cannot be had
void relay_close(Relay *relay);                       // hangs up on everybody

typedef struct RelayCounts {
    int here;                                         // players on the line now
    uint32_t passed_on, refused;                      // packets
} RelayCounts;
RelayCounts relay_counts(Relay *relay);
