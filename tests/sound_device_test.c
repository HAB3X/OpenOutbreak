// Tests the way to the sound device with SDL's stand-in for one ("dummy"), which takes the sound at the right pace and plays nothing. The
// file itself is included, so that the test can take the device away.
#include "../platform/library.h"
#include "../platform/player.h"
#include "../platform/sound_output.c"

#include <math.h>
#include <stdlib.h>
#include <string.h>

PlayerSettings player_settings;

static int passed, failed;
static void check(bool right, const char *what) {
    *(right ? &passed : &failed) += 1;
    if (!right)
        printf("FAIL %s\n", what);
}

void stop_program(const char *format, ...) {
    printf("stopped: %s\n", format);
    exit(1);
}
void stop_for_player(const char *format, ...) {
    printf("stopped: %s\n", format);
    exit(1);
}
void log_line(const char *format, ...) { printf("log: %s\n", format); }
uint32_t game_step(void) { return 0; }
void game_float_mode(bool on) { (void)on; }

static uint64_t made_in(int thousandths) {
    uint64_t before = sound_time();
    nanosleep(&(struct timespec){thousandths / 1000, thousandths % 1000 * 1000000L}, NULL);
    return sound_time() - before;
}

static bool near_to(uint64_t samples, int thousandths) { return fabs((double)samples / (thousandths * 48.0) - 1) < 0.25; }

int main(void) {
    // Never the real device: nothing is opened unless SDL says that it uses the stand-in.
    setenv("SDL_AUDIO_DRIVER", "dummy", 1);
    void *library = library_open((const char *const[]){"libSDL3.dylib", "/opt/homebrew/lib/libSDL3.dylib", "/usr/local/lib/libSDL3.dylib", "libSDL3.so.0", NULL});
    if (!library) {
        printf("sound device: not tested, there is no SDL3 here\n");
        return 0;
    }
    sdl_load();
    const char *(*driver_name)(void) = (const char *(*)(void))library_find(library, "SDL_GetCurrentAudioDriver");
    if (!sdl.SDL_Init(SDL_INIT_AUDIO) || !driver_name || !driver_name() || strcmp(driver_name(), "dummy") != 0) {
        printf("FAIL SDL does not use its stand-in for a sound device\n");
        return 1;
    }
    void (*pause)(SDL_AudioStream *) = (void (*)(SDL_AudioStream *))library_find(library, "SDL_PauseAudioStreamDevice");

    sound_start(&(SoundSettings){.play = true});
    check(device != NULL, "a device opens");
    made_in(200);
    check(near_to(made_in(1000), 1000), "the device sets the pace");
    check(atomic_load(&ring.gaps) == 0, "and always finds enough");
    uint64_t before = sound_time();
    for (int i = 0; i < 60; i++)
        sound_refresh();
    check(sound_time() - before < 5000, "the screen's refreshes make no sound beside it");
    pause(device);
    made_in(400);
    check(near_to(made_in(1000), 1000), "without its requests time goes on");
    sdl.SDL_ResumeAudioStreamDevice(device);
    made_in(200);
    check(near_to(made_in(1000), 1000), "and when it is back it sets the pace again");
    check(sound_device_names()[0] != NULL, "the devices are listed");
    sound_setting("sound_device", sound_device_names()[0]);
    check(device && opened != SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, "the player's own is taken by its name");
    sound_setting("sound_device", "One that is not there");
    check(device && opened == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, "and the default one when that is not there");
    check(near_to(made_in(1000), 1000), "and the sound goes on");
    sound_end();
    check(!device, "the end closes it");

    sound_start(&(SoundSettings){0});
    before = sound_time();
    for (int i = 0; i < 60; i++)
        sound_refresh();
    check(sound_time() - before == 48048, "with no device 60 refreshes are 1.001 seconds");
    sound_end();
    printf("sound device: %d passed, %d failed\n", passed, failed);
    return failed != 0;
}
