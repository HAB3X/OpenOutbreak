#include "pace.h"

#include <math.h>
#include <stdio.h>

int pace_whole_refreshes(double screen_rate, double tv_rate) {
    const double NEAR = 0.005;
    double times = screen_rate / tv_rate, whole = round(times);
    return whole >= 1 && fabs(times - whole) < NEAR * whole ? (int)whole : 0;
}

int pace_pictures(FrameRate rate, int refreshes) {
    int most = rate == RATE_30 || rate == RATE_60 ? 1 : rate == RATE_120 ? 2 : refreshes;
    return most < refreshes ? most : refreshes;
}

float pace_part(StepTime step, double through) {
    double part = (step.refresh + through) / step.refreshes;
    return part < 1 ? (float)part : 1;
}

int pace_next(int shown, int refreshes, double through) {
    // Half a refresh of the screen late is still the usual trembling of clocks.
    int due = (int)floor(through * refreshes + 0.5);
    return due > shown + 1 ? due : shown + 1;
}

bool pace_is_behind(int64_t due, int64_t now, int64_t refresh) { return now - due > refresh / 2; }

int64_t pace_due(int64_t due, int64_t now, int64_t refresh) {
    int64_t apart = now - (due + refresh);
    return apart <= refresh / 2 && apart >= -refresh / 2 ? now : due + refresh;
}

// ---- Too slow -----------------------------------------------------------------------------------------------------------------------

static const double FEWEST = 2;

// Never fewer than 30 a second, one for each of the game's own steps: a card that cannot draw even those leaves pictures out by itself.
double pace_spacing(double wanted, int level) {
    double spacing = wanted;
    while (level-- > 0)
        spacing = spacing < 0.5 ? 0.5 : spacing < 1 ? 1 : spacing < FEWEST ? FEWEST : spacing;
    return spacing;
}

double pace_wanted(FrameRate rate, double screen, double tv) {
    const double UNKNOWN = 0.25;                // 240 a second
    double wanted = rate == RATE_30 ? 2 : rate == RATE_60 ? 1 : rate == RATE_120 ? 0.5 : 0, least = screen > 0 ? tv / screen : wanted > 0 ? wanted : UNKNOWN;
    wanted = wanted > least ? wanted : least;
    double refreshes = 1 / wanted;              // a screen of 60 Hz is a little faster than the TV; the difference is not worth a picture
    return wanted < 1.5 && fabs(refreshes - round(refreshes)) < 0.005 * refreshes ? 1 / round(refreshes) : wanted;
}

void pace_judge(PaceGuard *guard, bool late, double spacing, int64_t now) {
    enum { COUNTED = 60, MOST_LATE = 3, COUNTED_ON_TRIAL = 40, MOST_LATE_ON_TRIAL = 0 };
    static const int64_t SECOND = 1000000000, FIRST_PATIENCE = 5 * SECOND, LONGEST_PATIENCE = 160 * SECOND, ONE_STOP = SECOND / 2;
    int counted = guard->tries ? COUNTED_ON_TRIAL : COUNTED, most = guard->tries ? MOST_LATE_ON_TRIAL : MOST_LATE;
    if (!guard->patience)
        guard->patience = FIRST_PATIENCE;
    if (guard->doubt && now - guard->doubt < ONE_STOP)
        return;                                        // still the same stop
    guard->seen++;
    guard->late += late;
    if (guard->late > most && spacing >= FEWEST) {
        guard->seen = guard->late = 0;                 // it stays at the fewest, and more are tried once it keeps up
        guard->since = now;
    } else if (guard->late > most && !guard->tries && !guard->doubt) {
        guard->seen = guard->late = 0;                 // it has to be so again
        guard->doubt = now ? now : 1;
    } else if (guard->late > most) {
        if (guard->tries && guard->patience < LONGEST_PATIENCE)
            guard->patience *= 2;               // it was too early
        *guard = (PaceGuard){.level = guard->level + 1, .since = now, .patience = guard->patience};
    } else if (guard->seen >= counted) {
        bool good = guard->late <= 1;
        guard->seen = guard->late = 0;
        guard->tries = false;
        guard->doubt = 0;
        if (good && guard->level && now - guard->since > guard->patience)
            *guard = (PaceGuard){.level = guard->level - 1, .tries = true, .since = now, .patience = guard->patience};
    }
}

// ---- How evenly ---------------------------------------------------------------------------------------------------------------------

enum { GAPS = 16 };                             // counted by their length in half refreshes of the TV; the last counts all longer ones
static struct {
    int64_t last, sum, longest;
    uint32_t count, late, gaps[GAPS + 1];
} noted;

void pace_note(int64_t shown, int64_t wanted) {
    static const int64_t HALF_REFRESH = 8341675;
    if (noted.last) {
        int64_t apart = shown - noted.last, halves = (apart + HALF_REFRESH / 2) / HALF_REFRESH;
        noted.sum += apart;
        noted.count++;
        noted.late += apart > wanted * 3 / 2;
        noted.gaps[halves < GAPS ? halves : GAPS]++;
        if (apart > noted.longest)
            noted.longest = apart;
    }
    noted.last = shown;
}

void pace_print(int64_t refresh, uint32_t refreshes, int64_t time) {
    if (!noted.count)
        return;
    printf("%u pictures shown, %.2f ms apart on average, at most %.2f; %u came more than half a picture late\n", noted.count + 1,
           (double)noted.sum / noted.count / 1e6, (double)noted.longest / 1e6, noted.late);
    printf("  how far apart, in refreshes of the TV:");
    for (int i = 0; i <= GAPS; i++)
        if (noted.gaps[i])
            printf(" %s%.1f: %u", i == GAPS ? "from " : "", i / 2.0, noted.gaps[i]);
    printf("\n  the game ran at %.2f percent of its speed\n", 100.0 * (double)refresh * refreshes / (double)time);
}
