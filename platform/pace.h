// When which picture is shown. The TV refreshes 59.94 times a second and the game's clock hangs on that. A PC's screen refreshes as often as it likes.
// Pure sums, without a clock or a screen: tests/pace_test.c plays both.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../drawing/picture_settings.h"

// How many refreshes of this screen make one of the TV's, or 0 when no whole number comes near. A PC's 60 Hz is 0.1% faster than the TV's 59.94;
// following it exactly is smoother than dropping a picture every 17 seconds.
int pace_whole_refreshes(double screen_rate, double tv_rate);
// How many different pictures are shown in one refresh of the TV, which is `refreshes` of the screen. 1 at 30 too, where it is the same one again.
int pace_pictures(FrameRate rate, int refreshes);

// The game's present step, as the TV counts it.
typedef struct StepTime {
    int refresh, refreshes;             // which refresh of the TV since all of the step was drawn, from 0, and how many it lasts
} StepTime;
// How far on the way to this step a picture is that is seen `through` of the present refresh, 0 to 1.
float pace_part(StepTime step, double through);

// After a picture that came late: which of the screen's `refreshes` is next, when this much of the TV's refresh is over. The pictures between are left out,
// so that the game keeps its speed.
int pace_next(int shown, int refreshes, double through);

// `due`: when the TV's last refresh should have been over. Whether the screen is so far behind that the next one has to pass without a picture.
bool pace_is_behind(int64_t due, int64_t now, int64_t refresh);
// When the refresh that is over now should have been: now, unless it took far longer. What it took longer is then made up for.
int64_t pace_due(int64_t due, int64_t now, int64_t refresh);

// ---- When the computer is too slow. Pictures that come late now and then look worse than fewer that come evenly. So when many are late there are fewer: half
// of 120, then 60, then each step of the game whole, then every second step whole, and so on. After a while more are tried again.

typedef struct PaceGuard {
    int level;                          // 0: as many as asked for
    int seen, late;                     // pictures of the present count
    bool tries;                         // the level is new and has to prove itself
    int64_t since, patience;            // nanoseconds: when the level began, and how long to wait before more are tried
    int64_t doubt;                      // when a count was the first with too many late, or 0. One long stop, as at a door or after loading, is no slow computer
} PaceGuard;
// From one picture to the next, in refreshes of the TV; a step of the game has two. `wanted` is that at level 0.
double pace_spacing(double wanted, int level);
// After each picture that was due. `late`: the card was still busy with others, or the processor needed longer than there was.
void pace_judge(PaceGuard *guard, bool late, double spacing, int64_t now);
// What is wanted at level 0. `screen` is how often the screen refreshes, 0 when nobody knows: never more pictures than that.
double pace_wanted(FrameRate rate, double screen, double tv);

// How evenly pictures come. Times are in nanoseconds.
void pace_note(int64_t shown, int64_t wanted);          // wanted: from the picture before
// `refresh` is the TV's; `refreshes` of them have passed in `time`.
void pace_print(int64_t refresh, uint32_t refreshes, int64_t time);
