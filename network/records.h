// What the packets of a match carry: records of the game, each with messages in it (docs/ONLINE.md). The game takes every number in them as
// it comes, some of them as places in its tables. So a record is put together from its pieces here, and looked through, before the game gets it.
//
// Those of both games, which differ in how a person's state, place and hit are written, and in a few kinds (the_game.h says which is played). A record is two bytes, the sender's number in the highest 4 bits and the length in the others, then its messages.
#pragma once

#include "frames.h"

enum { RECORD_MOST = 1026 };         // the longest that is taken; the game never makes one of more than 514 bytes

// The pieces of one player's record that have come so far.
typedef struct RecordParts {
    uint8_t bytes[RECORD_MOST];
    int32_t count;
    bool going_on;                   // a piece came, and the last one has not
} RecordParts;

typedef enum { RECORD_GOES_ON, RECORD_WHOLE, RECORD_BROKEN } RecordState;
RecordState record_add(RecordParts *parts, const uint8_t *frame, int32_t size);

// Whether everything in a whole record is what player `sender` may say in a match of `players`. What only the sender's own edition of the game
// understands is put right on the way: the address of whoever hit somebody becomes the one that the Japanese edition has for him, or nobody's.
bool record_check(uint8_t *record, int32_t size, int sender, int players);

enum { PACKED_MOST = RECORD_MOST + 60 };
// The record as packets again. Answers how many bytes that took; `to` needs room for PACKED_MOST.
int32_t record_pack(const uint8_t *record, int32_t size, int sender, uint8_t *to);

// Looks at everything that comes from the players of one match, packet by packet.
typedef struct Inspector {
    int players;
    RecordParts parts[MOST_PLAYERS];
} Inspector;
enum { INSPECTOR_REFUSES = -1 };
// Answers how many bytes of `to` may go on: 0 while a record is not whole. `to` needs room for PACKED_MOST.
int32_t inspect(Inspector *inspector, int sender, const uint8_t *frame, int32_t size, uint8_t *to);
