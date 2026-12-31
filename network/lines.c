#include "lines.h"

#include <stdlib.h>
#include <string.h>

// Bytes in the order they came, in a ring: the end goes on at the start.
typedef struct Store {
    uint8_t bytes[LINE_ROOM];
    int32_t first, count;
} Store;

struct Line {
    LineState state;
    Socket socket;
    uint64_t since;      // when it began to open, or when the last byte went out
    Store out, in;
};

static void put(Store *store, const uint8_t *from, int32_t size) {
    for (int32_t done = 0; done < size;) {
        int32_t at = (store->first + store->count) % LINE_ROOM;
        int32_t part = size - done < LINE_ROOM - at ? size - done : LINE_ROOM - at;
        memcpy(store->bytes + at, from + done, (size_t)part);
        store->count += part;
        done += part;
    }
}

static void drop(Store *store, int32_t size) {
    store->first = (store->first + size) % LINE_ROOM;
    store->count -= size;
}

// The bytes at the front that lie in one piece.
static int32_t front(const Store *store) { return store->count < LINE_ROOM - store->first ? store->count : LINE_ROOM - store->first; }

static Line *new_line(Socket s, LineState state) {
    Line *line = s == NO_SOCKET ? NULL : calloc(1, sizeof *line);
    if (!line) {
        socket_close(s);
        return NULL;
    }
    line->state = state;
    line->socket = s;
    line->since = network_milliseconds();
    return line;
}

Line *line_open(Address to) { return new_line(socket_connect(to), LINE_OPENING); }
Line *line_take_over(Socket s) { return new_line(s, LINE_OPEN); }

static void hang_up(Line *l, LineState state) {
    socket_close(l->socket);
    l->socket = NO_SOCKET;
    l->state = state;
    l->out.count = 0;
}

static void send_what_waits(Line *l, uint64_t now) {
    while (l->state == LINE_OPEN && l->out.count) {
        int32_t n = socket_send(l->socket, l->out.bytes + l->out.first, front(&l->out));
        if (n == SOCKET_NOTHING) {
            if (now - l->since > SENDING_LIMIT)
                hang_up(l, LINE_BROKEN);
            return;
        }
        if (n < 0) {
            hang_up(l, LINE_BROKEN);
            return;
        }
        drop(&l->out, n);
        l->since = now;
    }
    if (l->state == LINE_OPEN)
        l->since = now;
}

static void take_what_came(Line *l) {
    while (l->state == LINE_OPEN && l->in.count < LINE_ROOM) {
        uint8_t part[4096];
        int32_t room = LINE_ROOM - l->in.count;
        int32_t n = socket_receive(l->socket, part, room < (int32_t)sizeof part ? room : (int32_t)sizeof part);
        if (n == SOCKET_NOTHING)
            return;
        if (n < 0)
            hang_up(l, n == SOCKET_ENDED ? LINE_ENDED : LINE_BROKEN);
        else
            put(&l->in, part, n);
    }
}

LineReport line_look(Line *l) {
    if (!l)
        return (LineReport){.state = LINE_BROKEN};
    uint64_t now = network_milliseconds();
    if (l->state == LINE_OPENING) {
        SocketState state = socket_state(l->socket);
        if (state == SOCKET_READY) {
            l->state = LINE_OPEN;
            l->since = now;
        } else if (state == SOCKET_BROKEN || now - l->since > OPENING_LIMIT) {
            hang_up(l, LINE_BROKEN);
        }
    }
    send_what_waits(l, now);
    take_what_came(l);
    return (LineReport){l->state, l->in.count, l->state == LINE_OPEN ? LINE_ROOM - l->out.count : 0};
}

bool line_send(Line *l, const void *bytes, int32_t size) {
    if (size < 0 || line_look(l).room < size)
        return false;
    if (!l)
        return false;
    put(&l->out, bytes, size);
    send_what_waits(l, network_milliseconds());
    return l->state == LINE_OPEN;
}

int32_t line_peek(Line *l, void *to, int32_t most) {
    int32_t waiting = line_look(l).waiting, size = waiting < most ? waiting : most;
    if (size <= 0)
        return 0;
    int32_t part = front(&l->in) < size ? front(&l->in) : size;
    memcpy(to, l->in.bytes + l->in.first, (size_t)part);
    memcpy((uint8_t *)to + part, l->in.bytes, (size_t)(size - part));
    return size;
}

int32_t line_receive(Line *l, void *to, int32_t most) {
    int32_t size = line_peek(l, to, most);
    if (size)
        drop(&l->in, size);
    return size;
}

void line_close(Line *l) {
    if (!l)
        return;
    socket_close(l->socket);
    free(l);
}
