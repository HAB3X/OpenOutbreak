// How a voice of the PS2's sound chip swells and dies away: attack, decay, sustain, release, each with its own speed. The rules are in
// the published descriptions of the PlayStation's chip, which the PS2's follows.
#pragma once

#include <stdint.h>

typedef enum { ENVELOPE_OFF, ENVELOPE_ATTACK, ENVELOPE_DECAY, ENVELOPE_SUSTAIN, ENVELOPE_RELEASE } EnvelopePhase;

enum { ENVELOPE_FULL = 0x7FFF };

typedef struct Envelope {
    EnvelopePhase phase;
    int level;                       // 0 to ENVELOPE_FULL
    int waited;                      // samples since the last step
    uint16_t settings[2];
} Envelope;

void envelope_start(Envelope *envelope, const uint16_t settings[2]);
void envelope_release(Envelope *envelope);
int envelope_next(Envelope *envelope);       // the level for the next sample
