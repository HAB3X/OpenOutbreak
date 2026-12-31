#include "sound_output.h"

#include "port.h"
#include "sdl.h"
#include "sound_devices.h"
#include "sound_settings.h"

#include "../sound/ring.h"
#include "../sound/wav.h"

#include <time.h>

enum {
    SOME = 256,                              // samples made at a time for the device
    FIRST_AHEAD = 1024, MORE_AHEAD = 256, MOST_AHEAD = 4096,       // how far ahead of it: 21 thousandths of a second, up to 85
    NOT_ASKED = 200,                         // thousandths of a second without a request: the device is gone
    LOOK_EVERY = 15,                         // screen refreshes between two looks at which devices there are
};
static const long NAP = 2000000;             // nanoseconds

static Mixer mixer;
static bool is_open, plays;
static WavFile wav;
static FILE *requests;

// With a device
static SDL_AudioStream *device;
static pthread_t maker;
static Ring ring;
static atomic_bool making;
static atomic_uint asked;                    // requests of the device so far

Mixer *sound_mixer(void) { return &mixer; }

static void follow_player(void);

void sound_settings_changed(void) {
    if (!is_open)
        return;
    follow_player();
    pthread_mutex_lock(&mixer.lock);
    sound_group_volumes(mixer.group_volume);
    pthread_mutex_unlock(&mixer.lock);
}

uint64_t sound_time(void) {
    pthread_mutex_lock(&mixer.lock);
    uint64_t made = mixer.made;
    pthread_mutex_unlock(&mixer.lock);
    return made;
}

void sound_note(const char *format, ...) {
    if (!requests)
        return;
    va_list values;
    va_start(values, format);
    fprintf(requests, "%u %llu ", game_step(), (unsigned long long)sound_time() * 1000 / SOUND_RATE);
    vfprintf(requests, format, values);
    fputc('\n', requests);
    va_end(values);
}

static void make(int16_t *samples, int count) {
    mixer_make(&mixer, samples, count);
    if (wav.file && !wav_write(&wav, samples, (uint32_t)count))
        stop_program("the sound cannot be written to its file");
}

// ---- With a device --------------------------------------------------------------------------------------------------------------------

// On a thread of SDL's, which must be answered at once: this copies and nothing else.
static void SDLCALL give(void *unused, SDL_AudioStream *to, int wanted, int whole) {
    (void)unused, (void)whole;
    int16_t samples[MOST_CHANNELS * SOME];
    const int bytes = SOME * ring.channels * (int)sizeof *samples;
    for (; wanted > 0; wanted -= bytes) {
        ring_read(&ring, samples, SOME);
        sdl.SDL_PutAudioStreamData(to, samples, bytes);
    }
    atomic_fetch_add(&asked, 1);
}

static int64_t milliseconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

// Keeps the ring filled a little ahead of the device. A device that is pulled out asks no more: then the clock sets the pace and what is
// made is dropped, so that the game's sounds go on ending, until a device asks again.
static void *make_ahead(void *unused) {
    (void)unused;
    int16_t samples[MOST_CHANNELS * SOME];
    uint32_t ahead = FIRST_AHEAD, gaps = 0, last_asked = 0;
    int64_t asked_at = milliseconds(), dropped = 0;
    game_float_mode(true);                   // an echo dies away through tiny decimals, which are slow to work with
    while (atomic_load(&making)) {
        uint32_t now_asked = atomic_load(&asked), now_gaps = atomic_load(&ring.gaps);
        if (now_asked != last_asked) {
            last_asked = now_asked;
            asked_at = milliseconds();
            dropped = 0;
        }
        if (now_gaps != gaps && ahead < MOST_AHEAD)
            ahead += MORE_AHEAD;             // this computer needs more room
        gaps = now_gaps;
        int64_t gone = milliseconds() - asked_at - NOT_ASKED;
        if (ring_filled(&ring) + SOME <= ahead) {
            make(samples, SOME);
            ring_write(&ring, samples, SOME);
        } else if (gone > 0 && dropped < gone * SOUND_RATE / 1000) {
            make(samples, SOME);
            dropped += SOME;
        } else {
            nanosleep(&(struct timespec){0, NAP}, NULL);
        }
    }
    return NULL;
}

static SDL_AudioDeviceID opened;             // SDL's number for it; the default device has one that never changes
static int device_channels = SURROUND_7_1;   // as many as it has, of those we make
static DeviceNames names;
static int devices_when_opened;

const char *const *sound_device_names(void) { return names.list; }
bool sound_is_heard(void) { return plays; }
int sound_most_channels(void) { return device_channels; }

static int channels_of(SDL_AudioDeviceID which) {
    SDL_AudioSpec has = {0};
    if (!sdl.SDL_GetAudioDeviceFormat(which, &has, NULL))
        return PLAIN_STEREO;
    return has.channels >= SURROUND_7_1 ? SURROUND_7_1 : has.channels >= SURROUND_5_1 ? SURROUND_5_1 : PLAIN_STEREO;
}

// A file keeps the channels that it began with.
static int channels_wanted(void) {
    if (wav.file)
        return wav.channels;
    return sound_surround_wanted() < device_channels ? sound_surround_wanted() : device_channels;
}

static void close_device(void) {
    // First the device, which would go on asking.
    sdl.SDL_DestroyAudioStream(device);
    atomic_store(&making, false);
    pthread_join(maker, NULL);
    device = NULL;
}

// Without a device the game goes on in silence, and the log says why.
static void open_device(SDL_AudioDeviceID which) {
    opened = which;
    device_channels = channels_of(which);
    memset(&ring, 0, sizeof ring);
    ring.channels = channels_wanted();
    mixer_set_channels(&mixer, ring.channels);
    const SDL_AudioSpec sound = {SDL_AUDIO_S16, ring.channels, SOUND_RATE};
    device = sdl.SDL_OpenAudioDeviceStream(which, &sound, give, NULL);
    if (!device) {
        log_line("no sound is heard: %s", sdl.SDL_GetError());
        return;
    }
    atomic_store(&making, true);
    if (pthread_create(&maker, NULL, make_ahead, NULL) != 0)
        stop_program("no thread could be started for the sound");
    sdl.SDL_ResumeAudioStreamDevice(device);
}

// The device that the player has chosen, with the loudspeakers they want. When it goes away the sound goes on through the default one, and when it is
// back it is taken again.
static void follow_player(void) {
    if (!plays) {
        if (mixer.driver.synth.speakers != channels_wanted())
            mixer_set_channels(&mixer, channels_wanted());
        return;
    }
    SDL_AudioDeviceID which = sound_devices_look(&names, false, sound_device_wanted(), SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
    bool same = which == opened && channels_of(which) == device_channels && ring.channels == channels_wanted();
    same &= device || names.count == devices_when_opened;
    if (same)
        return;
    if (device)
        close_device();
    open_device(which);
    if (!device && which != SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK)
        open_device(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
    opened = which;                          // tried: not again until something changes
    devices_when_opened = names.count;
}

// ---- Start, pace and end ------------------------------------------------------------------------------------------------------------------

void sound_start(const SoundSettings *settings) {
    mixer_open(&mixer);
    if (settings->file && !wav_create(&wav, settings->file, sound_surround_wanted()))
        stop_program("the sound cannot be written to %s", settings->file);
    if (settings->log && !(requests = fopen(settings->log, "w")))
        stop_program("the sound's log cannot be written to %s", settings->log);
    is_open = true;
    plays = settings->play;
    if (plays) {
        sdl_load();
        if (!sdl.SDL_Init(SDL_INIT_AUDIO)) {
            log_line("no sound is heard: %s", sdl.SDL_GetError());
            plays = false;
        }
    }
    sound_settings_changed();
}

void sound_refresh(void) {
    static uint64_t refreshes;
    static int until_look;
    if (plays && --until_look <= 0) {
        until_look = LOOK_EVERY;
        follow_player();
    }
    if (device)
        return;
    // 48,000 samples a second at 60000 / 1001 refreshes a second are 800.8 for each.
    int16_t samples[MOST_CHANNELS * 801];
    int count = (int)((refreshes + 1) * 8008 / 10 - refreshes * 8008 / 10);
    refreshes++;
    make(samples, count);
}

void sound_end(void) {
    if (device) {
        close_device();
        if (atomic_load(&ring.gaps))
            log_line("sound: the device found too little %u times", atomic_load(&ring.gaps));
    }
    if (wav.file && !wav_close(&wav))
        stop_program("the sound's file could not be finished");
    wav.file = NULL;
    if (requests)
        fclose(requests);
    requests = NULL;
    is_open = plays = false;
    opened = 0;
}
