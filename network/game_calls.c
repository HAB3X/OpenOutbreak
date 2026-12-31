// The game's calls to its network library, answered with a match's line. The library itself (AVE-TCP) ran on the console's second processor; what each
// call answered there is in the decompilation, src/online/connection. The game has one line, and its number is always the same.
#include "../platform/port.h"
#include "lobby.h"
#include "match.h"
#include "our_room.h"

#include <stddef.h>

enum { THE_LINE = 0, DONE = 0, FAILED = -0x21 };       // the library's own answer when a call failed
enum { STATE_OPENING = 2, STATE_OPEN = 4, STATE_ENDED = 5, STATE_NONE = -1, MOST_ROOM = 0x7FFF };

static Gate *gate_of(int32_t number) { return number == THE_LINE ? match_gate() : NULL; }

static void write_short(uint32_t address, int32_t value) { *(uint16_t *)game_pointer(address) = (uint16_t)value; }

// What came before the other side hung up is read first; only then is the line said to have ended.
static int32_t state_number(LineReport report) {
    if (report.state == LINE_OPENING)
        return STATE_OPENING;
    if (report.state == LINE_OPEN || report.waiting)
        return STATE_OPEN;
    return report.state == LINE_ENDED ? STATE_ENDED : STATE_NONE;
}

int32_t GAME_CALL g_Ave_TcpStat(int32_t number, uint32_t state, uint32_t room, uint32_t waiting);
int32_t GAME_CALL g_Ave_TcpStat(int32_t number, uint32_t state, uint32_t room, uint32_t waiting) {
    Gate *gate = gate_of(number);
    if (!gate)
        return FAILED;
    static uint32_t step;
    if (step != game_step())
        gate_next_step(gate);
    step = game_step();
    LineReport report = gate_look(gate);
    static uint32_t told;
    if (gate->refused != told)
        log_line("the match: a packet was refused, %u so far", told = gate->refused);
    write_short(state, state_number(report));
    write_short(room, report.room < MOST_ROOM ? report.room : MOST_ROOM);
    write_short(waiting, report.waiting);
    return DONE;
}

int32_t GAME_CALL g_Ave_TcpSend(int32_t number, uint32_t from, int32_t size);
int32_t GAME_CALL g_Ave_TcpSend(int32_t number, uint32_t from, int32_t size) {
    Gate *gate = gate_of(number);
    if (!gate || size < 0 || !game_memory_has(from, (uint64_t)size))
        return FAILED;
    return line_send(gate->line, game_pointer(from), size) ? DONE : FAILED;
}

int32_t GAME_CALL g_Ave_TcpRecv(int32_t number, uint32_t to, int32_t most);
int32_t GAME_CALL g_Ave_TcpRecv(int32_t number, uint32_t to, int32_t most) {
    Gate *gate = gate_of(number);
    if (!gate || most < 0 || !game_memory_has(to, (uint64_t)most))
        return FAILED;
    return gate_receive(gate, game_pointer(to), most);
}

static int32_t hang_up(int32_t number) {
    if (gate_of(number))
        match_end();
    return DONE;
}
int32_t GAME_CALL g_Ave_TcpClose(int32_t number);
int32_t GAME_CALL g_Ave_TcpClose(int32_t number) { return hang_up(number); }
int32_t GAME_CALL g_Ave_TcpAbort(int32_t number);
int32_t GAME_CALL g_Ave_TcpAbort(int32_t number) { return hang_up(number); }
int32_t GAME_CALL g_Ave_TcpDelete(int32_t number);
int32_t GAME_CALL g_Ave_TcpDelete(int32_t number) { return hang_up(number); }

// Two settings of a line; ours are made when it opens (network/sockets.c).
int32_t GAME_CALL g_Ave_SetOpt(int32_t number, int32_t option, int32_t size, uint32_t from);
int32_t GAME_CALL g_Ave_SetOpt(int32_t number, int32_t option, int32_t size, uint32_t from) {
    (void)option, (void)size, (void)from;
    return gate_of(number) ? DONE : FAILED;
}
int32_t GAME_CALL g_Ave_GetOpt(int32_t number, int32_t option, int32_t size, uint32_t to);
int32_t GAME_CALL g_Ave_GetOpt(int32_t number, int32_t option, int32_t size, uint32_t to) { return g_Ave_SetOpt(number, option, size, to); }

// The console's adaptor and cable: a PC has its own, and a line that breaks says so itself.
int32_t GAME_CALL g_CpInetInterfaceProblem(int32_t device, int32_t address_from_router);
int32_t GAME_CALL g_CpInetInterfaceProblem(int32_t device, int32_t address_from_router) {
    (void)device, (void)address_from_router;
    return 0;
}
int32_t GAME_CALL g_DeviceModuleInitialize_blocking(void);
int32_t GAME_CALL g_DeviceModuleInitialize_blocking(void) { return 0; }

// The session's clock, in seconds since the first question. The console counted a timer that ran over every few thousandths of a second.
float GAME_CALL g_CngNetTimeGet(void);
float GAME_CALL g_CngNetTimeGet(void) {
    static uint64_t start;
    uint64_t now = network_milliseconds();
    if (!start)
        start = now;
    return (float)(now - start) / 1000.0f;
}

// For port/online/network_screens.c, the game's side of a match
int32_t GAME_CALL g_port_match_look(void);
int32_t GAME_CALL g_port_match_look(void) {
    if (match_look() == MATCH_NONE)
        match_begin_prepared();
    if (match_look() == MATCH_FAILED)
        log_line("the match could not be joined: %s", match_failure());
    if (match_look() == MATCH_READY)
        tv_settings.real_time = true;         // the others are waiting: a match never runs faster than the clock
    return match_look();
}
int32_t GAME_CALL g_port_match_value(int32_t which);
int32_t GAME_CALL g_port_match_value(int32_t which) {
    const MatchSettings *m = match_settings();
    const int32_t values[] = {m->players, m->me, m->scenario, m->file, m->difficulty, m->character, m->costume, m->model};
    return which >= 0 && which < (int32_t)COUNT(values) ? values[which] : 0;
}
void GAME_CALL g_port_match_went(int32_t time, uint32_t points, uint32_t came_through);
void GAME_CALL g_port_match_went(int32_t time, uint32_t points, uint32_t came_through) {
    lobby_match_went(time > 0 ? (uint32_t)time : 0, points, came_through);
}
void GAME_CALL g_port_match_end(void);
void GAME_CALL g_port_match_end(void) {
    match_end();
    room_match_is_over();
}
