// The PS2's memory copier (DMA), which carries drawing lists to the graphics side. A list is a chain of tags; each says how much
// data follows and where the next tag is. The renderer (drawing/) draws without them, so data that still comes this way is from game
// code that has no version for the PC yet: it is counted and not drawn. Every chain is followed to its end, so a list the game built
// wrongly stops the program here.
#include "port.h"

#include <string.h>

enum {
    CHANNELS = 10,
    LONGEST_CHAIN = 1000000,
    MODE_CHAIN = 1 << 2, STOP_AT_MARK = 1 << 7,      // in the channel's control word (CHCR)
};
static const uint32_t MARK = 1u << 31;                 // in a tag: stop here if the channel asks for it
static const uint32_t SCRATCHPAD_ADDRESS = 1u << 31;   // in an address: it counts from the scratchpad
typedef enum { REFE, CNT, NEXT, REF, REFS, CALL, RET, END } TagKind;

static const uint32_t channel_registers[CHANNELS] = {0x10008000, 0x10009000, 0x1000A000, 0x1000B000, 0x1000B400,
                                                     0x1000C000, 0x1000C400, 0x1000C800, 0x1000D000, 0x1000D400};
static uint32_t handlers[CHANNELS];
static bool handler_on[CHANNELS], waiting[CHANNELS];
static uint64_t quadwords;

uint64_t copier_quadwords(void) { return quadwords; }

static const uint8_t *data_at(uint32_t address, uint64_t size) {
    if (address & SCRATCHPAD_ADDRESS)
        address = GAME_SCRATCHPAD + (address & (GAME_SCRATCHPAD_SIZE - 1));
    if (address % 16 != 0 || !game_memory_has(address, size))
        stop_program("a drawing list leads to %08X (%llu bytes), outside the game's memory", address, (unsigned long long)size);
    return game_pointer(address);
}

// Follows a chain to its end, or to a marked tag when the channel stops there. Answers the last tag's upper half.
static uint32_t follow_chain(uint32_t tag_address, bool stop_at_mark) {
    uint32_t back[2];
    int depth = 0;
    for (int n = 0; n < LONGEST_CHAIN; n++) {
        uint32_t tag[2];
        memcpy(tag, data_at(tag_address, 16), sizeof tag);
        uint32_t size = (tag[0] & 0xFFFF) * 16, after = tag_address + 16;
        TagKind kind = tag[0] >> 28 & 7;
        bool elsewhere = kind == REFE || kind == REF || kind == REFS;
        data_at(elsewhere ? tag[1] : after, size);
        quadwords += size / 16;
        bool last = kind == REFE || kind == END || (kind == RET && depth == 0);
        if (last || (stop_at_mark && (tag[0] & MARK)))
            return tag[0] & 0xFFFF0000;
        switch (kind) {
        case CNT: tag_address = after + size; break;
        case NEXT: tag_address = tag[1]; break;
        case CALL:
            if (depth == 2)
                stop_program("a drawing list calls more than two deep, which the PS2 cannot follow");
            back[depth++] = after + size;
            tag_address = tag[1];
            break;
        case RET: tag_address = back[--depth]; break;
        default: tag_address = after; break;
        }
    }
    stop_program("a drawing list without an end");
}

static int channel_at(uint32_t registers) {
    for (int i = 0; i < CHANNELS; i++)
        if (channel_registers[i] == registers)
            return i;
    stop_program("no copier channel has its registers at %08X", registers);
}

// The game's handler starts the next list itself, so a finished copy is told only after the call that started it is done.
static void tell_finished(int channel) {
    static bool telling;
    waiting[channel] = true;
    if (telling)
        return;
    telling = true;
    for (int i = 0; i < CHANNELS; i++)
        while (waiting[i]) {
            waiting[i] = false;
            if (handlers[i] && handler_on[i])
                call_game(handlers[i], (uint32_t)i, 0, 0);
        }
    telling = false;
}

uint32_t GAME_CALL g_sceDmaGetChan(int32_t channel) {
    if (channel < 0 || channel >= CHANNELS)
        stop_program("the game asked for copier channel %d", channel);
    return channel_registers[channel];
}

void GAME_CALL g_sceDmaSend(uint32_t registers, uint32_t first_tag) {
    int channel = channel_at(registers);
    uint32_t control;
    memcpy(&control, game_pointer(registers), 4);
    uint64_t before = quadwords;
    uint32_t last = follow_chain(first_tag, control & STOP_AT_MARK);
    if (before == 0 && quadwords)
        log_line("the game sent drawing commands of the PS2's own: what they show is missing from here on");
    control = (control & 0xFFFF & ~(3u << 2)) | MODE_CHAIN | last;
    memcpy(game_pointer(registers), &control, 4);
    tell_finished(channel);
}

int32_t GAME_CALL g_AddDmacHandler(int32_t channel, uint32_t function, int32_t next) {
    (void)next;
    if (channel < 0 || channel >= CHANNELS)
        stop_program("the game asked for copier channel %d", channel);
    handlers[channel] = function;
    return channel;
}

int32_t GAME_CALL g_EnableDmac(int32_t channel) {
    if (channel < 0 || channel >= CHANNELS)
        stop_program("the game asked for copier channel %d", channel);
    bool before = handler_on[channel];
    handler_on[channel] = true;
    return !before;
}
