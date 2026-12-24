// Photo mode's free camera (src/photo_camera.h), without a game: it starts looking where the game's camera looked, moves the way it
// looks, turns right when asked to turn right, stops at its limits and stays within reach of where it started. Prints one line and
// returns nonzero on a failure.
#include "photo_camera.h"

#include <cmath>
#include <cstdio>

using namespace Photo;

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition);   \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

static bool Near(float a, float b, float within = 0.01f) { return std::fabs(a - b) < within; }

int main()
{
    const Vec3 home = {100, 150, -200};

    // It starts as the game's camera was: the same eye, and the point it looks at is on the line to the game's point
    {
        const Vec3 look = {400, 50, 200}; // ahead, to +x, and below the eye
        const Camera camera = FromPose(home, look, 45);
        CHECK(Near(camera.eye.x, home.x) && Near(camera.eye.y, home.y) && Near(camera.eye.z, home.z));
        CHECK(Near(camera.fov, 45));
        CHECK(camera.pitch > 0); // (the point is below the eye: looking down is a positive pitch)
        const Vec3 wanted = look - home, got = LookPoint(camera) - home;
        const float cosine = ModernCamera::Dot(wanted, got) / (ModernCamera::Length(wanted) * ModernCamera::Length(got));
        CHECK(Near(cosine, 1.0f, 0.0001f));
    }

    // The game's eye and point in one place (no direction): a level camera, not a broken one
    {
        const Camera camera = FromPose(home, home, 60);
        CHECK(Near(camera.yaw, 0) && Near(camera.pitch, 0));
    }

    // A field of view outside the range the camera allows is brought inside it
    CHECK(Near(FromPose(home, {0, 0, 0}, 170).fov, FovMax) && Near(FromPose(home, {0, 0, 0}, 1).fov, FovMin));

    // Forward moves along the look; level and facing +z that is +z alone
    {
        Camera camera = FromPose(home, {home.x, home.y, home.z + 100}, 60);
        Input input;
        input.forward = 1;
        Step(camera, input, 10, home);
        CHECK(Near(camera.eye.x, home.x) && Near(camera.eye.y, home.y) && Near(camera.eye.z, home.z + 10));
    }

    // Right moves to the camera's right: facing +z, +x is its left, so right is -x
    {
        Camera camera = FromPose(home, {home.x, home.y, home.z + 100}, 60);
        Input input;
        input.right = 1;
        Step(camera, input, 10, home);
        CHECK(Near(camera.eye.x, home.x - 10) && Near(camera.eye.z, home.z));
    }

    // Rise goes straight up whatever the pitch
    {
        Camera camera = FromPose(home, {home.x, home.y - 100, home.z + 100}, 60);
        Input input;
        input.rise = 1;
        Step(camera, input, 10, home);
        CHECK(Near(camera.eye.x, home.x) && Near(camera.eye.y, home.y + 10) && Near(camera.eye.z, home.z));
    }

    // Looking down and going forward takes the eye down too
    {
        Camera camera = FromPose(home, {home.x, home.y - 100, home.z + 100}, 60); // 45 degrees down
        Input input;
        input.forward = 1;
        Step(camera, input, 10, home);
        CHECK(camera.eye.y < home.y - 6 && camera.eye.z > home.z + 6);
    }

    // Forward and right together are no faster than one of them
    {
        Camera camera = FromPose(home, {home.x, home.y, home.z + 100}, 60);
        Input input;
        input.forward = 1;
        input.right = 1;
        Step(camera, input, 10, home);
        CHECK(Near(ModernCamera::Length(camera.eye - home), 10));
    }

    // A turn to the right swings the view to the camera's right (toward -x when it faced +z)
    {
        Camera camera = FromPose(home, {home.x, home.y, home.z + 100}, 60);
        Input input;
        input.turn = 90;
        Step(camera, input, 0, home);
        const Vec3 way = LookPoint(camera) - camera.eye;
        CHECK(way.x < -1 && Near(way.z, 0, 0.1f));
    }

    // The pitch and the field of view stop at their limits
    {
        Camera camera = FromPose(home, {home.x, home.y, home.z + 100}, 60);
        Input input;
        input.tilt = 500;
        input.zoom = -500;
        Step(camera, input, 0, home);
        CHECK(Near(camera.pitch, PitchLimit) && Near(camera.fov, FovMin));
        input.tilt = -1000;
        input.zoom = 1000;
        Step(camera, input, 0, home);
        CHECK(Near(camera.pitch, -PitchLimit) && Near(camera.fov, FovMax));
    }

    // It cannot be flown out of reach of where it started
    {
        Camera camera = FromPose(home, {home.x, home.y, home.z + 100}, 60);
        Input input;
        input.forward = 1;
        for (int frame = 0; frame < 1000; frame++)
        {
            Step(camera, input, 50, home);
        }
        CHECK(Near(ModernCamera::Length(camera.eye - home), RangeLimit, 0.5f));
    }

    // No input: nothing moves
    {
        Camera camera = FromPose(home, {400, 50, 200}, 45);
        const Camera before = camera;
        Step(camera, Input{}, 10, home);
        CHECK(Near(camera.eye.x, before.eye.x) && Near(camera.eye.y, before.eye.y) && Near(camera.eye.z, before.eye.z));
        CHECK(Near(camera.yaw, before.yaw) && Near(camera.pitch, before.pitch) && Near(camera.fov, before.fov));
    }

    std::printf("photo camera: %s\n", g_failures == 0 ? "passed" : "FAILED");
    return g_failures == 0 ? 0 : 1;
}
