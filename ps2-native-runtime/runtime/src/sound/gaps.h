// A stream that runs out of data (used by the ADX driver's mixer, iop/cri_psm.cpp; apart from it so it can be tested alone).
//
// The ADX module mixes a stream only when a whole block of 256 samples is waiting; a stream with less is left out of that
// block. On the PS2 that only happens when a stream ends. Here the game's side can fall behind the sound (a slow frame, a
// disc read, the first use of a shader), and then a stream that is still playing misses a block or two: its sound jumps to
// silence and back, which is heard as a click or a crackle.
//
// This is containment, not a cure: the missing samples do not exist yet, so nothing can play them. What is done is to take
// the jump out: where a stream stops, its last sample fades to silence (Tail), and where it comes back soon after, it
// fades in (FadeIn). A stream that starts after a longer silence is a new sound and is left exactly as made. The cause
// stays open: the stream's data is moved once a vertical blank on the game's side, so it follows the game's pace
#pragma once

#include <algorithm>
#include <cstdint>

namespace Ps2::StreamGaps
{
constexpr uint32_t FadeSamples = 64;     // 1.3 ms at 48 kHz: no click, and too short to hear as a fade
constexpr uint32_t ResumeBlocks = 94;    // half a second of 256 sample blocks: back sooner is the same sound going on

// Sample number `index` of a block that fades in: the first FadeSamples rise from silence, the rest are as they were
inline int32_t FadeIn(int32_t sample, uint32_t index)
{
    return index < FadeSamples ? sample * static_cast<int32_t>(index) / static_cast<int32_t>(FadeSamples) : sample;
}

// A stream's last sample fading to silence, added to the start of the block after it stopped (`sum` has at least
// FadeSamples samples)
inline void Tail(int32_t* sum, int32_t last)
{
    for (uint32_t i = 0; i < FadeSamples; i++)
    {
        sum[i] += last * static_cast<int32_t>(FadeSamples - 1 - i) / static_cast<int32_t>(FadeSamples);
    }
}

// One mixer input's history, block by block: enough to tell a stop, a return from a gap and a new sound apart
class Input
{
public:
    // Whether this block (which has data when `has`) is where the input stopped: it had a block last time and has none now
    bool Stops(bool has) const { return m_fed && !has; }
    // Whether this block, which has data, is a return from a gap: it had none last time, and stopped not long ago
    bool Resumes() const { return !m_fed && m_missing != 0 && m_missing <= ResumeBlocks; }
    // The block is mixed: remembered for the next one
    void Mixed(bool has)
    {
        // (an input silent for a very long time stops counting, so the count can't wrap round to "just now")
        m_missing = has ? 0 : std::min(m_missing + 1, ResumeBlocks + 1);
        m_fed = has;
    }
    // The input was given to another stream: what comes next is a new sound, whatever the last one did
    void Reused() { m_missing = 0; }

private:
    bool m_fed = false;
    uint32_t m_missing = 0;
};
}
