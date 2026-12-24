// The Display tab's Look row (look.h)
#include "look.h"

namespace Ps2::Ui
{
namespace
{
// The AntiAliasing setting's value for SMAA (display.cpp's AntiAliasingSmaa: it was added after the others, so it is 4)
constexpr int Smaa = 4;
// The Filtering setting's value for trilinear, and the TextureUpscale setting's for two times
constexpr int Trilinear = 2;
constexpr int UpscaleTwoTimes = 1;

// Whether two sets of rows are the same picture. The scale is left out while the resolution follows the window: the Scale
// setting then reads whatever size the window gave it, which is not the player's choice
bool Same(const LookRows& a, const LookRows& b)
{
    if (a.autoScale != b.autoScale)
    {
        return false;
    }
    if (a.autoScale == 0 && a.scale != b.scale)
    {
        return false;
    }
    return a.antiAliasing == b.antiAliasing && a.filtering == b.filtering && a.textureUpscale == b.textureUpscale &&
           a.brightness == b.brightness && a.gamma == b.gamma;
}
}

LookRows LookPreset(int look, const LookRows& defaults)
{
    // Every look starts from the defaults, so brightness and gamma are the same in all three: a look changes how sharp and
    // smooth the picture is, not how light it is
    LookRows rows = defaults;
    if (look == LookOriginal)
    {
        // The PS2's own picture: its resolution, no smoothing of edges or textures
        rows.autoScale = 0;
        rows.scale = 1;
        rows.antiAliasing = 0;
        rows.filtering = 0;
        rows.textureUpscale = 0;
    }
    else if (look == LookModern)
    {
        // The default resolution, with the cleanest edge smoothing and smoother, larger textures
        rows.antiAliasing = Smaa;
        rows.filtering = Trilinear;
        rows.textureUpscale = UpscaleTwoTimes;
    }
    // (LookCleaned: the defaults as they are)
    return rows;
}

int LookOf(const LookRows& now, const LookRows& defaults)
{
    for (int look = LookOriginal; look <= LookModern; look++)
    {
        if (Same(now, LookPreset(look, defaults)))
        {
            return look;
        }
    }
    return LookCustom;
}
}
