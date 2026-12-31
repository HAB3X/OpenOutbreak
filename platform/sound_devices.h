// The names of the system's sound devices, loudspeakers or microphones, as the player chooses among them.
#pragma once

#include "sdl.h"

enum { MOST_DEVICES = 16, LONGEST_DEVICE = 128 };
typedef struct DeviceNames {
    char names[MOST_DEVICES][LONGEST_DEVICE];
    const char *list[MOST_DEVICES + 1];      // null at the end
    int count;
} DeviceNames;

// Looks which devices there are, and answers SDL's number of the one with the name that is wanted: `standard` when there is none of that name.
SDL_AudioDeviceID sound_devices_look(DeviceNames *all, bool microphones, const char *wanted, SDL_AudioDeviceID standard);
