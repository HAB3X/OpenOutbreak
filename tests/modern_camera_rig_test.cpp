// The Modern camera's geometry (src/modern_camera_rig.h) against values worked out by hand.
#include "modern_camera_rig.h"

#include <cmath>
#include <cstdio>

using namespace ModernCamera;

static int g_failed = 0;

static void Check(bool ok, const char* what)
{
    if (!ok)
    {
        std::printf("FAILED: %s\n", what);
        g_failed++;
    }
}

static bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

int main()
{
    Check(Near(AngleWrap(190), -170), "190 degrees wraps to -170");
    Check(Near(AngleWrap(-190), 170), "-190 wraps to 170");
    Check(Near(AngleDelta(170, -170), 20), "the shortest turn from 170 to -170 is +20");
    Check(Near(Approach(0, 10, 3), 3) && Near(Approach(9, 10, 3), 10), "Approach stops at the target");

    // Two 30 fps frames cover what four 60 fps frames do, whatever the share per 60th of a second
    float one = Share(0.1f, 1.0f / 60.0f), two = Share(0.1f, 2.0f / 60.0f);
    Check(Near(two, 1 - (1 - one) * (1 - one)), "Share is frame-rate independent");

    // Heading 0 looks along +z; pitch positive looks down; heading 90 looks along +x
    Vec3 f = LookDirection(0, 0);
    Check(Near(f.x, 0) && Near(f.y, 0) && Near(f.z, 1), "yaw 0 looks along +z");
    f = LookDirection(90, 0);
    Check(Near(f.x, 1) && Near(f.z, 0), "yaw 90 looks along +x");
    f = LookDirection(0, 30);
    Check(Near(f.y, -0.5f) && Near(Length(f), 1), "pitch 30 looks down at half the unit");
    // Facing +z her right is -x; facing +x it is +z
    Vec3 r = RightOf(0);
    Check(Near(r.x, -1) && Near(r.z, 0), "her right at yaw 0 is -x");
    r = RightOf(90);
    Check(Near(r.x, 0) && Near(r.z, 1), "her right at yaw 90 is +z");

    // The shot behind her at yaw 0, level: the eye 300 behind the head (at -z) and 50 to her right (-x), the point ahead
    Rig rig;
    rig.distance = 300;
    rig.shoulder = 50;
    rig.height = 130;
    Shot s = ShotFor({100, 10, 200}, 0, 0, rig, 1.0f);
    Check(Near(s.head.y, 140) && Near(s.head.x, 100), "the head is her height above her feet");
    Check(Near(s.eye.x, 50) && Near(s.eye.y, 140) && Near(s.eye.z, -100), "the eye is behind and over her right shoulder");
    Check(s.look.z > s.eye.z && Near(s.look.x, s.eye.x), "the point looked at is straight ahead of the eye");
    s = ShotFor({0, 0, 0}, 0, 0, rig, -1.0f);
    Check(Near(s.eye.x, 50), "swapped, the eye is over her left shoulder (+x)");
    s = ShotFor({0, 0, 0}, 0, 40, rig, 1.0f);
    Check(s.eye.y > s.head.y + 100, "looking down puts the eye well above the head");

    // The look-angle boom: nothing level, higher and further back looking down, lower looking up, scaled by strength
    Rig level = BoomForPitch(rig, 0, 1.0f);
    Check(Near(level.height, rig.height) && Near(level.distance, rig.distance), "level, the boom is unchanged");
    Rig down = BoomForPitch(rig, 50, 1.0f);
    Check(Near(down.height, rig.height + 60) && Near(down.distance, rig.distance + 45), "at 50 degrees down it is fully raised");
    Rig up = BoomForPitch(rig, -30, 1.0f);
    Check(Near(up.height, rig.height - 12), "at 30 degrees up it is fully lowered");
    Check(Near(BoomForPitch(rig, 50, 0).height, rig.height), "strength 0 changes nothing");

    // The boom's clear fraction
    float none[1] = {1.0f};
    Check(Near(ClearFraction(none, 1, 300, 55, 90), 1.0f), "no wall hit: the whole boom");
    float wall[2] = {1.0f, 0.5f};
    Check(Near(ClearFraction(wall, 2, 300, 60, 90), 0.5f - 0.2f), "a wall at half the boom stops the eye a margin short");
    float close[1] = {0.05f};
    Check(Near(ClearFraction(close, 1, 300, 60, 90), 0.3f), "never shorter than the floor length");

    // The boom follows a nearer wall at once and a farther one after the hold, easing out
    BoomFollow boom;
    Check(Near(boom.Update(300, 0.033f, 0.12f, 0.1f), 300), "the first length is taken");
    Check(Near(boom.Update(150, 0.033f, 0.12f, 0.1f), 150), "a nearer wall shortens it at once");
    Check(Near(boom.Update(300, 0.033f, 0.12f, 0.1f), 150), "it holds before it grows");
    float len = 0;
    for (int i = 0; i < 6; i++)
    {
        len = boom.Update(300, 0.033f, 0.12f, 0.1f);
    }
    Check(len > 150 && len < 300, "then it eases out");

    // The heading of travel
    Travel travel;
    float heading = 0;
    Check(!travel.Update({0, 0, 0}, 0.033f, 0.2f, &heading), "standing at first is not moving");
    Check(travel.Update({0, 0, 10}, 0.033f, 0.2f, &heading) && Near(heading, 0), "walking along +z heads 0");
    Check(travel.Update({10, 0, 10}, 0.033f, 0.2f, &heading) && Near(heading, 90), "walking along +x heads 90");
    for (int i = 0; i < 10; i++)
    {
        travel.Update({10, 0, 10}, 0.033f, 0.2f, &heading);
    }
    Check(!travel.Update({10, 0, 10}, 0.033f, 0.2f, &heading) && Near(heading, 90), "stopped, the heading is kept");

    // The sideways lag: a sideways step trails, a step along the view shows at once
    SideLag lag;
    Vec3 o = lag.Offset({0, 0, 0}, 0, 0.033f, 0.1f);
    Check(Near(Length(o), 0), "no lag to start");
    o = lag.Offset({0, 0, 20}, 0, 0.033f, 0.1f);
    Check(Near(Length(o), 0), "a step along the view is not lagged");
    o = lag.Offset({-20, 0, 20}, 0, 0.033f, 0.1f); // to her right at yaw 0 is -x
    Check(o.x > 0 && o.x < 20, "a step to her right is partly lagged");

    std::printf(g_failed == 0 ? "modern camera rig: all checks passed\n" : "modern camera rig: %d checks failed\n", g_failed);
    return g_failed == 0 ? 0 : 1;
}
