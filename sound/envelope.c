#include "envelope.h"

enum { NEVER = 0x7F, SLOWS_ABOVE = 0x6000 };
// The game releases a sound it cuts off at the chip's fastest, two samples from full to nothing, which clicks. No release here is
// faster than this one: 64 samples.
enum { QUICKEST_RELEASE = 5 << 2 };

void envelope_start(Envelope *e, const uint16_t settings[2]) { *e = (Envelope){ENVELOPE_ATTACK, 0, 0, {settings[0], settings[1]}}; }

void envelope_release(Envelope *e) {
    if (e->phase != ENVELOPE_OFF)
        e->phase = ENVELOPE_RELEASE;
    e->waited = 0;
}

// A rate's top five bits say how often a step comes, or how big it is; the low two make it a little smaller.
static void step(Envelope *e, int rate, int falls, int bends) {
    int speed = rate >> 2, change = falls ? -8 + (rate & 3) : 7 - (rate & 3);
    int every = speed > 11 ? 1 << (speed - 11) : 1;
    if (speed < 11)
        change *= 1 << (11 - speed);
    if (bends && !falls && e->level > SLOWS_ABOVE)
        every *= 4;
    if (bends && falls)
        change = change * e->level >> 15;
    if (rate == NEVER || ++e->waited < every)
        return;
    e->waited = 0;
    e->level += change;
    e->level = e->level > ENVELOPE_FULL ? ENVELOPE_FULL : e->level < 0 ? 0 : e->level;
}

int envelope_next(Envelope *e) {
    int first = e->settings[0], second = e->settings[1], hold = ((first & 15) + 1) * 0x800, release = (second & 31) << 2;
    switch (e->phase) {
    case ENVELOPE_OFF:
        break;
    case ENVELOPE_ATTACK:
        step(e, first >> 8 & 0x7F, 0, first >> 15);
        if (e->level == ENVELOPE_FULL)
            e->phase = ENVELOPE_DECAY;
        break;
    case ENVELOPE_DECAY:
        if (e->level > hold)
            step(e, (first >> 4 & 15) << 2, 1, 1);
        if (e->level <= hold)
            e->phase = ENVELOPE_SUSTAIN;
        break;
    case ENVELOPE_SUSTAIN:
        step(e, second >> 6 & 0x7F, second >> 14 & 1, second >> 15);
        break;
    case ENVELOPE_RELEASE:
        step(e, release < QUICKEST_RELEASE ? QUICKEST_RELEASE : release, 1, second >> 5 & 1);
        if (e->level == 0)
            e->phase = ENVELOPE_OFF;
        break;
    }
    return e->level;
}
