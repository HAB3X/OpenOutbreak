// Capcom's sound driver, which ran on the PS2's second processor. A bank has up to 128 sounds; each is a short list of commands (play a
// note, wait, set a volume) that the driver works through, 240 times a second. Up to 16 sounds of a bank play at once, each on a
// channel of its own.
#pragma once

#include "synth.h"

enum { DRIVER_TICK = SOUND_RATE / 240 };        // samples between two ticks

// Which sound, as the game names it
typedef struct SoundName {
    uint8_t bank, sound, id;                 // 0 to 127
    bool ends_bank, ends_sound, ends_id;     // a later sound with the same mark ends this one, as this one ends those before it
} SoundName;

typedef struct PlayingSound {
    bool playing, stops;
    SoundName name;
    int priority;
    uint32_t age, since_note;                // in ticks
    uint32_t at;                             // the next command, in the bank's list
    int wait;                                // ticks until then
    int volume, pan, bend, program;          // what the game asked for
    Direction from;
    int own_volume;                          // what the sound's own commands say
} PlayingSound;

typedef struct Driver {
    Synth synth;
    PlayingSound sounds[SYNTH_BANKS][SYNTH_CHANNELS];
    int until_tick;                          // samples
    uint8_t unknown_command;                 // one that no bank of the discs has, and its sound was ended; 0: none
} Driver;

typedef struct SoundLook {
    int volume, pan, bend, program;          // volume and pan 0 to 127, bend 0 to 0x3FFF; below 0: as it is
    Direction from;
} SoundLook;

void driver_open(Driver *driver);
void driver_close(Driver *driver);
void driver_set_bank(Driver *driver, int bank, Bank with);
void driver_play(Driver *driver, SoundName name, SoundLook look);
void driver_change(Driver *driver, SoundName name, SoundLook look);
void driver_stop(Driver *driver, SoundName name);
void driver_stop_bank(Driver *driver, int bank);
bool driver_plays(const Driver *driver, SoundName name);
// Adds `count` samples of all the synth's channels to `out`, and takes the ticks that fall among them.
void driver_mix(Driver *driver, const float groups[GROUPS], float *out, int count);
