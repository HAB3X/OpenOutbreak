// Where the sound goes: to the computer's sound device, to a file, or nowhere. It is made at 48,000 samples a second in every case, so
// speech ends when it should even with no device.
#pragma once

#include "../sound/mixer.h"

typedef struct SoundSettings {
    bool play;                   // on the sound device
    const char *file;            // also to this WAV file; null: none
    const char *log;             // what the game asks for, one line each, for tests; null: none
} SoundSettings;

void sound_start(const SoundSettings *settings);
void sound_end(void);
// Once for each screen refresh. Without a device this makes the sound of one refresh, so a run gives the same sound every time.
void sound_refresh(void);
Mixer *sound_mixer(void);
// The player has changed something of sound_settings.h.
void sound_settings_changed(void);
// The names of the system's sound devices, as they were a moment ago; null at the end. None while no device is to be used.
const char *const *sound_device_names(void);
// It is played on a sound device, and not only made for a test.
bool sound_is_heard(void);
// How many channels the device in use has for us: PLAIN_STEREO, SURROUND_5_1 or SURROUND_7_1. The last without a device, for a file.
int sound_most_channels(void);
// How far the sound is, in samples.
uint64_t sound_time(void);
// A line in the log of requests.
void sound_note(const char *format, ...) __attribute__((format(printf, 1, 2)));
