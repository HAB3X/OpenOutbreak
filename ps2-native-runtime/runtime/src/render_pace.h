// How far the game's thread may run ahead of the render thread, and the wait that keeps it there (kernel.cpp makes the waits,
// render.cpp counts the pictures).
//
// A blank the game's thread takes itself always queues its picture and then waits until the render thread is at most two
// pictures behind. A blank it sleeps through is taken on the timer thread, which must not wait: its picture is dropped when two
// are already waiting. A game that sleeps through every blank (it waits for the vertical blank each frame, as most do) was
// therefore never held, and while the GPU was the slower side its drawing piled up without limit. The first thing that needs
// the GS's side up to date then waited for all of it: File 2's End of the Road stood still for 30 s as its opening ended.
// So a dropped picture leaves a wait owed, and the game's thread makes it at its next poll point.
#pragma once

#include <cstdint>

namespace Ps2
{
// The pictures the game's thread may be ahead of the render thread
constexpr std::uint64_t PicturesAhead = 2;

class OwedHold
{
public:
    // A blank was taken on the timer thread with the render thread `behind` pictures behind: at two its picture is dropped
    void BlankWhileAsleep(std::uint64_t behind) { owed_ = owed_ || behind >= PicturesAhead; }

    bool Owed() const { return owed_; }

    // The game's thread is at a poll point; `free`: it can wait here (it is the one running, outside a handler). Whether it
    // waits now
    bool Take(bool free)
    {
        if (!owed_ || !free)
        {
            return false;
        }
        owed_ = false;
        return true;
    }

private:
    bool owed_ = false;
};

// The pictures the render thread may still be behind when a wait ends. An owed wait ends one lower: the next blank's picture is
// then taken, not dropped again
constexpr std::uint64_t BehindAfterHold(bool owed) { return owed ? PicturesAhead - 1 : PicturesAhead; }
}
