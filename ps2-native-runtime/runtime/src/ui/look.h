// The Display tab's Look row: one choice that sets several picture rows together. Original (PS2) is the picture as the console drew
// it, Cleaned the same picture drawn sharper (this port's own defaults), Modern adds smoothed edges and smoother textures. A look
// is only a preset: each row it sets stays on the page and can be changed afterwards, and the Look row then reads Custom.
// Nothing here touches the display: the menus read the rows, ask these functions, and set the rows (menus.cpp's LookRow).
#pragma once

namespace Ps2::Ui
{
// The rows a look sets, each with the value its Display setting holds (runtime.h's DisplaySetting). Brightness and Gamma are not
// among them: how light the picture is is the player's own choice for their screen and room, so picking a look leaves both as the
// player set them, and changing either does not make the Look row read Custom
struct LookRows
{
    int autoScale;      // AutoScale: 1 when the render resolution follows the window's size
    int scale;          // Scale: the render resolution, 1 to 8 times the PS2's (not compared while autoScale is 1)
    int antiAliasing;   // AntiAliasing: 0 off, 1 FXAA, 4 SMAA (2 and 3 are supersampling, which no look uses)
    int filtering;      // Filtering: 0 as the PS2 did, 1 bilinear, 2 trilinear
    int textureUpscale; // TextureUpscale: 0 off, 1 two times, 2 four times
};

// The Look row's choices, in the order the row lists them. Custom is not a choice the player can pick: it is what the row reads
// when the rows match no look
enum Look
{
    LookOriginal = 0,
    LookCleaned = 1,
    LookModern = 2,
    LookCustom = 3,
};

// The rows of a look (LookOriginal, LookCleaned or LookModern). `defaults` holds each row's own default for this game and
// machine: Cleaned is exactly those, and the other two start from them
LookRows LookPreset(int look, const LookRows& defaults);

// The look the rows are at now: the first of the three whose rows all match, or LookCustom
int LookOf(const LookRows& now, const LookRows& defaults);
}
