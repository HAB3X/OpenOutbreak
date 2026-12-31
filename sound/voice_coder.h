// The voices of VOICE CHAT on their way to other players: 20 thousandths of a second in a packet, 4 bits for each sample (IMA ADPCM, a published format). A packet is
// its number, the coder's state at its start (2 bytes and 1) and the samples: whoever misses one goes on with the next. After GalaxyNostalgia's Outbreak-PC (CC0).
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { VOICE_RATE = 16000, VOICE_PACKETS_A_SECOND = 50, VOICE_SAMPLES = VOICE_RATE / VOICE_PACKETS_A_SECOND, VOICE_HEAD = 4, VOICE_PACKET = VOICE_HEAD + VOICE_SAMPLES / 2 };

typedef struct VoiceCoder {
    int32_t value, step;                     // the last sample, and which of the sizes of a step is in use
} VoiceCoder;

void voice_encode(VoiceCoder *coder, uint8_t number, const int16_t samples[VOICE_SAMPLES], uint8_t packet[VOICE_PACKET]);
static inline uint8_t voice_number(const uint8_t packet[VOICE_PACKET]) { return packet[0]; }
// False, and nothing written, when it is no packet of a voice.
bool voice_decode(const uint8_t packet[VOICE_PACKET], int16_t samples[VOICE_SAMPLES]);
