#include "gate.h"

#include <string.h>

void gate_open(Gate *gate, Line *line, int me, int players) {
    memset(gate, 0, sizeof *gate);
    gate->line = line;
    gate->me = me;
    gate->inspector.players = players;
}

void gate_next_step(Gate *gate) {
    memset(gate->step_bytes, 0, sizeof gate->step_bytes);
    memset(gate->step_packets, 0, sizeof gate->step_packets);
}

// A server's own packets have a heading with their length. Only the question whether we are still there means anything to the game.
static int32_t server_frame_size(const uint8_t *bytes, int32_t count) {
    enum { LONGEST = 64 };
    if (count < SERVER_HEAD)
        return 0;
    int32_t size = SERVER_HEAD + (bytes[4] << 8 | bytes[5]);
    return size > LONGEST ? -1 : size <= count ? size : 0;
}

static void look_at_what_came(Gate *gate) {
    uint8_t frame[FRAME_MOST];
    while (!gate->blocked && gate->count + PACKED_MOST <= GATE_ROOM) {
        int32_t count = line_peek(gate->line, frame, sizeof frame);
        bool of_server = count && frame[0] == SERVER_FRAME;
        int32_t size = of_server ? server_frame_size(frame, count) : frame_size(frame, count);
        if (size == 0)
            return;
        if (size < 0) {
            gate->blocked = true;
            return;
        }
        int sender = frame[1] & 0x0F;
        if (!of_server && sender < MOST_PLAYERS) {
            if (gate->step_bytes[sender] + size > STEP_BYTES || gate->step_packets[sender] >= STEP_PACKETS)
                return;
            gate->step_bytes[sender] += size;
            gate->step_packets[sender]++;
        }
        line_receive(gate->line, frame, size);
        uint8_t *to = gate->sound + gate->count;
        int32_t made = INSPECTOR_REFUSES;
        if (of_server)
            memcpy(to, frame, (size_t)(made = size));
        else if (sender != gate->me)
            made = inspect(&gate->inspector, sender, frame, size, to);
        if (made == INSPECTOR_REFUSES)
            gate->refused++;
        else
            gate->count += made;
    }
}

LineReport gate_look(Gate *gate) {
    look_at_what_came(gate);
    LineReport report = line_look(gate->line);
    report.waiting = gate->count;
    if (gate->blocked)
        report.state = LINE_BROKEN;
    return report;
}

int32_t gate_receive(Gate *gate, void *to, int32_t most) {
    look_at_what_came(gate);
    int32_t size = gate->count < most ? gate->count : most;
    if (size <= 0)
        return 0;
    memcpy(to, gate->sound, (size_t)size);
    memmove(gate->sound, gate->sound + size, (size_t)(gate->count - size));
    gate->count -= size;
    return size;
}
