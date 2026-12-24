// The wait a dropped picture leaves owed to the game's thread (ps2-native-runtime/runtime/src/render_pace.h): no disc needed
#include "render_pace.h"

#include <algorithm>
#include <cstdio>
#include <deque>

static int g_failures = 0;
#define CHECK(condition)                                                              \
    do                                                                                \
    {                                                                                 \
        if (!(condition))                                                             \
        {                                                                             \
            std::printf("FAILED line %d: %s\n", __LINE__, #condition);                \
            g_failures++;                                                             \
        }                                                                             \
    } while (0)

// A game that sleeps through every blank and draws one frame after each, with a render thread that needs `blanksAFrame` blanks
// to draw one: the most frames of drawing that were ever waiting, over `blanks` blanks. `paced`: the owed wait is made
static int MostDrawingWaiting(int blanksAFrame, int blanks, bool paced)
{
    enum Item { Drawing, Picture };
    std::deque<Item> queue;
    Ps2::OwedHold hold;
    bool waiting = false;
    int most = 0, work = 0;
    const auto pictures = [&queue] { return static_cast<std::uint64_t>(std::count(queue.begin(), queue.end(), Picture)); };
    for (int blank = 0; blank < blanks; blank++)
    {
        // The render thread: a frame's drawing takes its blanks, a picture none
        if (!queue.empty() && queue.front() == Drawing && ++work >= blanksAFrame)
        {
            queue.pop_front();
            work = 0;
        }
        while (!queue.empty() && queue.front() == Picture)
        {
            queue.pop_front();
        }
        // The timer thread takes the blank: its picture is queued unless two are waiting
        const std::uint64_t behind = pictures();
        hold.BlankWhileAsleep(behind);
        if (behind < Ps2::PicturesAhead)
        {
            queue.push_back(Picture);
        }
        // The game's thread wakes: it makes an owed wait first, then draws its frame
        waiting = waiting || (paced && hold.Take(true));
        if (waiting && pictures() <= Ps2::BehindAfterHold(true))
        {
            waiting = false;
        }
        if (!waiting)
        {
            queue.push_back(Drawing);
        }
        most = std::max(most, static_cast<int>(std::count(queue.begin(), queue.end(), Drawing)));
    }
    return most;
}

int main()
{
    {
        // Nothing is owed while the render thread keeps up; a blank that finds two pictures waiting leaves one wait
        Ps2::OwedHold hold;
        hold.BlankWhileAsleep(0);
        hold.BlankWhileAsleep(1);
        CHECK(!hold.Owed());
        CHECK(!hold.Take(true));
        hold.BlankWhileAsleep(2);
        hold.BlankWhileAsleep(0);
        CHECK(hold.Owed());
        // Not made where the thread cannot wait (inside a handler, or on the timer thread); made once where it can
        CHECK(!hold.Take(false));
        CHECK(hold.Owed());
        CHECK(hold.Take(true));
        CHECK(!hold.Owed());
        CHECK(!hold.Take(true));
    }
    // An owed wait ends with room for the next blank's picture; the wait of a blank the game's thread took itself ends at two
    CHECK(Ps2::BehindAfterHold(true) < Ps2::PicturesAhead);
    CHECK(Ps2::BehindAfterHold(false) == Ps2::PicturesAhead);
    // A render thread as fast as the game: nothing piles up either way
    CHECK(MostDrawingWaiting(1, 3600, true) <= 2);
    CHECK(MostDrawingWaiting(1, 3600, false) <= 2);
    // A render thread three times slower (End of the Road's opening on this Mac): without the wait the drawing piles up for as
    // long as the scene lasts (a minute here: 2400 frames behind), with it the game's thread stays a few frames ahead
    CHECK(MostDrawingWaiting(3, 3600, false) > 2000);
    CHECK(MostDrawingWaiting(3, 3600, true) <= 4);
    CHECK(MostDrawingWaiting(10, 3600, true) <= 4);
    if (g_failures == 0)
    {
        std::printf("render pace: all checks passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
