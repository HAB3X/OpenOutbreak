// 60 fps animation's halfway placements (src/sixty_fps_blend.h): no disc needed
#include "sixty_fps_blend.h"

#include <cmath>
#include <cstdio>

using SixtyFps::Camera;
using SixtyFps::Halfway;
using SixtyFps::Matrix;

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

bool Close(float a, float b, float tolerance = 1e-4f) { return std::fabs(a - b) <= tolerance; }

// A thing turned `degrees` about y, its axes `scale` long, at (x, 0, z)
Matrix Placed(float degrees, float scale, float x, float z)
{
    const float r = degrees * 3.14159265f / 180.0f, c = std::cos(r), s = std::sin(r);
    return {{c * scale, 0, -s * scale, 0, 0, scale, 0, 0, s * scale, 0, c * scale, 0, x, 0, z, 1}};
}

void MatrixHalfway()
{
    Matrix out{};
    Check(Halfway(Placed(0, 1.05f, 100, 200), Placed(20, 1.05f, 140, 260), out), "a step turning 20 degrees is put halfway");
    const Matrix want = Placed(10, 1.05f, 120, 230);
    bool same = true;
    for (int i = 0; i < 16; i++)
    {
        same = same && Close(out.m[i], want.m[i]);
    }
    Check(same, "halfway is turned 10 degrees, its scale kept, at the place halfway");

    Check(Halfway(Placed(0, 1, 0, 0), Placed(0, 2, 0, 0), out) && Close(out.m[0], 1.5f) && Close(out.m[5], 1.5f),
          "a scale changing goes halfway");

    const Matrix untouched = out;
    Check(!Halfway(Placed(0, 1, 0, 0), Placed(0, 1, 1600, 0), out), "a jump of 1.6 m is no move");
    Check(!Halfway(Placed(0, 1, 0, 0), Placed(150, 1, 0, 0), out), "a turn of 150 degrees in a step isn't put halfway");
    Matrix degenerate = Placed(0, 1, 0, 0);
    degenerate.m[0] = degenerate.m[1] = degenerate.m[2] = 0;
    Check(!Halfway(degenerate, Placed(0, 1, 0, 0), out), "a degenerate axis isn't put halfway");
    Matrix nan = Placed(0, 1, 0, 0);
    nan.m[12] = std::nanf("");
    Check(!Halfway(nan, Placed(0, 1, 0, 0), out), "a NaN place isn't put halfway");
    bool kept = true;
    for (int i = 0; i < 16; i++)
    {
        kept = kept && out.m[i] == untouched.m[i];
    }
    Check(kept, "out is untouched when there's no halfway");
}

void CameraHalfway()
{
    const Camera a{{0, 1000, 0}, {0, 1000, 1000}, 40};
    const Camera b{{100, 1000, 0}, {200, 1000, 1000}, 50};
    Camera out{};
    Check(Halfway(a, b, out) && Close(out.eye[0], 50) && Close(out.target[0], 100) && Close(out.fov, 45),
          "a camera moving on is put halfway");
    const Camera reverse{{0, 1000, 500}, {0, 1000, -500}, 40};
    Check(!Halfway(a, reverse, out), "a cut to the reverse angle is no move");
    const Camera far{{2000, 1000, 0}, {2000, 1000, 1000}, 40};
    Check(!Halfway(a, far, out), "a cut 2 m along is no move");
}
}

int main()
{
    MatrixHalfway();
    CameraHalfway();
    if (g_failed == 0)
    {
        std::printf("sixty_fps_blend: all passed\n");
    }
    return g_failed == 0 ? 0 : 1;
}
