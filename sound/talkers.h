// What the other players say, on its way from the line to the loudspeakers. The line brings a voice in jumps, so it begins a tenth of a second late and has that much in
// hand; when more than that has piled up, the oldest is left out. After GalaxyNostalgia's Outbreak-PC (CC0).
#pragma once

#include "around.h"
#include "voice_coder.h"

enum { TALKERS = 4, VOICE_IN_HAND = VOICE_RATE / 10, VOICE_TOO_LATE = VOICE_RATE * 3 / 10, VOICE_ROOM = VOICE_TOO_LATE + VOICE_SAMPLES };

typedef struct Talker {
    float samples[VOICE_ROOM];               // a ring
    int next, count;                         // the next one to be played, and how many there are
    bool plays;
    int waited;                              // samples of the mixer since the first came
    uint8_t number;                          // of the last packet
    uint64_t came;                           // when it came, as the mixer counts. 0: none has
    // From 16,000 to 48,000 a second
    int third;
    float before, after;
    float swell;                             // it begins and ends softly, or it would click
    float volume, gains[MOST_CHANNELS];      // as loud as it is to be; what each loudspeaker has of it now
    Direction from;
} Talker;

// `now` is the mixer's count of samples made. A packet that is broken, or older than the last one, is dropped.
void talker_take(Talker *talker, const uint8_t packet[VOICE_PACKET], uint64_t now);
bool talker_is_heard(const Talker *talker, uint64_t now);           // a packet came a moment ago
void talker_mix(Talker *talker, int channels, float *sum, int count);
