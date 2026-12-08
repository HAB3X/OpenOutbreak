// Adaptive v-sync's lateness rule (ps2-native-runtime/runtime/src/adaptive_vsync.h): no disc needed
#include "adaptive_vsync.h"

#include <cstdio>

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

int main()
{
    const double refresh = 1.0 / 60.0;
    {
        // Steady 30 pictures a second, a little jitter: never late; one 50 ms gap among them is
        Ps2::AdaptiveVsync pacer;
        double t = 0.0;
        for (int i = 0; i < 30; i++)
        {
            t += 1.0 / 30.0 + (i % 3 == 0 ? 0.002 : -0.002);
            CHECK(!pacer.Late(t, refresh));
        }
        t += 0.050;
        CHECK(pacer.Late(t, refresh));
        t += 1.0 / 30.0;
        CHECK(!pacer.Late(t, refresh));
    }
    {
        // The first pictures (no usual yet) are never late
        Ps2::AdaptiveVsync pacer;
        CHECK(!pacer.Late(1.0, refresh));
        CHECK(!pacer.Late(1.5, refresh));
        CHECK(!pacer.Late(3.0, refresh));
    }
    {
        // A change of the game's rate (60 pictures a second to 30) is late for a few pictures, then the usual
        Ps2::AdaptiveVsync pacer;
        double t = 0.0;
        for (int i = 0; i < 20; i++)
        {
            t += 1.0 / 60.0;
            pacer.Late(t, refresh);
        }
        int late = 0;
        for (int i = 0; i < 20; i++)
        {
            t += 1.0 / 30.0;
            late += pacer.Late(t, refresh) ? 1 : 0;
        }
        CHECK(late > 0 && late <= 5);
        t += 1.0 / 30.0;
        CHECK(!pacer.Late(t, refresh));
    }
    {
        // A faster picture is never late; Reset forgets
        Ps2::AdaptiveVsync pacer;
        double t = 0.0;
        for (int i = 0; i < 10; i++)
        {
            t += 1.0 / 30.0;
            pacer.Late(t, refresh);
        }
        t += 0.005;
        CHECK(!pacer.Late(t, refresh));
        pacer.Reset();
        t += 1.0;
        CHECK(!pacer.Late(t, refresh));
    }
    std::printf(g_failures == 0 ? "adaptive_vsync: all passed\n" : "adaptive_vsync: %d failed\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
