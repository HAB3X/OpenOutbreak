/* The network screens: the game comes here from NETWORK PLAY, and again after a match. Both functions have the names of the original's, which the game
   starts by their address. Our own rooms need nothing of its lobby: a match wants the line, the players' numbers and the record a game starts from. */
#include "common.h"
#include "boot_info.h"
#include "task.h"
#include "port/online/match.h"

enum { THE_LINE = 0 };                    /* the number of a match's line: network/game_calls.c */

extern u8 D_003065C2[];                   /* 1: the game that starts is played online */
extern s16 D_0023BB98;                    /* the makers' checks; 0 in a game that was sold */
extern BootInfo gBootInfo;
void Fade_ResetAll(void);
s32 func_0034B080(s32 scenario);
void clear_frame_callbacks(void);
void go_to_game(void);
void go_to_front_end(void);
void leave_online_session(void);
void Session_GetTimeAndScore(s32 *time, u32 *points);
#ifdef VERSION_F2
s32 MatchPlayer_GetStateByCode(s32 character, s32 isOther);
#define MatchPlayer_GetState(character) MatchPlayer_GetStateByCode(character, 0)
#else
s32 MatchPlayer_GetState(s8 character);
#endif
void LobbyToMcsInit(s8 players, s8 me, char *name);
void LobbyToMcsInitSocket(s32 line);
void *memset(void *to, int value, unsigned int size);

/* What start_game_from_lobby does, with the room's choices in the place of the lobby's. */
static void start_match(void) {
    static char nobody[16];               /* the original reads a number in the name and does nothing with it */

    Fade_ResetAll();
    memset(&gBootInfo, 0, sizeof gBootInfo);
    gBootInfo.scenario = port_match_value(MATCH_SCENARIO);
    gBootInfo.file = func_0034B080(gBootInfo.scenario);       /* its entry in the list of scenarios */
    gBootInfo.difficulty = port_match_value(MATCH_DIFFICULTY);
    gBootInfo.playerCharacter[0] = port_match_value(MATCH_CHARACTER);
    gBootInfo.playerCostume[0] = port_match_value(MATCH_COSTUME);
    gBootInfo.playerModel[0] = port_match_value(MATCH_MODEL);
    LobbyToMcsInit(port_match_value(MATCH_PLAYERS), port_match_value(MATCH_ME), nobody);
    LobbyToMcsInitSocket(THE_LINE);
    clear_frame_callbacks();
    D_003065C2[0] = 1;
    D_0023BB98 = 0;
    go_to_game();
}

void run_front_end_task(Task *t) {
    switch (port_match_look()) {
    case MATCH_JOINING:
        break;
    case MATCH_READY:
        start_match();
        break;
    default:
        port_match_end();
        D_003065C2[0] = 0;
        go_to_front_end();
        break;
    }
}

/* What a server is told of the match (record_battle_result): the game's program with these numbers is still in memory here. */
static void tell_result(void) {
    enum { SURVIVORS = 8 };
    s32 time;
    u32 points;
    u32 through = 0;
    s32 i;

    Session_GetTimeAndScore(&time, &points);
    for (i = 0; i < SURVIVORS; i++) {
        through |= (MatchPlayer_GetState(i) != 0) << i;
    }
    port_match_went(time, points, through);
}

/* After a match: hangs up and goes back to the main menu. */
void dispatch_net_frontend_reentry(Task *t) {
    tell_result();
    leave_online_session();
    port_match_end();
    D_003065C2[0] = 0;
    go_to_front_end();
}
