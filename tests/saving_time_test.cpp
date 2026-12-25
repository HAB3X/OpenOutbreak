// The saving-time options' decisions (src/saving_time.h): no disc needed
#include "saving_time.h"

#include <cmath>
#include <cstdio>

using namespace SavingTime;

namespace
{
int g_failed = 0;

void Check(bool ok, const char* what)
{
    if (!ok)
    {
        std::printf("FAILED: %s\n", what);
        g_failed++;
    }
}

bool Close(float a, float b) { return std::fabs(a - b) <= 1e-6f; }

Sample Offline(uint8_t phase, uint8_t step, uint8_t fadeMode, float fadeStep)
{
    return {true, true, true, phase, step, fadeMode, fadeStep};
}

void SkipRules()
{
    Check(SkipAllowed(true, true, true), "a scene in single play with the option on can be skipped");
    Check(!SkipAllowed(false, true, true), "with the option off a scene is not skipped");
    Check(!SkipAllowed(true, false, true), "online (not single play) a scene is not skipped by the option");
    Check(!SkipAllowed(true, true, false), "no scene, nothing to skip");
}

void RoomChangeFades()
{
    const float out = 1.0f / FadeOutFrames, in = -1.0f / FadeInFrames;
    RoomChangeWatcher w;
    Check(w.Update(Offline(PhasePlaying, 0, 0, 0.0f)) == 0.0f, "play: nothing to change");
    Check(w.Update(Offline(PhaseChangeRoom, 0, 0, 0.0f)) == 0.0f, "step 0: the fade has not started yet");
    const float quick = w.Update(Offline(PhaseChangeRoom, 1, FadeRising, out));
    Check(Close(quick, 1.0f / QuickFadeOutFrames), "the 32 frame fade out becomes 8 frames");
    Check(w.Update(Offline(PhaseChangeRoom, 1, FadeRising, quick)) == 0.0f, "the fade out is cut short once");
    Check(w.Update(Offline(PhaseChangeRoom, 5, 99, 1.0f)) == 0.0f, "later steps are left alone");
    const float quickIn = w.Update(Offline(PhasePlaying, 0, FadeFalling, in));
    Check(Close(quickIn, -1.0f / QuickFadeInFrames), "the 120 frame fade in becomes 30 frames");
    Check(w.Update(Offline(PhasePlaying, 0, FadeFalling, quickIn)) == 0.0f, "the fade in is cut short once");

    // the next room change is cut short again
    w.Update(Offline(PhaseChangeRoom, 0, 0, 0.0f));
    Check(Close(w.Update(Offline(PhaseChangeRoom, 1, FadeRising, out)), 1.0f / QuickFadeOutFrames), "a second room change is cut short too");
}

void LeftAlone()
{
    const float out = 1.0f / FadeOutFrames, in = -1.0f / FadeInFrames;
    {
        RoomChangeWatcher w;
        Sample s = Offline(PhaseChangeRoom, 1, FadeRising, out);
        s.optionOn = false;
        Check(w.Update(s) == 0.0f, "option off: the original fade");
        s = Offline(PhasePlaying, 0, FadeFalling, in);
        s.optionOn = false;
        Check(w.Update(s) == 0.0f, "option off: the original fade in");
    }
    {
        RoomChangeWatcher w;
        Sample s = Offline(PhaseChangeRoom, 1, FadeRising, out);
        s.singlePlay = false;
        Check(w.Update(s) == 0.0f, "online: the original fade out");
        s = Offline(PhasePlaying, 0, FadeFalling, in);
        s.singlePlay = false;
        Check(w.Update(s) == 0.0f, "online: the original fade in");
    }
    {
        RoomChangeWatcher w;
        Sample s = Offline(PhaseChangeRoom, 1, FadeRising, out);
        s.gameRunning = false;
        Check(w.Update(s) == 0.0f, "no game task: stale memory is not read as a room change");
    }
    {
        // a room change that begins while the option is off is not cut short when the option is switched on part way
        RoomChangeWatcher w;
        Sample s = Offline(PhaseChangeRoom, 1, FadeRising, out);
        s.optionOn = false;
        w.Update(s);
        s = Offline(PhasePlaying, 0, FadeFalling, in);
        Check(w.Update(s) == 0.0f, "a fade in whose fade out was not cut short is left alone");
    }
    {
        // a fade in that is not the room change's (play after a cutscene, say) is left alone
        RoomChangeWatcher w;
        w.Update(Offline(PhasePlaying, 0, 0, 0.0f));
        Check(w.Update(Offline(PhasePlaying, 0, FadeFalling, in)) == 0.0f, "a fade in outside a room change is left alone");
    }
    {
        // the fade already quick (a step of 1/8 or more) is not made quicker
        RoomChangeWatcher w;
        Check(w.Update(Offline(PhaseChangeRoom, 1, FadeRising, 0.25f)) == 0.0f, "an already quick fade is left alone");
    }
}
}

int main()
{
    SkipRules();
    RoomChangeFades();
    LeftAlone();
    if (g_failed == 0)
    {
        std::printf("saving_time_test: all passed\n");
    }
    return g_failed == 0 ? 0 : 1;
}
