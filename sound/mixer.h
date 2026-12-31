// Everything the game plays, added up: its music and speech streams and its sound driver. The game's side changes them; the sound is
// made on another thread when a sound device sets the pace. So whoever touches a Mixer's parts holds its lock meanwhile, and only for
// moments: files are read and banks unpacked without it.
#pragma once

#include <pthread.h>

#include "driver.h"
#include "stream.h"
#include "talkers.h"

enum { MIXER_STREAMS = 8 };

typedef struct Mixer {
    pthread_mutex_t lock;
    Driver driver;
    Stream streams[MIXER_STREAMS];
    SoundGroup stream_group[MIXER_STREAMS];
    float group_volume[GROUPS];              // the player's own, 0 to 1; the game never sees them
    uint64_t made;                           // samples since the start
    // Surround
    float stream_around[MIXER_STREAMS][MOST_CHANNELS];       // how loud each stream is on each loudspeaker now
    Behind behind;
    Talker talkers[TALKERS];                   // of VOICE CHAT: the players of the room, by their seats
} Mixer;

void mixer_open(Mixer *mixer);
void mixer_close(Mixer *mixer);
// PLAIN_STEREO, SURROUND_5_1 or SURROUND_7_1. Takes the lock itself, as mixer_make does.
void mixer_set_channels(Mixer *mixer, int channels);
// The next `count` samples of all channels.
void mixer_make(Mixer *mixer, int16_t *out, int count);
