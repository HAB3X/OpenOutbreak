// The console's clock, kept in decimal digits of 4 bits each.
#include "port.h"

#include <time.h>

ClockSettings clock_settings;

typedef struct ConsoleClock {
    uint8_t state, second, minute, hour, unused, day, month, year;
} ConsoleClock;

static uint8_t digits(int n) { return (uint8_t)(n / 10 << 4 | n % 10); }

int32_t GAME_CALL g_sceCdReadClock(uint32_t to) {
    time_t now = time(NULL);
    struct tm t = *localtime(&now);
    if (clock_settings.fixed) {     // the same in every run: 1 January 2004, 9 in the morning, and on with the screen refreshes
        int seconds = 9 * 3600 + (int)(tv_refreshes() / 60);
        t = (struct tm){.tm_year = 104, .tm_mday = 1, .tm_hour = seconds / 3600 % 24, .tm_min = seconds / 60 % 60, .tm_sec = seconds % 60};
    }
    *(ConsoleClock *)game_pointer(to) = (ConsoleClock){
        .second = digits(t.tm_sec), .minute = digits(t.tm_min), .hour = digits(t.tm_hour),
        .day = digits(t.tm_mday), .month = digits(t.tm_mon + 1), .year = digits(t.tm_year % 100),
    };
    return 1;
}

// Turns the console's time, Japan's, into the player's own. Ours is that already.
void GAME_CALL g_sceScfGetLocalTimefromRTC(uint32_t clock) { (void)clock; }
