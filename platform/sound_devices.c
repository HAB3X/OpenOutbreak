#include "sound_devices.h"

#include <stdio.h>
#include <string.h>

SDL_AudioDeviceID sound_devices_look(DeviceNames *all, bool microphones, const char *wanted, SDL_AudioDeviceID standard) {
    SDL_AudioDeviceID found = standard;
    int there = 0, listed = 0;
    SDL_AudioDeviceID *ids = microphones ? sdl.SDL_GetAudioRecordingDevices(&there) : sdl.SDL_GetAudioPlaybackDevices(&there);
    for (int i = 0; ids && i < there && listed < MOST_DEVICES; i++) {
        const char *name = sdl.SDL_GetAudioDeviceName(ids[i]);
        if (!name)
            continue;
        snprintf(all->names[listed], LONGEST_DEVICE, "%s", name);
        for (char *c = all->names[listed]; *c; c++)
            if (*c == '#')
                *c = ' ';                    // begins a remark in the file of settings
        if (found == standard && strcmp(all->names[listed], wanted) == 0)
            found = ids[i];
        all->list[listed] = all->names[listed];
        listed++;
    }
    all->list[listed] = NULL;
    all->count = listed;
    sdl.SDL_free(ids);
    return found;
}
