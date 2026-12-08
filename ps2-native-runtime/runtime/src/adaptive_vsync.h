// Adaptive v-sync for a window whose graphics interface has none of its own (Metal's layer only has on and off; so does OpenGL on
// macOS): pictures shown in step with the screen, a late one shown at once. A picture is late when the time since the last one
// came is longer than the usual by more than half a refresh: it missed the screen's refresh it was made for, and waiting for
// the next costs a whole one. The usual is the middle of the last few gaps, so a change of the game's own rate (30 pictures a
// second, 60, a pause) is the usual again after a few pictures.
#pragma once

#include <algorithm>
#include <array>

namespace Ps2
{
class AdaptiveVsync
{
public:
    // A picture came at this time (seconds): true when it is late (show it without waiting for the screen)
    bool Late(double now, double refresh)
    {
        const double gap = have_ ? now - last_ : 0.0;
        last_ = now;
        have_ = true;
        if (gap <= 0.0)
        {
            return false;
        }
        bool late = false;
        if (count_ >= MinimumGaps)
        {
            std::array<double, Gaps> sorted = gaps_;
            const int n = std::min(count_, static_cast<int>(Gaps));
            std::sort(sorted.begin(), sorted.begin() + n);
            late = gap > sorted[n / 2] + 0.5 * refresh;
        }
        gaps_[static_cast<size_t>(next_)] = gap;
        next_ = (next_ + 1) % static_cast<int>(Gaps);
        count_++;
        return late;
    }

    // Forgets the pictures seen (the window's rate or mode changed)
    void Reset()
    {
        have_ = false;
        count_ = 0;
        next_ = 0;
    }

private:
    static constexpr size_t Gaps = 9;
    static constexpr int MinimumGaps = 4;
    std::array<double, Gaps> gaps_ = {};
    double last_ = 0.0;
    bool have_ = false;
    int count_ = 0;
    int next_ = 0;
};
}
