// The voices of the PS2's sound chip as the game's banks use them: 48 samples at once, each with its pitch, volume, place between left
// and right, and envelope. The game has 14 banks and the port 32, for the voices and weapons of eight people; the notes of each go to one of 16 channels, which have a program, a volume and so on.
#pragma once

#include "bank.h"
#include "envelope.h"
#include "adpcm.h"
#include "around.h"
#include "groups.h"
#include "reverb.h"

enum { SYNTH_BANKS = 32, SYNTH_CHANNELS = 16, SYNTH_VOICES = 48, PAN_MIDDLE = 0x40, BEND_MIDDLE = 0x2000 };

typedef struct SynthChannel {
    int program, volume, pan, bend;          // volume and pan 0 to 127, bend 0 to 0x3FFF
    Direction from;                          // goes before pan in surround
} SynthChannel;

typedef struct Voice {
    bool used, waits;                        // waits: struck, and heard from the next tick on
    bool released;
    int bank, channel, key;
    BankNote note;
    Envelope envelope;
    uint32_t at, repeat;                     // in the bank's samples: the next block, and where a repeat goes
    int before[2];
    int16_t block[ADPCM_SAMPLES];
    int block_used;
    int silent;                              // samples given after the end, until the last real one is out
    bool last_block;
    float window[4];                         // the samples around this moment
    uint32_t phase, step;                    // in 1/4096 of a sample, as the chip counts
    float target[2], gain[2];
    float last[2];                           // what was heard last
    bool placed;                             // in surround: on loudspeakers of its own instead of left and right
    float around_target[MOST_CHANNELS], around_gain[MOST_CHANNELS];
} Voice;

typedef struct Synth {
    Bank banks[SYNTH_BANKS];
    int bank_volume[SYNTH_BANKS];            // 0x100: as the bank has it
    SoundGroup bank_group[SYNTH_BANKS];
    SynthChannel channels[SYNTH_BANKS][SYNTH_CHANNELS];
    Voice voices[SYNTH_VOICES];
    Reverb reverb;
    bool mono, muted;
    int speakers;                            // PLAIN_STEREO, or surround (around.h)
    float tail[2];                           // of voices cut off for another: fades out, because a jump clicks
    int tail_left;
    bool left_out;                           // a bank asked for something that is not written here
} Synth;

void synth_open(Synth *synth);
void synth_close(Synth *synth);
// The bank takes the place of the old one, whose sounds end. A bank of zeros empties the place.
void synth_set_bank(Synth *synth, int bank, Bank with);
void synth_note(Synth *synth, int bank, int channel, int key, int velocity);     // velocity 0: let the key go
void synth_silence(Synth *synth, int bank, int channel);                         // fades out in about a thousandth of a second
bool synth_sounds(const Synth *synth, int bank, int channel);
// Once for every tick of the sound driver: voices that ended become free, waiting ones start, and volumes and pitches are worked out.
void synth_tick(Synth *synth);
// Adds `count` samples of all channels to `out`. `groups` has the player's volume for each group.
void synth_mix(Synth *synth, const float groups[GROUPS], float *out, int count);
