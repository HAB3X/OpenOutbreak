// How long this thread has worked, and waiting: a count in steps longer than a picture once made every Windows PC look too slow.
#include "../platform/full_speed.h"

#include <stdio.h>
#include <time.h>

static int64_t now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * (int64_t)1000000000 + t.tv_nsec;
}

static void work_for(int64_t nanoseconds) {
    for (int64_t until = now() + nanoseconds; now() < until;)
        ;
}

int main(void) {
    enum { MILLISECOND = 1000000, PICTURES = 120, APART = 8 * MILLISECOND, WORK = 2 * MILLISECOND };
    int too_much = 0, late = 0;
    keep_full_speed();
    thread_work();
    work_for(20 * MILLISECOND);
    for (int64_t i = 0, before = thread_work(); i < PICTURES; i++) {
        int64_t began = now();
        work_for(WORK);
        wait_for(APART - WORK);
        late += now() - began > APART * 3 / 2;
        int64_t worked = thread_work();
        too_much += worked - before > APART;
        before = worked;
    }
    printf("%d of %d pictures seemed too much work, %d came late\n", too_much, PICTURES, late);
    return too_much > 2;
}
