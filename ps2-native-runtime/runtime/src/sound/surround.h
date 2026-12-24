// Stereo to 5.1 speakers (output.cpp's optional surround output).
//
// The games only ever make two channels. A PS2 game's surround was carried inside those two (Dolby Surround / Pro Logic):
// sound meant for the middle is the same in both, and sound meant for behind is in both but upside down in one. A receiver
// took them apart again. This is that taking apart, the plain "passive matrix" every such receiver has:
//   front left, front right   the two channels as they are (so nothing is lost for a mix that was plain stereo)
//   centre                    what the two have in common: (left + right), turned down
//   both surrounds            what differs between them: (left - right), turned down, with the treble taken off and 10 ms
//                             late, as Dolby Surround decoders do so that leaked voices stay in front
//   subwoofer                 silent: the mix has no channel of its own for it, and a 5.1 system sends the speakers' bass there
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace Ps2::Surround
{
constexpr uint32_t Channels = 6;
// SDL's order for 5.1: front left, front right, centre, subwoofer, surround left, surround right
enum : uint32_t
{
    FrontLeft,
    FrontRight,
    Centre,
    Subwoofer,
    SurroundLeft,
    SurroundRight,
};

class Upmix
{
public:
    // The surrounds' delay: 480 frames is 10 ms at 48 kHz
    static constexpr uint32_t DelayFrames = 480;
    // Centre: (left + right) x 0.354, which is the sum at half and then 3 dB down. Surround: (left - right) x 0.5
    static constexpr int32_t CentreGain = 362, SurroundGain = 512, GainOne = 1024;
    // The surrounds' treble cut: a one-pole low-pass at about 7 kHz (each sample moves 0.6 of the way to the new value)
    static constexpr int32_t LowPassStep = 614;

    // `frames` stereo frames in, the same number of six-channel frames out
    void Process(const int16_t* stereo, uint32_t frames, int16_t* out)
    {
        for (uint32_t i = 0; i < frames; i++)
        {
            const int32_t left = stereo[i * 2], right = stereo[i * 2 + 1];
            // The difference, low-passed, goes into the delay line; what comes out of the line is what was put in 10 ms ago
            const int32_t difference = (left - right) * SurroundGain / GainOne;
            m_lowPassed += (difference - m_lowPassed) * LowPassStep / GainOne;
            const int32_t surround = m_delay[m_at];
            m_delay[m_at] = static_cast<int16_t>(std::clamp(m_lowPassed, -0x8000, 0x7FFF));
            m_at = (m_at + 1) % DelayFrames;
            int16_t* frame = out + static_cast<size_t>(i) * Channels;
            frame[FrontLeft] = static_cast<int16_t>(left);
            frame[FrontRight] = static_cast<int16_t>(right);
            frame[Centre] = static_cast<int16_t>(std::clamp((left + right) * CentreGain / GainOne, -0x8000, 0x7FFF));
            frame[Subwoofer] = 0;
            frame[SurroundLeft] = static_cast<int16_t>(surround);
            frame[SurroundRight] = static_cast<int16_t>(surround);
        }
    }

private:
    std::array<int16_t, DelayFrames> m_delay = {};
    uint32_t m_at = 0;
    int32_t m_lowPassed = 0;
};
}
