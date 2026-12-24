// The sound's path to the device (the runtime's sound/ring.h, sound/gaps.h and sound/surround.h): the ring between the maker and
// the device, what the device gets when the ring runs dry, the cushion that grows, the volume's ramp, a stream that runs out of
// data, and the surround matrix. No sound device, no disc and no game needed.
#include "sound/gaps.h"
#include "sound/ring.h"
#include "sound/surround.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

using namespace Ps2;

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);              \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

namespace
{
// Frames numbered from `first`: left is the number, right its negative, so a lost, repeated or swapped frame shows
std::vector<int16_t> Counting(uint32_t first, uint32_t count)
{
    std::vector<int16_t> frames(count * 2);
    for (uint32_t i = 0; i < count; i++)
    {
        frames[i * 2] = static_cast<int16_t>((first + i) % 20000);
        frames[i * 2 + 1] = static_cast<int16_t>(-static_cast<int>((first + i) % 20000));
    }
    return frames;
}

// The biggest jump between one sample and the next in a channel: a click is a big one
int BiggestStep(const std::vector<int16_t>& frames, uint32_t channel, uint32_t channels = 2)
{
    int biggest = 0;
    for (size_t i = channels; i < frames.size(); i += channels)
    {
        biggest = std::max(biggest, std::abs(frames[i + channel] - frames[i - channels + channel]));
    }
    return biggest;
}

// ------------------------------------------------------------------------------------------------------------- the ring
void TestRing()
{
    SoundRing::Ring ring(1000);
    CHECK(ring.Capacity() == 1024);                              // rounded up to a power of two
    CHECK(ring.Filled() == 0 && ring.Room() == 1024);

    // What goes in comes out, in order, across the wrap (300 frames at a time through a 1024 frame ring, many times round)
    std::vector<int16_t> out(300 * 2);
    for (uint32_t round = 0; round < 50; round++)
    {
        const std::vector<int16_t> in = Counting(round * 300, 300);
        CHECK(ring.Write(in.data(), 300) == 300);
        CHECK(ring.Filled() == 300);
        CHECK(ring.Read(out.data(), 300) == 300);
        CHECK(out == in);
    }
    // A full ring takes only what fits and loses nothing it already has
    const std::vector<int16_t> lot = Counting(0, 2000);
    CHECK(ring.Write(lot.data(), 2000) == 1024);
    CHECK(ring.Room() == 0 && ring.Write(lot.data(), 10) == 0);
    std::vector<int16_t> all(1024 * 2);
    CHECK(ring.Read(all.data(), 5000) == 1024);                  // and gives only what it has
    CHECK(all == Counting(0, 1024));
    CHECK(ring.Read(all.data(), 10) == 0);

    // Two threads, as in the game: one makes, one plays, 200,000 frames with no lock. Every frame arrives once, in order
    SoundRing::Ring shared(512);
    constexpr uint32_t Total = 200000;
    std::thread maker([&] {
        uint32_t made = 0;
        while (made < Total)
        {
            const uint32_t count = std::min<uint32_t>(64, Total - made);
            const std::vector<int16_t> frames = Counting(made, count);
            made += shared.Write(frames.data(), count);          // (a part that didn't fit is made again: the numbers match)
        }
    });
    uint32_t played = 0, wrong = 0;
    std::vector<int16_t> got(48 * 2);
    while (played < Total)
    {
        const uint32_t count = shared.Read(got.data(), 48);
        for (uint32_t i = 0; i < count; i++)
        {
            const int expected = static_cast<int>((played + i) % 20000);
            wrong += got[i * 2] != expected || got[i * 2 + 1] != -expected;
        }
        played += count;
    }
    maker.join();
    CHECK(wrong == 0);
}

// ------------------------------------------------------------------------------------------------- the device's reader
void TestFeeder()
{
    constexpr uint32_t Fade = SoundRing::Feeder::FadeFrames;
    // Enough in the ring: the device gets exactly what was made, and nothing counts as a fault
    {
        SoundRing::Ring ring(4096);
        SoundRing::Feeder feeder;
        const std::vector<int16_t> in = Counting(100, 512);
        ring.Write(in.data(), 512);
        std::vector<int16_t> out(512 * 2);
        CHECK(!feeder.Feed(ring, out.data(), 512));
        CHECK(out == in && feeder.RanDry() == 0);
    }
    // Before any sound has arrived, an empty ring is silence and not a fault (the device starts before the first samples)
    {
        SoundRing::Ring ring(4096);
        SoundRing::Feeder feeder;
        std::vector<int16_t> out(256 * 2, 123);
        CHECK(!feeder.Feed(ring, out.data(), 256));
        CHECK(feeder.RanDry() == 0);
        CHECK(out == std::vector<int16_t>(256 * 2, 0));
    }
    // The ring runs dry in the middle of a loud sound: the device still gets every frame it asked for, the sound falls to
    // silence over the fade instead of in one step, and it comes back the same way
    {
        SoundRing::Ring ring(4096);
        SoundRing::Feeder feeder;
        const std::vector<int16_t> loud(200 * 2, 20000);
        ring.Write(loud.data(), 200);
        std::vector<int16_t> out(512 * 2, 77);
        CHECK(feeder.Feed(ring, out.data(), 512));               // a fault this time
        CHECK(feeder.RanDry() == 1);
        CHECK(out[199 * 2] == 20000);                            // what was there is untouched
        CHECK(out[(200 + Fade) * 2] == 0 && out[511 * 2 + 1] == 0); // then silence
        // No click: without the fade the step would be 20000; with it, about 20000 / 64 a sample
        CHECK(BiggestStep(out, 0) <= 20000 / static_cast<int>(Fade) + 1);
        CHECK(BiggestStep(out, 1) <= 20000 / static_cast<int>(Fade) + 1);

        // Still dry: silence, and another fault counted
        CHECK(feeder.Feed(ring, out.data(), 512));
        CHECK(out == std::vector<int16_t>(512 * 2, 0) && feeder.RanDry() == 2);

        // The sound returns: it rises over the fade, then is exactly what was made
        ring.Write(loud.data(), 200);
        std::vector<int16_t> back(200 * 2);
        CHECK(!feeder.Feed(ring, back.data(), 200));
        CHECK(back[0] == 0 && back[Fade * 2] == 20000 && back[199 * 2 + 1] == 20000);
        CHECK(BiggestStep(back, 0) <= 20000 / static_cast<int>(Fade) + 1);
        CHECK(feeder.RanDry() == 2);
    }
    // A fade that straddles two requests carries on where it was (the device asks in small pieces)
    {
        SoundRing::Ring ring(4096);
        SoundRing::Feeder feeder;
        const std::vector<int16_t> loud(10 * 2, 16000);
        ring.Write(loud.data(), 10);
        std::vector<int16_t> all;
        std::vector<int16_t> piece(20 * 2);
        for (int request = 0; request < 6; request++)
        {
            feeder.Feed(ring, piece.data(), 20);
            all.insert(all.end(), piece.begin(), piece.end());
        }
        CHECK(BiggestStep(all, 0) <= 16000 / static_cast<int>(Fade) + 1);
        CHECK(all[(10 + Fade) * 2] == 0);
    }
}

// ----------------------------------------------------------------------------------------------------------- the cushion
void TestCushion()
{
    SoundRing::Cushion cushion;
    CHECK(cushion.Target() == SoundRing::Cushion::StartFrames);
    CHECK(cushion.RanDry() == SoundRing::Cushion::StartFrames + SoundRing::Cushion::StepFrames);
    for (int i = 0; i < 100; i++)
    {
        cushion.RanDry();
    }
    CHECK(cushion.Target() == SoundRing::Cushion::MostFrames);   // it stops growing at the most
    // The ring output.cpp makes (twice the biggest cushion) always has room for a full cushion and a step more
    SoundRing::Ring ring(SoundRing::Cushion::MostFrames * 2);
    CHECK(ring.Capacity() >= SoundRing::Cushion::MostFrames + 256);
}

// The maker and the device together, as output.cpp runs them, with the maker stalled now and then (the game holding the
// sound lock). Returns how many of the device's requests found the ring dry
uint32_t Stalls(uint32_t stallEvery, uint32_t stallRequests, uint32_t requests)
{
    SoundRing::Ring ring(SoundRing::Cushion::MostFrames * 2);
    SoundRing::Feeder feeder;
    SoundRing::Cushion cushion;
    const std::vector<int16_t> step(256 * 2, 1000);
    std::vector<int16_t> out(256 * 2);
    uint32_t dry = 0;
    for (uint32_t request = 0; request < requests; request++)
    {
        // The maker's turn (output.cpp's DeviceThread): fill to the cushion, unless the lock is held
        const bool stalled = stallEvery != 0 && request % stallEvery < stallRequests;
        while (!stalled && ring.Filled() + 256 <= cushion.Target())
        {
            ring.Write(step.data(), 256);
        }
        // The device's turn: 256 frames (5.3 ms)
        if (feeder.Feed(ring, out.data(), 256))
        {
            cushion.RanDry();
            dry++;
        }
    }
    return dry;
}

void TestCushionAgainstStalls()
{
    // No stalls: never dry
    CHECK(Stalls(0, 0, 2000) == 0);
    // The maker held up for 3 requests in every 50 (16 ms at a time): the starting cushion of 21 ms rides it out
    CHECK(Stalls(50, 3, 5000) == 0);
    // Held up for 8 requests (43 ms): heard a few times at first, then the cushion has grown past it and it stops for good
    const uint32_t early = Stalls(50, 8, 5000);
    CHECK(early > 0 && early < 20);
    CHECK(Stalls(50, 8, 50000) == early);                        // ten times longer, not one more
}

// ------------------------------------------------------------------------------------------------------ the volume ramp
void TestGainRamp()
{
    // Full volume: the samples are not touched at all
    {
        SoundRing::GainRamp ramp;
        std::vector<int16_t> frames = Counting(5, 300);
        const std::vector<int16_t> before = frames;
        ramp.Apply(frames.data(), 300, 1.0f);
        CHECK(frames == before);
    }
    // The volume turned from full to off: one even slope over the block, no step; then silence
    {
        SoundRing::GainRamp ramp;
        std::vector<int16_t> frames(256 * 2, 20000);
        ramp.Apply(frames.data(), 256, 0.0f);
        CHECK(frames[0] > 19800 && frames[255 * 2] == 0);
        CHECK(BiggestStep(frames, 0) <= 20000 / 256 + 1);
        std::vector<int16_t> next(256 * 2, 20000);
        ramp.Apply(next.data(), 256, 0.0f);
        CHECK(next == std::vector<int16_t>(256 * 2, 0));
        // And back up from silence, again with no step
        std::vector<int16_t> up(256 * 2, 20000);
        ramp.Apply(up.data(), 256, 0.5f);
        CHECK(up[0] < 100 && std::abs(up[255 * 2] - 10000) <= 1);
        CHECK(BiggestStep(up, 1) <= 10000 / 256 + 1);
    }
    // A steady volume below full is a plain multiply
    {
        SoundRing::GainRamp ramp;
        std::vector<int16_t> first(64 * 2, 8000), frames(64 * 2, 8000);
        ramp.Apply(first.data(), 64, 0.25f);
        ramp.Apply(frames.data(), 64, 0.25f);
        CHECK(frames == std::vector<int16_t>(64 * 2, 2000));
    }
}

// --------------------------------------------------------------------------------------- a stream that runs out of data
void TestStreamGaps()
{
    using namespace StreamGaps;
    // A new sound: nothing stops, nothing resumes
    {
        Input input;
        CHECK(!input.Stops(true) && !input.Resumes());
        input.Mixed(true);
        CHECK(!input.Stops(true) && !input.Resumes());
    }
    // Playing, then one block missing, then back: a stop at the missing block, a resume at the next
    {
        Input input;
        input.Mixed(true);
        CHECK(input.Stops(false));
        input.Mixed(false);
        CHECK(!input.Stops(false));                              // it stops once, not at every silent block
        CHECK(input.Resumes());
        input.Mixed(true);
        CHECK(!input.Resumes());
    }
    // Back just inside half a second is the same sound; after longer it is a new one and is not faded
    {
        Input soon, late;
        soon.Mixed(true);
        late.Mixed(true);
        for (uint32_t block = 0; block < ResumeBlocks; block++)
        {
            soon.Mixed(false);
            late.Mixed(false);
        }
        CHECK(soon.Resumes());
        late.Mixed(false);
        CHECK(!late.Resumes());
        for (uint32_t block = 0; block < 100000; block++)
        {
            late.Mixed(false);
        }
        CHECK(!late.Resumes());                                  // however long: the count does not wrap round
    }
    // The input given to another stream: a new sound, even right after the last one stopped
    {
        Input input;
        input.Mixed(true);
        input.Mixed(false);
        input.Reused();
        CHECK(!input.Resumes());
    }
    // The fades themselves: the tail falls from the last sample to nothing with no step, and adds to what is there
    {
        std::vector<int32_t> sum(256, 500);
        Tail(sum.data(), 16000);
        CHECK(sum[0] - 500 > 15000 && sum[FadeSamples - 1] == 500 && sum[FadeSamples] == 500);
        for (uint32_t i = 1; i < FadeSamples; i++)
        {
            CHECK(sum[i - 1] - sum[i] <= 16000 / static_cast<int>(FadeSamples) + 1 && sum[i] <= sum[i - 1]);
        }
        std::vector<int32_t> negative(256, 0);
        Tail(negative.data(), -16000);
        CHECK(negative[0] < -15000 && negative[FadeSamples - 1] == 0);
        CHECK(FadeIn(16000, 0) == 0 && FadeIn(16000, FadeSamples / 2) == 8000);
        CHECK(FadeIn(16000, FadeSamples) == 16000 && FadeIn(-16000, 255) == -16000);
    }
}

// -------------------------------------------------------------------------------------------------------------- surround
void TestSurround()
{
    using namespace Surround;
    constexpr uint32_t Frames = 2000, Delay = Upmix::DelayFrames;
    auto run = [&](int left, int right) {
        std::vector<int16_t> stereo(Frames * 2), out(Frames * Channels);
        for (uint32_t i = 0; i < Frames; i++)
        {
            stereo[i * 2] = static_cast<int16_t>(left);
            stereo[i * 2 + 1] = static_cast<int16_t>(right);
        }
        Upmix upmix;
        upmix.Process(stereo.data(), Frames, out.data());
        return out;
    };
    const uint32_t settled = (Frames - 1) * Channels;            // the last frame: the delay and the filter have settled

    // Silence in, silence out
    CHECK(run(0, 0) == std::vector<int16_t>(Frames * Channels, 0));

    // The same in both channels (a voice in the middle): the centre has it, the surrounds have nothing
    {
        const std::vector<int16_t> out = run(10000, 10000);
        CHECK(out[settled + FrontLeft] == 10000 && out[settled + FrontRight] == 10000);
        CHECK(std::abs(out[settled + Centre] - 7070) <= 5);      // (10000 + 10000) x 0.354
        CHECK(out[settled + SurroundLeft] == 0 && out[settled + SurroundRight] == 0);
        CHECK(out[settled + Subwoofer] == 0);
    }
    // Opposite in the two channels (a sound for behind): the surrounds have it, the centre has nothing
    {
        const std::vector<int16_t> out = run(10000, -10000);
        CHECK(out[settled + Centre] == 0);
        CHECK(std::abs(out[settled + SurroundLeft] - 10000) <= 20);   // (10000 - -10000) x 0.5
        CHECK(out[settled + SurroundLeft] == out[settled + SurroundRight]);
        CHECK(out[settled + FrontLeft] == 10000 && out[settled + FrontRight] == -10000);
        // The surrounds are 10 ms late: nothing before the delay has passed, something just after
        CHECK(out[(Delay - 1) * Channels + SurroundLeft] == 0);
        CHECK(out[(Delay + 20) * Channels + SurroundLeft] > 9000);
    }
    // One channel only: fronts as they are, centre and surround each get their share, nothing is louder than full
    {
        const std::vector<int16_t> out = run(32767, 0);
        CHECK(out[settled + FrontLeft] == 32767 && out[settled + FrontRight] == 0);
        CHECK(std::abs(out[settled + Centre] - 11583) <= 5);
        CHECK(std::abs(out[settled + SurroundLeft] - 16383) <= 40);
    }
    // The loudest possible input never wraps round (a wrapped sample is the loudest click there is)
    {
        const std::vector<int16_t> out = run(32767, 32767);
        CHECK(out[settled + Centre] > 20000);
        const std::vector<int16_t> behind = run(32767, -32768);
        CHECK(behind[settled + SurroundLeft] > 30000);
    }
    // The treble cut on the surrounds: a difference that flips every sample (24 kHz) is nearly gone, a slow one passes
    {
        std::vector<int16_t> stereo(Frames * 2), out(Frames * Channels);
        for (uint32_t i = 0; i < Frames; i++)
        {
            stereo[i * 2] = i % 2 ? 10000 : -10000;
            stereo[i * 2 + 1] = static_cast<int16_t>(-stereo[i * 2]);
        }
        Upmix upmix;
        upmix.Process(stereo.data(), Frames, out.data());
        CHECK(std::abs(out[settled + SurroundLeft]) < 5000);     // under half of the 10000 a slow difference gives
    }
}
}

int main()
{
    TestRing();
    TestFeeder();
    TestCushion();
    TestCushionAgainstStalls();
    TestGainRamp();
    TestStreamGaps();
    TestSurround();
    if (g_failures != 0)
    {
        std::printf("sound_output: %d checks failed\n", g_failures);
        return 1;
    }
    std::printf("sound_output: all checks passed\n");
    return 0;
}
