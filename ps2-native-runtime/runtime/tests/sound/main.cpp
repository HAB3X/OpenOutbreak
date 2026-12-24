// The sound output as the runtime really runs it (sound/output.cpp), against SDL's "dummy" sound driver: a device that takes
// samples at the true rate and throws them away, so nothing is heard and no game is needed: ps2_sound_device_test.
//  - the maker's thread and the device's callback work together: over a stretch of time, the samples made are the samples a
//    48 kHz device takes in that time, plus at most the cushion (too few: the callback is not being fed; far too many: the
//    maker is not waiting for the device)
//  - a pause stops the making, and it goes on afterwards
//  - surround asked of a device without 5.1 speakers leaves it playing in stereo
//  - it stops cleanly, with the WAV file of everything made closed
// Exits non-zero on any failure
#include "../../src/runtime.h"
#include "../../src/sound/ring.h"
#include "ps2/sound.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>

using namespace Ps2;
namespace fs = std::filesystem;

namespace
{
int g_failures = 0;

void Check(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    g_failures += ok ? 0 : 1;
}

// Stereo frames in the WAV file so far (its header is 44 bytes; each frame 4): --audio-dump's file, flushed every half second
long FramesIn(const fs::path& wav)
{
    std::error_code error;
    const auto bytes = fs::file_size(wav, error);
    return error ? 0 : (static_cast<long>(bytes) - 44) / 4;
}

void Sleep(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
}

int main()
{
    // SDL's device that plays to nowhere, chosen before SDL starts
#if defined(_WIN32)
    _putenv_s("SDL_AUDIODRIVER", "dummy");
#else
    setenv("SDL_AUDIODRIVER", "dummy", 1);
#endif
    const fs::path wav = fs::temp_directory_path() / ("ps2_sound_device_test_" + std::to_string(std::rand()) + ".wav");
    g_options.audioDump = wav.string();
    g_options.headless = false;
    g_options.mute = false;

    SoundInit();
    const auto start = std::chrono::steady_clock::now();
    Sleep(2000);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    const long made = FramesIn(wav);
    // What a 48 kHz device takes in that time. The file is flushed every half second, so up to that much is not in it yet;
    // above, the cushion at its biggest and a device buffer or two of slack
    const long taken = static_cast<long>(seconds * 48000);
    std::printf("     %.2f s: %ld frames made, %ld taken by a 48 kHz device\n", seconds, made, taken);
    Check(made > taken - 24000 - 4800, "the maker keeps up with the device");
    Check(made < taken + static_cast<long>(SoundRing::Cushion::MostFrames) + 9600, "the maker waits for the device");

    // A pause: nothing made meanwhile
    SoundPause(true);
    Sleep(700);                                    // (what was being made and flushed settles)
    const long atPause = FramesIn(wav);
    Sleep(1000);
    Check(FramesIn(wav) == atPause, "nothing is made while paused");
    SoundPause(false);
    Sleep(1200);
    Check(FramesIn(wav) > atPause + 24000, "the making goes on after the pause");

    // The dummy device is stereo: surround asked for stays stereo, and the sound goes on
    SoundSetSurround(true);
    Check(!SoundSurroundPlaying(), "surround on a stereo device stays stereo");
    const long beforeSurround = FramesIn(wav);
    Sleep(1200);
    Check(FramesIn(wav) > beforeSurround + 24000, "the sound goes on after the device is opened again");
    SoundSetSurround(false);

    SoundStop();
    const long atStop = FramesIn(wav);
    Sleep(300);
    Check(FramesIn(wav) == atStop && atStop > 0, "it stops, with the file closed");
    fs::remove(wav);
    std::printf("%s\n", g_failures == 0 ? "sound device: all checks passed" : "sound device: FAILED");
    return g_failures == 0 ? 0 : 1;
}
