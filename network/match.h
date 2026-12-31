// The match this player takes part in: who plays what, and the line to the others. The room's pages fill the settings; the game asks for the rest.
#pragma once

#include "gate.h"
#include "rule_set.h"

typedef struct MatchSettings {
    Address at;                         // where the players meet
    char code[CODE_DIGITS + 1];         // this player's own
    int me, players;                    // number in the match, from 0, and how many there are. Number 0 is the host
    int scenario, file, difficulty;     // the game's own numbers: docs/VALUES.md of the decompilation
    int character, costume, model;      // of this player
    uint8_t rules[RULES_PACKED];        // the host's for everybody, as rules_pack makes them; at a server always 0
} MatchSettings;

typedef enum { MATCH_NONE, MATCH_JOINING, MATCH_READY, MATCH_FAILED } MatchState;

bool match_is_sound(const MatchSettings *settings);             // whether the game knows such a match
bool match_read(const char *text, MatchSettings *settings);    // "HOST:PORT,CODE,ME,PLAYERS,SCENARIO,FILE,DIFFICULTY,CHARACTER", for tests
void match_prepare(const MatchSettings *settings);             // for the next time the player picks NETWORK PLAY
bool match_begin_prepared(void);                               // false when nothing was prepared
void match_begin(const MatchSettings *settings);               // knocks; match_look tells how it goes
MatchState match_look(void);
const char *match_failure(void);                               // why it failed, for the log: no address and no code in it
const MatchSettings *match_settings(void);
Gate *match_gate(void);                                        // NULL unless ready
void match_end(void);
bool match_is_on(void);                      // one is under way, or prepared
