// Tests of platform/pace.c, with a made-up screen and a made-up graphics card: no clock and no window.
#include "../platform/pace.h"

#include <math.h>
#include <stdio.h>

static const double TV = 59.94;
static int passed, failed;

static void check(bool good, const char *what) {
    passed += good;
    failed += !good;
    if (!good)
        printf("FAIL: %s\n", what);
}

static void test_screens(void) {
    check(pace_whole_refreshes(60, TV) == 1 && pace_whole_refreshes(59.94, TV) == 1, "a screen of 60 is the TV's own");
    check(pace_whole_refreshes(120, TV) == 2 && pace_whole_refreshes(240, TV) == 4, "120 and 240 are twice and four times");
    check(!pace_whole_refreshes(144, TV) && !pace_whole_refreshes(165, TV) && !pace_whole_refreshes(75, TV) && !pace_whole_refreshes(0, TV), "144, 165, 75 and none have the clock instead");
    check(pace_pictures(RATE_60, 2) == 1 && pace_pictures(RATE_120, 2) == 2 && pace_pictures(RATE_120, 4) == 2 && pace_pictures(RATE_OF_SCREEN, 4) == 4, "as many pictures as asked for");
    check(pace_pictures(RATE_120, 1) == 1, "never more than the screen can show");
}

static void test_parts(void) {
    bool even = true;
    for (int refresh = 0; refresh < 2; refresh++)
        for (int i = 0; i < 2; i++)
            even &= fabsf(pace_part((StepTime){refresh, 2}, (i + 1) / 2.0) - (float)(refresh * 2 + i + 1) / 4) < 1e-6f;
    check(even, "at 120 a step has the parts 1/4, 1/2, 3/4 and 1");
    check(pace_part((StepTime){0, 1}, 1) == 1 && pace_part((StepTime){3, 2}, 0.5) == 1, "a step that lasts longer stays at its end");
}

// A card that needs `needed` of the screen's refreshes for a picture; showing waits for the next refresh. How long do 1000 refreshes of the TV take, as
// a part of what they should?
static double played(double needed, int shows, int *pictures) {
    const int64_t REFRESH = 16683350, SCREEN = REFRESH / shows;
    int64_t time = 0, due = 0;
    for (int refresh = 0; refresh < 1000; refresh++) {
        int64_t start = time;
        if (!pace_is_behind(due, start, REFRESH))
            for (int i = 0; i < shows; i = pace_next(i, shows, (double)(time - start) / (double)REFRESH), (*pictures)++)
                time = ((int64_t)((double)time + needed * (double)SCREEN) / SCREEN + 1) * SCREEN;
        due = pace_due(due, time, REFRESH);
    }
    return (double)time / (double)REFRESH / 1000;
}

static bool keeps_speed(double needed, int shows, int least, int most) {
    int pictures = 0;
    double took = played(needed, shows, &pictures);
    return fabs(took - 1) < 0.003 && pictures >= least && pictures <= most;
}

static void test_slow_card(void) {
    check(keeps_speed(0.3, 1, 1000, 1000) && keeps_speed(0.3, 2, 2000, 2000), "a quick card shows every picture in its time");
    check(keeps_speed(1.2, 1, 450, 700), "a card too slow for 60 shows fewer pictures, and the game keeps its speed");
    check(keeps_speed(1.2, 2, 900, 1400), "the same at 120");
    check(keeps_speed(3.2, 4, 900, 1400), "the same at 240");
}

static void test_wanted(void) {
    check(pace_wanted(RATE_60, 60, TV) == 1 && pace_wanted(RATE_60, 144, TV) == 1 && pace_wanted(RATE_120, 120, TV) == 0.5, "60 and 120 where the screen has them");
    check(pace_wanted(RATE_120, 60, TV) == 1 && fabs(pace_wanted(RATE_120, 75, TV) - TV / 75) < 1e-9 && pace_wanted(RATE_FREE, 60, TV) == 1, "never more than the screen shows");
    check(fabs(pace_wanted(RATE_OF_SCREEN, 144, TV) - TV / 144) < 1e-9 && pace_wanted(RATE_OF_SCREEN, 240, TV) == 0.25, "as often as the screen");
    check(pace_spacing(0.5, 1) == 1 && pace_spacing(0.5, 2) == 2 && pace_spacing(1, 1) == 2 && pace_spacing(1, 2) == 2 && pace_spacing(TV / 144, 1) == 0.5, "each level has fewer");
}

// A card that needs `needed` milliseconds a picture and takes two at once, as tv.c uses it, for so many seconds. The guard goes on from call to call.
// Answers the time between the pictures of the last five seconds if all are the same, else 0.
static double evenly(PaceGuard *guard, double needed, int seconds, double wanted) {
    const double REFRESH = 1000 / TV;
    static double time, finished;
    double last = 0, apart = 0, end = time + seconds * 1000.0;
    bool even = true;
    while (time < end) {
        double spacing = pace_spacing(wanted, guard->level);
        bool busy = finished - time > needed;           // the one before the last is not finished
        pace_judge(guard, busy, spacing, (int64_t)(time * 1e6));
        if (!busy) {
            finished = fmax(finished, time) + needed;
            if (time > end - 5000 && last > 0) {
                even &= apart == 0 || fabs(time - last - apart) < 0.01;
                apart = time - last;
            }
            last = time;
        } else if (time > end - 5000) {
            even = false;
        }
        time += spacing * REFRESH;
    }
    return even ? apart / REFRESH : 0;
}

static void test_too_slow(void) {
    PaceGuard guard = {0};
    check(fabs(evenly(&guard, 5, 30, 1) - 1) < 0.01 && guard.level == 0, "a quick card keeps 60");
    check(fabs(evenly(&guard, 18, 600, 1) - 2) < 0.01, "a card a little too slow for 60 shows each step whole, evenly");
    evenly(&guard, 45, 600, 1);
    check(pace_spacing(1, guard.level) == 2, "one too slow for that is still asked for 30");
    check(fabs(evenly(&guard, 5, 700, 1) - 1) < 0.01, "when it is quick again, 60 comes back");
    guard = (PaceGuard){0};
    check(fabs(evenly(&guard, 12, 600, 0.5) - 1) < 0.01, "too slow for 120 is 60");
}

// One long stop makes several pictures late in a row; a slow computer goes on being late.
static void test_one_stop(void) {
    enum { FRAME = 16683350, STOP = 12 };
    PaceGuard guard = {0};
    int64_t time = FRAME;
    for (int i = 0; i < 3000; i++, time += FRAME)
        pace_judge(&guard, i % 1000 < STOP, 1, time);
    check(guard.level == 0, "a long stop now and then leaves the rate as it is");
    for (int i = 0; i < 90; i++, time += FRAME)
        pace_judge(&guard, i % 3 == 0, 1, time);
    check(guard.level == 1, "a computer that is late all the time has fewer within a second and a half");
}

int main(void) {
    test_screens();
    test_parts();
    test_slow_card();
    test_wanted();
    test_too_slow();
    test_one_stop();
    printf("%d passed, %d failed\n", passed, failed);
    return failed != 0;
}
