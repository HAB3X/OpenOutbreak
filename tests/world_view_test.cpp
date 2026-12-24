// A point of the room on the picture and back (src/world_view.h), and which weapon the wheel goes to (src/quick_items.h), and the
// hold-to-toggle latch (the runtime's hold_toggle.h), without a game. Prints one line and returns nonzero on a failure.
#include "quick_items.h"
#include "world_view.h"

#include "hold_toggle.h"

#include "check.h"

#include <cmath>
#include <initializer_list>

using WorldView::Camera;
using WorldView::Vec;

static bool Near(float a, float b, float within = 0.01f) { return std::fabs(a - b) < within; }

static void Cameras()
{
    Camera camera;
    // The field of view is in degrees. 90 degrees: the picture's top edge is 45 degrees up, so a point as far up as it is ahead is
    // drawn on that edge (y 0), and one as far to the side as ahead is 224 pixels from the middle
    CHECK(WorldView::MakeCamera({0, 0, 0}, {0, 0, 100}, 90.0f, camera));
    CHECK(Near(camera.scale, 224.0f, 0.1f));
    int x = 0, y = 0;
    CHECK(WorldView::Project(camera, {0, 100, 100}, x, y) && x == 320 && y == 0);
    CHECK(WorldView::Project(camera, {0, 0, 500}, x, y) && x == 320 && y == 224);
    CHECK(WorldView::Project(camera, {100, 0, 100}, x, y) && std::abs(x - 320) == 224 && y == 224);
    // A point behind the camera is not placed
    CHECK(!WorldView::Project(camera, {0, 0, -50}, x, y));
    // The game's usual fields of view are 40 to 60 degrees: each makes a camera (read as radians they were refused, which is the fault
    // that kept the health bars, the damage numbers and the aim dot from being drawn)
    for (float degrees : {40.0f, 45.0f, 50.0f, 60.0f, 75.0f})
    {
        CHECK(WorldView::MakeCamera({0, 0, 0}, {0, 0, 1}, degrees, camera));
        CHECK(Near(camera.scale, 224.0f / std::tan(degrees * 3.14159265f / 360.0f), 0.1f));
    }
    // No camera has these
    CHECK(!WorldView::MakeCamera({0, 0, 0}, {0, 0, 1}, 0.0f, camera));
    CHECK(!WorldView::MakeCamera({0, 0, 0}, {0, 0, 1}, 180.0f, camera));
    CHECK(!WorldView::MakeCamera({0, 0, 0}, {0, 0, 1}, std::nanf(""), camera));
    CHECK(!WorldView::MakeCamera({5, 5, 5}, {5, 5, 5}, 50.0f, camera));
}

static void Floors()
{
    // A fixed camera high in a corner looking down at the floor: a place on the floor, put on the picture and followed back, is the
    // same place
    Camera camera;
    CHECK(WorldView::MakeCamera({-300, 400, -200}, {100, 0, 150}, 50.0f, camera));
    for (const Vec place : {Vec{100, 0, 150}, Vec{0, 0, 0}, Vec{250, 0, 60}, Vec{-40, 0, 300}})
    {
        int x = 0, y = 0;
        CHECK(WorldView::Project(camera, place, x, y));
        Vec back = {};
        CHECK(WorldView::FloorPoint(camera, static_cast<float>(x), static_cast<float>(y), 0.0f, back));
        // (the picture's place was rounded to a whole pixel: the floor point is within a few units)
        CHECK(Near(back.x, place.x, 4.0f) && Near(back.z, place.z, 4.0f) && back.y == 0.0f);
    }
    // A level camera: the picture's upper half is above the horizon and never meets the floor below it
    CHECK(WorldView::MakeCamera({0, 100, 0}, {0, 100, 100}, 50.0f, camera));
    Vec point = {};
    CHECK(!WorldView::FloorPoint(camera, 320, 100, 0.0f, point));
    CHECK(!WorldView::FloorPoint(camera, 320, 224, 0.0f, point));
    CHECK(WorldView::FloorPoint(camera, 320, 400, 0.0f, point) && point.z > 0 && Near(point.x, 0.0f));
    // Headings as the game counts them: 0 faces +z, 90 faces +x
    CHECK(Near(WorldView::HeadingTo({0, 0, 0}, {0, 0, 10}), 0.0f));
    CHECK(Near(WorldView::HeadingTo({0, 0, 0}, {10, 0, 0}), 90.0f));
    CHECK(Near(WorldView::HeadingTo({0, 0, 0}, {-10, 0, 0}), -90.0f));
    CHECK(Near(std::fabs(WorldView::HeadingTo({5, 0, 5}, {5, 0, -5})), 180.0f));
}

static void Weapons()
{
    using QuickItems::NextWeapon;
    // Pockets: a handgun (item 10), a herb (11), a pipe (12), empty
    const uint8_t items[4] = {10, 11, 12, 0};
    const bool weapon[4] = {true, false, true, false};
    CHECK(NextWeapon(items, weapon, 10, +1) == 2); // from the handgun on to the pipe
    CHECK(NextWeapon(items, weapon, 12, +1) == 0); // and round to the handgun
    CHECK(NextWeapon(items, weapon, 10, -1) == 2); // backwards, round the other way
    CHECK(NextWeapon(items, weapon, 0, +1) == 0);  // nothing in hand: the first weapon
    CHECK(NextWeapon(items, weapon, 0, -1) == 2);  // ... or the last, going backwards
    // One weapon, already in hand: nowhere to go
    const uint8_t one[4] = {10, 11, 0, 0};
    const bool oneWeapon[4] = {true, false, false, false};
    CHECK(NextWeapon(one, oneWeapon, 10, +1) == -1 && NextWeapon(one, oneWeapon, 10, -1) == -1);
    CHECK(NextWeapon(one, oneWeapon, 0, +1) == 0);
    // No weapon at all
    const bool none[4] = {false, false, false, false};
    CHECK(NextWeapon(items, none, 0, +1) == -1);
    // A weapon in hand that is not in the pockets (her own item): the search starts at the first pocket
    CHECK(NextWeapon(items, weapon, 99, +1) == 0);
}

static void Latches()
{
    constexpr uint32_t Run = 1u << 14, Ready = 1u << 11, Circle = 1u << 13;
    constexpr int Play = 0, Menu = 1;
    // Nothing set to toggle: what is pressed is what the game sees
    {
        Ps2::HoldLatch latch;
        CHECK(latch.Apply(Run | Circle, 0, Play, false) == (Run | Circle));
        CHECK(latch.Apply(0, 0, Play, false) == 0);
    }
    // Run set to toggle and Ready not: a tap of Run stays on until the next tap; Ready and the rest follow the key
    {
        Ps2::HoldLatch latch;
        CHECK(latch.Apply(0, Run, Play, false) == 0);
        CHECK(latch.Apply(Run, Run, Play, false) == Run);            // pressed: on
        CHECK(latch.Apply(Run, Run, Play, false) == Run);            // still held: no second flip
        CHECK(latch.Apply(0, Run, Play, false) == Run);              // let go: stays on
        CHECK(latch.Apply(Ready | Circle, Run, Play, false) == (Run | Ready | Circle));
        CHECK(latch.Apply(0, Run, Play, false) == Run);              // Ready was a hold: gone with its key
        CHECK(latch.Apply(Run, Run, Play, false) == 0);              // pressed again: off
        CHECK(latch.Apply(0, Run, Play, false) == 0);
    }
    // The PC menus up: the game sees no switched-on button, and it is back when they close
    {
        Ps2::HoldLatch latch;
        latch.Apply(0, Run, Play, false);
        latch.Apply(Run, Run, Play, false);
        latch.Apply(0, Run, Play, false);
        CHECK(latch.Apply(0, Run, Play, true) == 0);
        CHECK(latch.Apply(0, Run, Play, false) == Run);
    }
    // A change of mode (the status screen opens) lets it go, and it stays off coming back
    {
        Ps2::HoldLatch latch;
        latch.Apply(0, Run, Play, false);
        latch.Apply(Run, Run, Play, false);
        latch.Apply(0, Run, Play, false);
        CHECK(latch.Apply(0, 0, Menu, false) == 0);
        CHECK(latch.Apply(0, Run, Play, false) == 0);
    }
    // The row switched back to Hold while it is on: let go at once
    {
        Ps2::HoldLatch latch;
        latch.Apply(0, Run, Play, false);
        latch.Apply(Run, Run, Play, false);
        latch.Apply(0, Run, Play, false);
        CHECK(latch.Apply(0, 0, Play, false) == 0);
        CHECK(latch.Apply(Run, 0, Play, false) == Run && latch.Apply(0, 0, Play, false) == 0);
    }
}

int main()
{
    Cameras();
    Floors();
    Weapons();
    Latches();
    return Finish("world view, weapon wheel and hold latch");
}
