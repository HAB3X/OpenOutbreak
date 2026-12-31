#include "speed.h"

#include <time.h>

#include "comfort.h"
#include "player.h"
#include "port.h"

int32_t GAME_CALL g_port_goes_through_door(void);           // port/play/doors.c
int32_t GAME_CALL g_port_plays_alone(void);

// A room that takes longer than this to load is waited for with pictures, so that the window never seems dead.
static bool is_too_long(bool hides) {
    enum { LONGEST = 3 };                                   // seconds
    static time_t since;
    time_t now = time(NULL);
    if (!hides)
        since = now;
    return now - since > LONGEST;
}

static int fast_forward(void) {
    static const int TIMES[] = {1, 2, 4};
    int times = TIMES[comfort_now(COMFORT_FAST_FORWARD)];
    return times > 1 && player_goes_fast() && g_port_plays_alone() ? times : 1;
}

int speed_now(void) {
    enum { FAST = 3 };
    int doors = comfort_now(COMFORT_DOORS);
    bool passes = doors != DOORS_ORIGINAL && g_port_goes_through_door(), hides = passes && doors == DOORS_INSTANT;
    return is_too_long(hides) ? 1 : hides ? 0 : passes ? FAST : fast_forward();
}
