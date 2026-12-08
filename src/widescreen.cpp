// Widescreen (16:9, 21:9, 32:9 or the window's shape) in both games: the runtime shows the picture 16:9 and draws the 2D (menus, text, movies: the EE's packets)
// in its middle 4:3 (Ps2GameInfo::widescreen); the games' 3D is made wider here.
//
// Every projection the games make goes through one function, SetPerspective(matrix slot a0, near f12, far f13, field of view
// f14, aspect f15) (File 2's 0x18F4C0, File 1's 0x18F0E0), whose body (0x18F530, 0x18F150) makes the matrix's x scale
// cot(fov / 2) / aspect and its y scale cot(fov / 2): the field of view is the vertical one. Its three callers (in the submain
// overlay: the camera's reset 0x348800 / 0x345480, its update 0x3489A0 / 0x345740, a fixed 45 degree view 0x348A60 / 0x345800)
// each load an aspect of 4/3 from gp's data (File 2's 0x2491F4, 0x2491FC, 0x249208; File 1's 0x239D38, 0x239D48, 0x239DA0).
// With the aspect the picture's factor times greater (16:9's is 4/3, 21:9's 7/4, 32:9's 8/3), the view is as high and that much
// wider (Hor+), and the matrix's x scale that much less: drawn into the same 4:3 buffers and shown wide, the 3D keeps its shape. The VU1 programs' clipping
// works from the projection, so nothing is clipped at the wider view's edges.
#include "widescreen.h"

#include "ps2/runtime.h"

namespace Widescreen
{
void SetProjection(Ps2Cpu* c, void (*set)(Ps2Cpu*))
{
    // The picture's shape over 4:3's (16:9: 4/3, 21:9: 7/4, 32:9: 8/3, or the window's own)
    if (ps2_widescreen() != 0)
    {
        c->f[15].f *= ps2_widescreen_factor();
    }
    set(c);
}
}
