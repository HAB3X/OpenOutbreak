#include "picture_rate.h"

#include <time.h>

enum { KEPT = 64 };
static float times[KEPT];
static uint32_t count;
static int64_t last, since;                      // nanoseconds
static int32_t drawn, rate;

void picture_rate_note(void) {
    static const int64_t SECOND = 1000000000;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    int64_t now = t.tv_sec * SECOND + t.tv_nsec;
    if (last)
        times[count++ % KEPT] = (float)(now - last) / 1e6f;
    last = now;
    drawn++;
    if (now - since < SECOND / 2)
        return;
    rate = (int32_t)((drawn * SECOND + (now - since) / 2) / (now - since));
    since = now;
    drawn = 0;
}

int32_t picture_rate(void) { return rate; }

int32_t picture_rate_times(float *to, int32_t most) {
    int32_t there = count < KEPT ? (int32_t)count : KEPT;
    there = there < most ? there : most;
    for (int32_t i = 0; i < there; i++)
        to[i] = times[(count - (uint32_t)there + (uint32_t)i) % KEPT];
    return there;
}
