#include "microphone.h"

#include <stdio.h>
#include <string.h>

#include "../network/sockets.h"
#include "../sound/voice_coder.h"
#include "port.h"
#include "sound_devices.h"
#include "sound_output.h"
#include "voice_settings.h"

static DeviceNames names;
static SDL_AudioStream *open;
static SDL_AudioDeviceID opened;             // tried, whether it opened or not
static uint64_t looked;

static FILE *stand_in;
static uint64_t began;                       // when the stand-in was opened
static uint64_t given;                       // samples of it since then

void microphone_pretend(const char *file) {
    stand_in = fopen(file, "rb");
    if (!stand_in)
        stop_program("the microphone's stand-in cannot be read: %s", file);
}

const char *const *microphone_names(void) {
    enum { LOOK_EVERY = 1000 };
    static uint64_t asked;
    if (sound_is_heard() && (!asked || network_is_past(asked, LOOK_EVERY))) {
        asked = network_milliseconds();
        sound_devices_look(&names, true, "", 0);
    }
    return names.list;
}

bool microphone_open(void) {
    enum { LOOK_EVERY = 1000 };
    if (stand_in) {
        if (!began)
            began = network_milliseconds();
        return true;
    }
    if (!sound_is_heard())
        return false;
    if (opened && !network_is_past(looked, LOOK_EVERY))
        return open != NULL;
    looked = network_milliseconds();
    SDL_AudioDeviceID which = sound_devices_look(&names, true, microphone_wanted(), SDL_AUDIO_DEVICE_DEFAULT_RECORDING);
    if (which == opened)
        return open != NULL;
    microphone_close();
    opened = which;
    const SDL_AudioSpec voice = {SDL_AUDIO_S16, 1, VOICE_RATE};
    open = sdl.SDL_OpenAudioDeviceStream(which, &voice, NULL, NULL);
    if (open)
        sdl.SDL_ResumeAudioStreamDevice(open);
    log_line(open ? "voice chat: the microphone is open" : "voice chat: no microphone: %s", sdl.SDL_GetError());
    return open != NULL;
}

void microphone_close(void) {
    if (open) {
        sdl.SDL_DestroyAudioStream(open);    // the device with it
        log_line("voice chat: the microphone is closed");
    }
    open = NULL;
    opened = 0;
    began = given = 0;
}

static int32_t take_from_file(int16_t *samples, int32_t most) {
    uint64_t due = (network_milliseconds() - began) * VOICE_RATE / 1000 - given;
    int32_t count = due < (uint64_t)most ? (int32_t)due : most;
    for (int32_t i = 0; i < count; i++)
        if (fread(&samples[i], sizeof *samples, 1, stand_in) != 1) {
            rewind(stand_in);
            samples[i] = 0;
        }
    given += (uint64_t)count;
    return count;
}

int32_t microphone_take(int16_t *samples, int32_t most) {
    if (stand_in)
        return began ? take_from_file(samples, most) : 0;
    int bytes = open ? sdl.SDL_GetAudioStreamData(open, samples, most * (int)sizeof *samples) : 0;
    return bytes > 0 ? bytes / (int)sizeof *samples : 0;
}
