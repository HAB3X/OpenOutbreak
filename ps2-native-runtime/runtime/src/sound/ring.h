// What stands between the sound's maker and the sound device (output.cpp), kept apart from both so it can be tested alone.
//
// Why it exists. The device asks for samples on its own thread, a few milliseconds' worth at a time, and must get them at
// once: whatever it does not get in time is heard as a click or a crackle. Making the samples means taking the sound lock,
// and the game's side holds that lock while it answers the sound driver's calls. When samples were made inside the
// device's own request, every moment the game held the lock was a moment the device waited, with nothing ahead to play.
// Now a thread of the runtime's makes the samples a little ahead of time into the Ring here, and the device's request only
// copies them out. The cushion between the two is the time the game may hold the lock without being heard.
//
//   Ring     the samples made ahead: one thread writes, one thread reads, no lock
//   Feeder   the device's side: copies out of the ring, and when the ring runs dry fades to silence instead of stopping dead
//   Cushion  how far ahead to keep: it starts small (little delay) and grows each time the ring ran dry
//   GainRamp the volume applied without a step when it changes
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <vector>

namespace Ps2::SoundRing
{
// Stereo frames (left, right; 16 bit) in a ring. One thread may Write while another Reads; neither waits for the other
class Ring
{
public:
    // The capacity is rounded up to a power of two, so a position wraps with a mask
    explicit Ring(uint32_t frames)
    {
        uint32_t capacity = 1;
        while (capacity < frames)
        {
            capacity <<= 1;
        }
        m_samples.resize(static_cast<size_t>(capacity) * 2);
        m_mask = capacity - 1;
    }
    uint32_t Capacity() const { return m_mask + 1; }
    // Frames waiting to be read. The counters only ever grow (and wrap together), so their difference is the fill
    uint32_t Filled() const { return m_written.load(std::memory_order_acquire) - m_read.load(std::memory_order_acquire); }
    uint32_t Room() const { return Capacity() - Filled(); }

    // The maker's side: as many of the frames as there is room for; returns how many were taken
    uint32_t Write(const int16_t* frames, uint32_t count)
    {
        count = std::min(count, Room());
        const uint32_t at = m_written.load(std::memory_order_relaxed);
        for (uint32_t i = 0; i < count; i++)
        {
            const size_t slot = static_cast<size_t>((at + i) & m_mask) * 2;
            m_samples[slot] = frames[i * 2];
            m_samples[slot + 1] = frames[i * 2 + 1];
        }
        // Published only after the samples are in place, so the reader never sees a frame half written
        m_written.store(at + count, std::memory_order_release);
        return count;
    }

    // The device's side: as many frames as are waiting, up to `count`; returns how many were given
    uint32_t Read(int16_t* frames, uint32_t count)
    {
        count = std::min(count, Filled());
        const uint32_t at = m_read.load(std::memory_order_relaxed);
        for (uint32_t i = 0; i < count; i++)
        {
            const size_t slot = static_cast<size_t>((at + i) & m_mask) * 2;
            frames[i * 2] = m_samples[slot];
            frames[i * 2 + 1] = m_samples[slot + 1];
        }
        m_read.store(at + count, std::memory_order_release);
        return count;
    }

private:
    std::vector<int16_t> m_samples;
    uint32_t m_mask = 0;
    std::atomic<uint32_t> m_written{0};
    std::atomic<uint32_t> m_read{0};
};

// The device's side of the ring. A request the ring can't fill is finished with a short fade from the last sample down to
// silence, and the sound's return is faded in: a gap is then a brief dip, not the click a sudden jump to zero makes
class Feeder
{
public:
    // The fade's length: 64 frames is 1.3 ms at 48 kHz, long enough to make no click and too short to hear as a fade
    static constexpr uint32_t FadeFrames = 64;

    // Fills `out` with `count` frames. Returns true when the ring ran dry during this request (only once sound has started:
    // the silence before the first samples arrive is not a fault)
    bool Feed(Ring& ring, int16_t* out, uint32_t count)
    {
        const uint32_t got = ring.Read(out, count);
        // Coming back from a gap: the first frames rise from silence
        for (uint32_t i = 0; i < got && m_fadeIn > 0; i++, m_fadeIn--)
        {
            const int32_t step = static_cast<int32_t>(FadeFrames - m_fadeIn);
            out[i * 2] = static_cast<int16_t>(out[i * 2] * step / static_cast<int32_t>(FadeFrames));
            out[i * 2 + 1] = static_cast<int16_t>(out[i * 2 + 1] * step / static_cast<int32_t>(FadeFrames));
        }
        if (got > 0)
        {
            m_started = true;
            m_last[0] = out[(got - 1) * 2];
            m_last[1] = out[(got - 1) * 2 + 1];
            m_fadeOut = FadeFrames;
        }
        if (got == count)
        {
            return false;
        }
        // The ring is dry: the rest of the request is the last sample fading to zero, then zero
        for (uint32_t i = got; i < count; i++)
        {
            if (m_fadeOut > 0)
            {
                m_fadeOut--;
            }
            out[i * 2] = static_cast<int16_t>(m_last[0] * static_cast<int32_t>(m_fadeOut) / static_cast<int32_t>(FadeFrames));
            out[i * 2 + 1] = static_cast<int16_t>(m_last[1] * static_cast<int32_t>(m_fadeOut) / static_cast<int32_t>(FadeFrames));
        }
        m_fadeIn = FadeFrames;
        const bool fault = m_started;
        if (fault)
        {
            m_ranDry++;
        }
        return fault;
    }
    // Requests the ring could not fill since the start
    uint32_t RanDry() const { return m_ranDry; }

private:
    int32_t m_last[2] = {0, 0};
    uint32_t m_fadeOut = 0;
    uint32_t m_fadeIn = 0;
    bool m_started = false;
    uint32_t m_ranDry = 0;
};

// How many frames the maker keeps ahead of the device. Small to begin with, because every frame ahead is delay between the
// game and the ear; each time the ring runs dry it grows a step, so a slower or busier machine settles on what it needs.
// It never shrinks within a run: a cushion that was needed once will be needed again
class Cushion
{
public:
    // 1024 frames is 21 ms at 48 kHz; the most, 4096, is 85 ms
    static constexpr uint32_t StartFrames = 1024, StepFrames = 256, MostFrames = 4096;
    uint32_t Target() const { return m_target.load(std::memory_order_relaxed); }
    // The ring ran dry: a bigger cushion from now on. Returns the new target
    uint32_t RanDry()
    {
        const uint32_t grown = std::min(Target() + StepFrames, MostFrames);
        m_target.store(grown, std::memory_order_relaxed);
        return grown;
    }

private:
    std::atomic<uint32_t> m_target{StartFrames};
};

// A volume applied to a block of frames. When the volume has changed since the last block it moves there evenly across
// the block, sample by sample; a volume that jumps in one step is heard as a click ("zipper noise" when a slider is dragged)
class GainRamp
{
public:
    void Apply(int16_t* frames, uint32_t count, float target)
    {
        if (count == 0)
        {
            return;
        }
        if (m_current == target && target >= 1.0f)
        {
            // Full volume and steady: the samples are left exactly as made
            return;
        }
        const float step = (target - m_current) / static_cast<float>(count);
        float gain = m_current;
        for (uint32_t i = 0; i < count; i++)
        {
            gain += step;
            frames[i * 2] = static_cast<int16_t>(static_cast<float>(frames[i * 2]) * gain);
            frames[i * 2 + 1] = static_cast<int16_t>(static_cast<float>(frames[i * 2 + 1]) * gain);
        }
        m_current = target;
    }

private:
    float m_current = 1.0f;
};
}
