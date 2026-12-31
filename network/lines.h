// Lines to other computers: what the game's network code speaks over. A line keeps what is to go out and what came in until the other side
// takes it, so nobody ever waits. It ends by itself when it does not open in time or when what is to go out stays lying.
#pragma once

#include "sockets.h"

enum { LINE_ROOM = 64 * 1024 };
enum { OPENING_LIMIT = 10000, SENDING_LIMIT = 20000 };      // milliseconds

typedef enum {
    LINE_OPENING,
    LINE_OPEN,
    LINE_ENDED,      // the other side has hung up; what it said before can still be read
    LINE_BROKEN,
} LineState;

typedef struct LineReport {
    LineState state;
    int32_t waiting;     // bytes that have come in and were not read yet
    int32_t room;        // bytes that can be given to line_send now
} LineReport;

// A line belongs to the thread that made it. Where a line is asked for, NULL does no harm: it is a broken one.
typedef struct Line Line;
Line *line_open(Address to);                                    // NULL when it cannot even begin
Line *line_take_over(Socket s);                                 // a line on a socket that is open already
LineReport line_look(Line *line);
bool line_send(Line *line, const void *bytes, int32_t size);    // all of it or, without room or line, nothing
int32_t line_peek(Line *line, void *to, int32_t most);          // like line_receive, and leaves the bytes where they are
int32_t line_receive(Line *line, void *to, int32_t most);       // how many bytes; 0 when there are none
void line_close(Line *line);
