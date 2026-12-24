// The SPU2's output (ps2/sound.h): 48 kHz stereo, made by a thread of the runtime's own.
//  - With a sound device, the thread keeps a cushion of samples made ahead in a ring (ring.h), and SDL3's audio callback
//    (on SDL's audio thread) only copies them out: it never takes the sound lock, so the game holding that lock for a
//    driver's call is not heard as a crackle. The device's own clock sets the pace: the thread makes what the device took.
//  - With no device (--headless, --mute, or none found) the thread makes the samples at the wall clock's pace.
// The IOP's hardware timer runs in the SPU2's time between samples, so a driver's thread sees its ticks at the same points
// of the sound however the host schedules the making. --audio-dump writes everything made to a WAV file. Nothing here
// waits for the game's thread or makes it wait, except for the sound lock while samples are made (a few hundred at a time)
#include "../runtime.h"
#include "ps2/sound.h"
#include "bus.h"
#include "ring.h"
#include "spu2.h"
#include "surround.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstdio>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace Ps2
{
namespace
{
constexpr u32 SampleRate = 48000;
// Samples made a step (the most the lock is held for), and how far ahead of the wall clock the thread keeps without a device
constexpr u32 StepFrames = 256;
constexpr u32 LeadFrames = 1600;

std::recursive_mutex g_lock;
SDL_AudioStream* g_stream = nullptr;
std::thread g_thread;
std::atomic<bool> g_running = false;
// The PC menus' pause (nothing made, the driver's timer stopped with it), and the device's volume (the master volume, 0 when
// muted)
std::atomic<bool> g_paused = false;
std::atomic<float> g_gain = 1.0f;

// Between the maker and the device (ring.h): the samples made ahead, the device's reader, how far ahead to keep, and the
// master volume's ramp. The ring holds twice the biggest cushion, so the maker never finds it full
SoundRing::Ring g_ring(SoundRing::Cushion::MostFrames * 2);
SoundRing::Feeder g_feeder;
SoundRing::Cushion g_cushion;
SoundRing::GainRamp g_gainRamp;
// The maker sleeps on this until the device has taken samples (or a short time has passed)
std::mutex g_wakeLock;
std::condition_variable g_wake;
// Surround (surround.h): what the player asked for, and the channels the open stream has (2, or 6 when the device has them)
std::atomic<bool> g_surroundWanted = false;
int g_streamChannels = 2;
Surround::Upmix g_upmix;
// When the ring last ran dry was reported, and how often since (the log gets one line a second at most)
s64 g_dryReported = 0;
u32 g_drySince = 0;

// The buses' gains (Bus::Unity is 1) and meters
struct BusGains
{
    std::atomic<s32> gain[Bus::Count];
    BusGains()
    {
        for (auto& g : gain)
        {
            g.store(Bus::Unity);
        }
    }
};
BusGains g_busGains;
std::atomic<bool> g_meterOn = false;
struct BusMeter
{
    s32 peak = 0;
    double squares = 0;
    u64 samples = 0;
};
BusMeter g_meters[Bus::Count];
// PS2_AUDIO_LEVELS=1: each second of sound made, each bus's peak and level are logged (the checks of the mix run on this)
bool g_logLevels = false;
u64 g_levelFrames = 0;

// The timers: each one's period, function and the samples left until it runs; the driver's (SoundSetTimer) is ID 0
struct Timer
{
    u32 period;
    u32 left;
    std::function<void()> tick;
};
std::map<int, Timer> g_timers;
int g_nextTimer = 1;

// The host-side voices mixed into the output (SoundAddMixer)
std::map<int, SoundMixer> g_mixers;
int g_nextMixer = 1;

// A 16 bit stereo WAV file; its header's sizes are rewritten every half second so it's readable however the run ends
FILE* g_wav = nullptr;
u32 g_wavBytes = 0;
u32 g_wavSinceHeader = 0;

void WavHeader()
{
    auto put32 = [](u32 v) { std::fwrite(&v, 4, 1, g_wav); };
    auto put16 = [](u16 v) { std::fwrite(&v, 2, 1, g_wav); };
    std::fseek(g_wav, 0, SEEK_SET);
    std::fwrite("RIFF", 1, 4, g_wav);
    put32(36 + g_wavBytes);
    std::fwrite("WAVEfmt ", 1, 8, g_wav);
    put32(16);
    put16(1);
    put16(2);
    put32(SampleRate);
    put32(SampleRate * 4);
    put16(4);
    put16(16);
    std::fwrite("data", 1, 4, g_wav);
    put32(g_wavBytes);
    std::fseek(g_wav, 0, SEEK_END);
}

void WavWrite(const s16* samples, u32 frames)
{
    if (g_wav == nullptr)
    {
        return;
    }
    std::fwrite(samples, 4, frames, g_wav);
    g_wavBytes += frames * 4;
    g_wavSinceHeader += frames;
    if (g_wavSinceHeader >= SampleRate / 2)
    {
        g_wavSinceHeader = 0;
        WavHeader();
        std::fflush(g_wav);
    }
}

// Makes frames of output into out (left, right), the timer's function run in its place among them, then the mixers' voices
// added
void Make(s16* out, u32 frames)
{
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    s32 mixed[StepFrames * 2];
    for (u32 i = 0; i < frames; i++)
    {
        for (auto it = g_timers.begin(); it != g_timers.end();)
        {
            // The function may remove its own timer
            auto here = it++;
            if (here->second.period != 0 && --here->second.left == 0)
            {
                here->second.left = here->second.period;
                std::function<void()> tick = here->second.tick;
                tick();
            }
        }
        Spu2::Stereo s = Spu2::Tick();
        mixed[i * 2] = s.left;
        mixed[i * 2 + 1] = s.right;
    }
    for (auto& [id, mix] : g_mixers)
    {
        mix(mixed, frames);
    }
    for (u32 i = 0; i < frames * 2; i++)
    {
        out[i] = static_cast<s16>(std::clamp(mixed[i], -0x8000, 0x7FFF));
    }
    WavWrite(out, frames);
    if (g_logLevels)
    {
        g_levelFrames += frames;
        if (g_levelFrames >= SampleRate)
        {
            g_levelFrames = 0;
            static const char* const Names[] = {"music", "effects", "voice", "menu", "movies", "weapons", "enemies", "ambience"};
            for (u32 b = 0; b < Bus::Count; b++)
            {
                BusMeter& m = g_meters[b];
                Log("audio: %s peak %d level %.0f", Names[b], m.peak,
                    m.samples != 0 ? std::sqrt(m.squares / static_cast<double>(m.samples)) : 0.0);
                m = {};
            }
        }
    }
}

s64 NowMs();

// The ring ran dry while the device wanted samples: the cushion grows, and the log says so (once a second at most). In a
// run where the sound crackles, these lines say whether this was the cause and what cushion the machine settled on
void RanDry()
{
    const u32 target = g_cushion.RanDry();
    g_drySince++;
    const s64 now = NowMs();
    if (now - g_dryReported >= 1000)
    {
        Log("audio: the device ran out of samples %u time%s; the cushion is now %u ms", g_drySince, g_drySince == 1 ? "" : "s",
            target * 1000 / SampleRate);
        g_dryReported = now;
        g_drySince = 0;
    }
}

// The device wants `additional` bytes: copied out of the ring, a step at a time. Nothing here takes the sound lock
void SDLCALL Callback(void*, SDL_AudioStream* stream, int additional, int)
{
    ThreadCounted(ThreadRole::Sound);
    s16 buffer[StepFrames * 2];
    s16 surround[StepFrames * Surround::Channels];
    const int frameBytes = g_streamChannels * 2;
    int framesLeft = (additional + frameBytes - 1) / frameBytes;
    while (framesLeft > 0)
    {
        const u32 frames = std::min<u32>(StepFrames, static_cast<u32>(framesLeft));
        if (g_feeder.Feed(g_ring, buffer, frames))
        {
            RanDry();
        }
        // The master volume, after the ring: a change is heard at once, not a cushion later
        g_gainRamp.Apply(buffer, frames, g_gain.load());
        if (g_streamChannels == static_cast<int>(Surround::Channels))
        {
            g_upmix.Process(buffer, frames, surround);
            SDL_PutAudioStreamData(stream, surround, static_cast<int>(frames) * frameBytes);
        }
        else
        {
            SDL_PutAudioStreamData(stream, buffer, static_cast<int>(frames) * frameBytes);
        }
        framesLeft -= static_cast<int>(frames);
    }
    // The maker has room to fill again
    g_wake.notify_one();
}

// With a device: the ring kept filled to the cushion. Between steps the lock is let go of, so a server waiting for it gets
// it; while the cushion is full the thread sleeps until the device has taken some
void DeviceThread()
{
    ThreadCounted(ThreadRole::Sound);
    s16 buffer[StepFrames * 2];
    while (g_running)
    {
        if (!g_paused && g_ring.Filled() + StepFrames <= g_cushion.Target())
        {
            Make(buffer, StepFrames);
            g_ring.Write(buffer, StepFrames);
            continue;
        }
        // Woken by the device's callback; the time limit covers a wake-up that came just before the wait began
        std::unique_lock<std::mutex> wait(g_wakeLock);
        g_wake.wait_for(wait, std::chrono::milliseconds(2));
    }
}

// Without a device: the wall clock's samples, a little ahead. Between steps the lock is let go of and the thread yields, so
// a server waiting for it gets it even while the thread catches up
void Thread()
{
    ThreadCounted(ThreadRole::Sound);
    s16 buffer[StepFrames * 2];
    auto start = std::chrono::steady_clock::now();
    u64 made = 0;
    while (g_running)
    {
        if (g_paused)
        {
            // Paused: the clock's time meanwhile isn't owed
            auto stopped = std::chrono::steady_clock::now();
            while (g_paused && g_running)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            start += std::chrono::steady_clock::now() - stopped;
            continue;
        }
        double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (made < static_cast<u64>(seconds * SampleRate) + LeadFrames)
        {
            Make(buffer, StepFrames);
            made += StepFrames;
            std::this_thread::yield();
            continue;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}
}

namespace Bus
{
s32 Gain(SoundBus bus) { return g_busGains.gain[static_cast<u32>(bus)].load(std::memory_order_relaxed); }
bool MeterOn() { return g_meterOn.load(std::memory_order_relaxed); }
void Meter(SoundBus bus, s32 left, s32 right)
{
    BusMeter& m = g_meters[static_cast<u32>(bus)];
    m.peak = std::max({m.peak, std::abs(left), std::abs(right)});
    m.squares += static_cast<double>(left) * left + static_cast<double>(right) * right;
    m.samples += 2;
}
}

namespace
{
// The wall clock's millisecond of the IPU's last picture (0 none), and how long after it a movie still counts as playing
std::atomic<s64> g_lastMovie{0};
constexpr s64 MovieHoldMs = 1500;
s64 NowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
}

namespace Bus
{
void NoteMovie() { g_lastMovie.store(NowMs(), std::memory_order_relaxed); }
bool MovieActive()
{
    const s64 last = g_lastMovie.load(std::memory_order_relaxed);
    return last != 0 && NowMs() - last < MovieHoldMs;
}
}

void SoundNoteMovie() { Bus::NoteMovie(); }

void SoundSetBusGain(SoundBus bus, float gain)
{
    g_busGains.gain[static_cast<u32>(bus)] = static_cast<s32>(std::clamp(gain, 0.0f, 1.0f) * static_cast<float>(Bus::Unity) + 0.5f);
}

float SoundBusGain(SoundBus bus)
{
    return static_cast<float>(Bus::Gain(bus)) / static_cast<float>(Bus::Unity);
}

void SoundMeterEnable(bool on) { g_meterOn = on; }

SoundBusLevel SoundBusMeter(SoundBus bus)
{
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    BusMeter& m = g_meters[static_cast<u32>(bus)];
    SoundBusLevel level = {static_cast<float>(m.peak), m.samples != 0 ? static_cast<float>(std::sqrt(m.squares / static_cast<double>(m.samples))) : 0.0f};
    m = {};
    return level;
}

std::unique_lock<std::recursive_mutex> SoundLock() { return std::unique_lock<std::recursive_mutex>(g_lock); }

void SoundSetTimer(u32 samples, std::function<void()> tick)
{
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    g_timers[0] = {samples, samples, std::move(tick)};
}

int SoundAddTimer(u32 samples, std::function<void()> tick)
{
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    int id = g_nextTimer++;
    g_timers[id] = {samples, samples, std::move(tick)};
    return id;
}

void SoundRemoveTimer(int id)
{
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    g_timers.erase(id);
}

int SoundAddMixer(SoundMixer mix)
{
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    int id = g_nextMixer++;
    g_mixers[id] = std::move(mix);
    return id;
}

void SoundRemoveMixer(int id)
{
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    g_mixers.erase(id);
}

// The samples made so far in a lockstep replay
static u64 g_replayMade = 0;

bool SoundLockstep() { return ReplayLockstep(); }

void SoundLockstepAdvance()
{
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    s16 buffer[StepFrames * 2];
    Make(buffer, StepFrames);
    g_replayMade += StepFrames;
}

void SoundReplayStep(u64 blank)
{
    // The samples of the blanks so far: blank * 48000 / 59.94, whole, each blank taking up where the last left off
    const u64 due = blank * (SampleRate * 100ull) / 5994;
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    s16 buffer[StepFrames * 2];
    while (g_replayMade < due)
    {
        const u32 frames = static_cast<u32>(std::min<u64>(StepFrames, due - g_replayMade));
        Make(buffer, frames);
        g_replayMade += frames;
    }
}

void SoundPause(bool paused)
{
    g_paused = paused;
    if (g_stream != nullptr)
    {
        if (paused)
        {
            SDL_PauseAudioStreamDevice(g_stream);
        }
        else
        {
            SDL_ResumeAudioStreamDevice(g_stream);
        }
    }
}

void SoundSetGain(float gain) { g_gain = std::clamp(gain, 0.0f, 1.0f); }


// The device the player chose by its name ("" the system's default), and whether the SDL audio subsystem is started
std::string g_deviceName;
bool g_audioStarted = false;

bool StartAudio()
{
    if (!g_audioStarted)
    {
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        {
            Log("audio: SDL's audio didn't start: %s", SDL_GetError());
            return false;
        }
        g_audioStarted = true;
    }
    return true;
}

// A playback device by its name: the default one for "", and also (logged) when no device has that name now (it may be unplugged)
SDL_AudioDeviceID DeviceByName(const std::string& name)
{
    if (!name.empty())
    {
        int count = 0;
        SDL_AudioDeviceID* ids = SDL_GetAudioPlaybackDevices(&count);
        SDL_AudioDeviceID found = 0;
        for (int i = 0; ids != nullptr && i < count && found == 0; i++)
        {
            const char* deviceName = SDL_GetAudioDeviceName(ids[i]);
            if (deviceName != nullptr && name == deviceName)
            {
                found = ids[i];
            }
        }
        SDL_free(ids);
        if (found != 0)
        {
            return found;
        }
        Log("audio: no device \"%s\" now: the default one plays", name.c_str());
    }
    return SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
}

// Whether the device has the six channels of 5.1 speakers (asked of the system; false when it can't say)
bool DeviceHasSurround(SDL_AudioDeviceID device)
{
    SDL_AudioSpec has = {};
    return SDL_GetAudioDeviceFormat(device, &has, nullptr) && has.channels >= static_cast<int>(Surround::Channels);
}

// The SDL stream on the chosen device, playing; false when audio has none (a thread of the wall clock's then makes the samples)
bool OpenStream()
{
    if (!StartAudio())
    {
        return false;
    }
    const SDL_AudioDeviceID device = DeviceByName(g_deviceName);
    // Six channels only when surround was asked for and the device has the speakers; otherwise the two the game makes
    const bool surround = g_surroundWanted && DeviceHasSurround(device);
    if (g_surroundWanted && !surround)
    {
        Log("audio: surround was asked for, but this device has no 5.1 speakers: it plays in stereo");
    }
    g_streamChannels = surround ? static_cast<int>(Surround::Channels) : 2;
    g_upmix = {};
    SDL_AudioSpec spec = {SDL_AUDIO_S16LE, g_streamChannels, static_cast<int>(SampleRate)};
    g_stream = SDL_OpenAudioDeviceStream(device, &spec, Callback, nullptr);
    if (g_stream == nullptr)
    {
        Log("audio: no audio device: %s", SDL_GetError());
        return false;
    }
    if (!g_paused)
    {
        SDL_ResumeAudioStreamDevice(g_stream);
    }
    Log("audio: playing at %u Hz %s on %s", SampleRate, surround ? "in 5.1 surround" : "in stereo",
        g_deviceName.empty() ? "the default device" : g_deviceName.c_str());
    return true;
}

void SoundInit()
{
    if (const char* levels = std::getenv("PS2_AUDIO_LEVELS"); levels != nullptr && levels[0] == '1')
    {
        g_logLevels = true;
        g_meterOn = true;
    }
    {
        std::lock_guard<std::recursive_mutex> lock(g_lock);
        Spu2::Reset();
    }
    if (!g_options.audioDump.empty())
    {
        g_wav = std::fopen(g_options.audioDump.c_str(), "wb");
        if (g_wav == nullptr)
        {
            Log("audio: can't write %s", g_options.audioDump.c_str());
        }
        else
        {
            WavHeader();
        }
    }
    if (!g_options.headless && !g_options.mute && OpenStream())
    {
        g_running = true;
        g_thread = std::thread(DeviceThread);
        return;
    }
    if (ReplayLockstep())
    {
        return;
    }
    g_running = true;
    g_thread = std::thread(Thread);
}

std::vector<std::string> SoundDevices()
{
    std::vector<std::string> names;
    // With --mute or --headless nothing is played, and nothing is asked of the system
    if (g_options.headless || g_options.mute || !StartAudio())
    {
        return names;
    }
    int count = 0;
    SDL_AudioDeviceID* ids = SDL_GetAudioPlaybackDevices(&count);
    for (int i = 0; ids != nullptr && i < count; i++)
    {
        if (const char* name = SDL_GetAudioDeviceName(ids[i]))
        {
            names.push_back(name);
        }
    }
    SDL_free(ids);
    return names;
}

// The stream closed and opened again (another device, or another count of channels). The maker's thread and the ring go on
// meanwhile; the callback takes no lock, so none is held here
static void Reopen()
{
    SDL_DestroyAudioStream(g_stream);
    g_stream = nullptr;
    if (!OpenStream())
    {
        Log("audio: the device didn't open: no sound plays until another is chosen");
    }
}

void SoundSetDevice(const std::string& name)
{
    if (name == g_deviceName)
    {
        return;
    }
    g_deviceName = name;
    if (g_stream != nullptr)
    {
        Reopen();
    }
}

void SoundSetSurround(bool on)
{
    if (g_surroundWanted.exchange(on) != on && g_stream != nullptr)
    {
        Reopen();
    }
}

bool SoundSurroundPlaying() { return g_stream != nullptr && g_streamChannels == static_cast<int>(Surround::Channels); }

const std::string& SoundDeviceName() { return g_deviceName; }

void SoundStop()
{
    // The device first: its callback would go on asking the ring for samples nobody makes any more
    if (g_stream != nullptr)
    {
        SDL_DestroyAudioStream(g_stream);
        g_stream = nullptr;
    }
    if (g_running)
    {
        g_running = false;
        g_thread.join();
    }
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    if (g_wav != nullptr)
    {
        WavHeader();
        std::fclose(g_wav);
        g_wav = nullptr;
        Log("audio: %.1f s written to %s", g_wavBytes / 4.0 / SampleRate, g_options.audioDump.c_str());
    }
}
}
