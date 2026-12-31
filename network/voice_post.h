// The packets of voices that came for this player and wait to be played, and how many each player may send. A voice that is too much is left out; nobody is told.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../sound/voice_coder.h"
#include "room_facts.h"

// A voice is 50 packets a second. A line that stood still brings some at once.
enum { VOICES_A_SECOND = 60, VOICES_AT_ONCE = 30, VOICES_WAITING = PLAYERS * VOICES_AT_ONCE };

typedef struct VoicePost {
    struct { uint8_t seat, packet[VOICE_PACKET]; } waiting[VOICES_WAITING];
    int32_t first, count;
    struct { uint64_t since; int32_t credit; } from[PLAYERS];        // thousandths of a packet that he may still send
} VoicePost;

bool voice_may_come(VoicePost *post, int32_t seat, uint64_t now);    // counts it when it may
void voice_put(VoicePost *post, int32_t seat, const uint8_t packet[VOICE_PACKET]);
bool voice_next(VoicePost *post, int32_t *seat, uint8_t packet[VOICE_PACKET]);
