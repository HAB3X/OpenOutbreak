// What is known of a room: what the pages show, and what a host tells everybody. Plain letters only, and every number is a place in one of these lists.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "rule_set.h"

// In the order of each game's own list. File 2's begins with the training, which one plays alone and which is not here.
typedef enum Scenario { OUTBREAK, BELOW_FREEZING_POINT, THE_HIVE, HELLFIRE, DECISIONS_DECISIONS, SCENARIOS_OF_FILE_1 } Scenario;
typedef enum ScenarioOfFile2 {
    WILD_THINGS, UNDERBELLY, FLASHBACK, DESPERATE_TIMES, END_OF_THE_ROAD, ELIMINATION_1, ELIMINATION_2, ELIMINATION_3, SHOWDOWN_1, SHOWDOWN_2, SHOWDOWN_3, SCENARIOS_OF_FILE_2
} ScenarioOfFile2;
enum { MOST_SCENARIOS = SCENARIOS_OF_FILE_2 };
typedef enum Survivor { NOBODY = -1, KEVIN, MARK, JIM, GEORGE, DAVID, ALYSSA, YOKO, CINDY, SURVIVORS } Survivor;
typedef enum Difficulty { EASY, NORMAL, HARD, VERY_HARD, DIFFICULTIES } Difficulty;
enum { PLAYERS = 4, BARS = 4 };

typedef struct RoomPlayer {
    char name[20];
    int8_t survivor;                         // Survivor; NOBODY for one who still chooses
    bool here, ready, is_host, is_me, muted;
} RoomPlayer;

typedef struct Room {
    char name[28];
    int8_t scenario, difficulty;
    int8_t places;                           // how many may play, 2 to PLAYERS
    int8_t bars;                             // how good the connection is, 0 to BARS
    bool locked;                             // it asks for a password
    RoomPlayer players[PLAYERS];
    uint8_t rules[RULES_PACKED];             // the host's, as rules_pack makes them; all 0: the difficulty's own
    int8_t game;                             // FILE_1 or FILE_2 (the_game.h); 0: the one that is played here
    bool voices;                             // the host lets the players talk to each other
} Room;

int32_t room_players(const Room *room);      // how many are in it
