// What stands between a match's line and the game. The game believes everything it is sent; here each packet is looked at first, and what is not
// sound never reaches it.
#pragma once

#include "lines.h"
#include "records.h"

// The game keeps 4,096 bytes for each player and ends the match when they are full. So in one step of the game it is given so much of one player at most;
// the rest waits for the next step. In its fullest second the game itself sent 608 bytes and 23 packets, over 30 steps.
enum { GATE_ROOM = 4096, STEP_BYTES = 1400, STEP_PACKETS = 24 };

typedef struct Gate {
    Line *line;
    int me;                          // our player's number
    Inspector inspector;
    bool blocked;                    // what comes can no longer be cut into packets: the line is of no use
    uint32_t refused;                // packets that were dropped
    int32_t step_bytes[MOST_PLAYERS], step_packets[MOST_PLAYERS];    // that the game was given in this step
    int32_t count;                   // sound bytes the game has not taken yet
    uint8_t sound[GATE_ROOM];
} Gate;

void gate_open(Gate *gate, Line *line, int me, int players);
void gate_next_step(Gate *gate);                                // a new step of the game has begun
LineReport gate_look(Gate *gate);                               // like line_look, with only the sound bytes counted
int32_t gate_receive(Gate *gate, void *to, int32_t most);
