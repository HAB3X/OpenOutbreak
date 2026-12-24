// The drop shadows' pass, as Outbreak sends it to the GS, drawn by the software GS and by the Metal renderer: no game, no window.
//
// The registers below are the game's own, in its order (File 1 and File 2 alike): the shadow buffer opened and cleared to grey,
// the volumes' front faces added and back faces subtracted where they're nearer than the scene, the two grey sprites that leave
// the shadow's level alone in the buffer, and the buffer laid over the frame as a texture that darkens it. The scene under it is
// this test's: a flat floor, one volume that cuts the floor (a shadow, with slanted edges) and one that floats before it (none).
//
// What it checks: the GPU's picture at the PS2's resolution is the software GS's, and none of the pass is left to the software GS;
// at 4x the shadow's edge is drawn at 4x (blocks of 4x4 pixels the edge cuts). Then the two ways the buffer is laid over the frame
// at 4x (hwgs.h's HardwareSetSharpShadows). Off, as the GS's coordinates say: this test pins down what that gives, the shadow up
// to half a PS2 pixel out and a dark line half a PS2 pixel wide along the picture's top and left (and right, at 512 wide). On:
// only floor and shadow, and every pixel the software GS drew the same at its sample point.
//
//     ps2_shadow_pass_test [FOLDER]      the pictures saved there as PNG too
#include "ee/gif.h"
#include "gs/gs.h"
#include "hardware.h"
#include "hw/hwgs.h"
#include "native.h"
#include "png.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace
{
NativeGraphics::Hardware g_hardware = {};
}

namespace NativeGraphics
{
Hardware& GetHardware() { return g_hardware; }
// The OpenGL renderer's contexts (the presenter's, in the runtime): none here, and this test never starts that renderer (it
// would open a hidden window)
bool PresenterContext(SDL_Window**, SDL_GLContext*) { return false; }
bool RenderContext(SDL_Window**, SDL_GLContext*) { return false; }
}

namespace Native
{
std::string SettingsFolder() { return ""; }
}

namespace
{
constexpr u32 Height = 448;
constexpr u32 Scale = 4;
// The scene's colour, and how dark the game asks the shadow to be (its alpha: 0x80 is all of the buffer's level)
constexpr u32 FloorColour = 0x00807060;
constexpr u32 ShadowAlpha = 0x40;
// The shadow buffer's level for one volume (the game's 0x38), and what the overlay then takes from each channel
constexpr u32 ShadowLevel = 0x38;
constexpr u32 Darkened = ShadowLevel * ShadowAlpha >> 7;

// One way the game sets its buffers up: the picture's width, and the frame's format with it (32 bit at 512, 16 bit at 640)
struct Layout
{
    const char* name;
    u32 width;
    u32 framePsm;
    u32 frameBlock;  // FBP units (2048 words)
    u32 depthBlock;
    u32 shadowBlock;
};

const Layout Layouts[] = {
    {"512 wide, 32 bit frame", 512, Gs::PSMCT32, 0, 224, 336},
    {"640 wide, 16 bit frame", 640, Gs::PSMCT16S, 0, 140, 280},
};

struct Point
{
    u32 x; // sixteenths of a pixel, from the picture's corner
    u32 y;
};

// The volume that cuts the floor: its shadow is this quad (a strip: 0-1-2, 1-2-3), with no edge along the pixels
const Point Shadow[4] = {{200 * 16 + 5, 150 * 16 + 3}, {330 * 16 + 9, 171 * 16 + 11}, {170 * 16 + 2, 300 * 16 + 7}, {390 * 16 + 14, 330 * 16 + 1}};
// The volume before the floor: both its faces pass the depth test, so it leaves nothing
const Point Floating[4] = {{40 * 16 + 3, 40 * 16 + 9}, {120 * 16 + 7, 52 * 16 + 5}, {30 * 16 + 11, 110 * 16 + 13}, {130 * 16 + 1, 121 * 16 + 6}};

constexpr u32 FloorZ = 0x1000;
constexpr u32 NearZ = 0x8000;
constexpr u32 BehindZ = 0x800;

class Pass
{
public:
    Pass(Gs::Gs& gs, const Layout& layout) : gs_(gs), layout_(layout), left_((0x800 - layout.width / 2) * 16), top_(0x720 * 16) {}

    void Draw()
    {
        Scene();
        Open();
        Volume(Shadow, NearZ, BehindZ);
        Volume(Floating, NearZ, NearZ);
        Overlay(ShadowAlpha);
    }

private:
    void Put(u64 data, u32 reg) { gs_.WriteRegister(reg, data); }
    u64 Xyzf(u32 x, u32 y, u32 z) const { return (left_ + x) | (static_cast<u64>(top_ + y) << 16) | (static_cast<u64>(z) << 32) | (0x80ull << 56); }
    u64 Frame(u32 block, u32 psm) const { return block | (static_cast<u64>(layout_.width / 64) << 16) | (static_cast<u64>(psm) << 24); }

    // This test's: the PCRTC showing the frame, the drawing area, and a floor over all of it
    void Scene()
    {
        gs_.pmode.value = 0;
        gs_.pmode.en1 = 1;
        // (the circuit shown whole, whatever alpha the pixels hold: the overlay writes the shadow texture's)
        gs_.pmode.mmod = 1;
        gs_.pmode.alp = 0xFF;
        gs_.dispfb[0].value = 0;
        gs_.dispfb[0].fbp = layout_.frameBlock;
        gs_.dispfb[0].fbw = layout_.width / 64;
        gs_.dispfb[0].psm = layout_.framePsm;
        gs_.display[0].value = 0;
        gs_.display[0].magh = 2560 / layout_.width - 1;
        gs_.display[0].dw = 2560 - 1;
        gs_.display[0].dh = Height - 1;

        Put(1, Gs::PRMODECONT);
        Put(left_ | (static_cast<u64>(top_) << 32), Gs::XYOFFSET_1);
        Put((static_cast<u64>(layout_.width - 1) << 16) | (static_cast<u64>(Height - 1) << 48), Gs::SCISSOR_1);
        Put(1, Gs::COLCLAMP);
        Put(0, Gs::DTHE);
        Put(Frame(layout_.frameBlock, layout_.framePsm), Gs::FRAME_1);
        Put(layout_.depthBlock | 0x30000000, Gs::ZBUF_1);
        Put(0x30000, Gs::TEST_1);
        Put(6, Gs::PRIM);
        Put(FloorColour | (0x80ull << 24), Gs::RGBAQ);
        Put(Xyzf(0, 0, FloorZ), Gs::XYZF2);
        Put(Xyzf(layout_.width * 16, Height * 16, FloorZ), Gs::XYZF2);
    }

    // open_shadow_packet
    void Open()
    {
        const u32 w = layout_.width;
        Put(0, Gs::DTHE);
        Put(1, Gs::COLCLAMP);
        Put(Frame(layout_.shadowBlock, Gs::PSMCT16S), Gs::FRAME_1);
        Put(layout_.depthBlock | (0x30u << 24) | (1ull << 32), Gs::ZBUF_1);
        Put(0x30000, Gs::TEST_1);
        Put(6, Gs::PRIM);
        Put(0x80808080 | (0x80ull << 32), Gs::RGBAQ);
        Put(((0x800 - w / 2) * 16) | (0x7200ull << 16) | (0x80000000ull << 32), Gs::XYZF2);
        Put(((0x800 + w / 2) * 16) | (0x8E00ull << 16) | (0x80000000ull << 32), Gs::XYZF2);
        Put(0x70000, Gs::TEST_1);
    }

    // draw_drop_shadow's blend, then one strip of func_00347D60's twice: its front face added, its back face subtracted
    void Volume(const Point* quad, u32 frontZ, u32 backZ)
    {
        Put(0x68 | (0x80ull << 32), Gs::ALPHA_1);
        Put(0x383838, Gs::RGBAQ);
        Put(0x44, Gs::PRIM);
        for (u32 i = 0; i < 4; i++)
        {
            Put(Xyzf(quad[i].x, quad[i].y, frontZ), Gs::XYZF2);
        }

        Put(0x44, Gs::PRIM);
        Put(0xA1 | (0x80ull << 32), Gs::ALPHA_1);
        Put(0x383838, Gs::RGBAQ);
        for (u32 i = 0; i < 4; i++)
        {
            Put(Xyzf(quad[i].x, quad[i].y, backZ), Gs::XYZF2);
        }
    }

    // func_00348880, with the rectangle Shadow_DrawQueued gives it (the whole picture)
    void Overlay(u32 alpha)
    {
        const u32 w = layout_.width;
        const u32 half = w / 2;
        const u32 psm = w == 512 ? 0 : 10;
        const u32 tw = w == 512 ? 9 : 10;
        const u32 y0 = 0x1C0, x1 = 0, y1 = 0, right = w;
        Put(0x30000, Gs::TEST_1);
        Put(0x46, Gs::PRIM);
        Put(1, Gs::COLCLAMP);
        Put(0x68 | (0x80ull << 32), Gs::ALPHA_1);
        Put(0x404040, Gs::RGBAQ);
        const u64 xy0 = (static_cast<u64>((y0 + 0x720) * 16) << 16) | ((0x800 - half + right) * 16) | (0x80000000ull << 32);
        const u64 xy1 = ((0x800 - (half - 1) + x1) * 16) | (static_cast<u64>((y1 + 0x721) * 16) << 16) | (0x80000000ull << 32);
        Put(xy0, Gs::XYZF2);
        Put(xy1, Gs::XYZF2);
        Put(0xA1 | (0x80ull << 32), Gs::ALPHA_1);
        Put(0xC0C0C0, Gs::RGBAQ);
        Put(xy0, Gs::XYZF2);
        Put(xy1, Gs::XYZF2);
        const u64 tbw = w / 64;
        Put(layout_.frameBlock | (tbw << 16) | (static_cast<u64>(psm) << 24), Gs::FRAME_1);
        Put(0x156, Gs::PRIM);
        Put(static_cast<u64>(layout_.shadowBlock * 32) | (tbw << 14) | (10ull << 20) | (static_cast<u64>(tw) << 26) | (9ull << 30) | (1ull << 34) |
                (1ull << 35),
            Gs::TEX0_1);
        Put(0, Gs::TEX1_1);
        Put(0, Gs::TEXFLUSH);
        if (psm == 10)
        {
            Put(1, Gs::DTHE);
        }
        Put(0x62 | (static_cast<u64>(alpha) << 32), Gs::ALPHA_1);
        Put((right * 16 + 8) | (static_cast<u64>(y0 * 16 + 8) << 16), Gs::UV);
        Put(xy0, Gs::XYZF2);
        Put((x1 * 16 + 8) | (static_cast<u64>(y1 * 16 + 8) << 16), Gs::UV);
        Put(((0x800 - w / 2 + x1) * 16 + 8) | (static_cast<u64>((y1 + 0x720) * 16 + 8) << 16) | (0x80000000ull << 32), Gs::XYZF2);
        if (psm == 10)
        {
            Put(1, Gs::DTHE);
        }
        Put(layout_.depthBlock | 0x30000000, Gs::ZBUF_1);
        Put(0x7000F, Gs::TEST_1);
    }

    Gs::Gs& gs_;
    const Layout& layout_;
    const u32 left_;
    const u32 top_;
};

// The pass drawn by the software GS (scale 0) or by the Metal renderer at a scale, with sharp shadows or without; false when
// there's no Metal renderer or it left a draw to the software GS
bool Render(const Layout& layout, u32 scale, bool sharp, Gs::DisplayImage& image)
{
    auto gs = std::make_unique<Gs::Gs>();
    g_hardware.gs = gs.get();
    bool drawn = true;
    if (scale == 0)
    {
        Pass(*gs, layout).Draw();
        gs->ReadDisplay(image);
    }
    else if (NativeGraphics::StartHardwareRenderer(scale, NativeGraphics::GpuApi::Metal))
    {
        NativeGraphics::HardwareSetSharpShadows(sharp);
        Pass(*gs, layout).Draw();
        drawn = NativeGraphics::HardwareReadDisplay(image);
        const NativeGraphics::HardwareStats stats = NativeGraphics::GetHardwareStats();
        if (stats.fallbacks != 0)
        {
            std::printf("%s at %ux: %llu draws left to the software GS (%s)\n", layout.name, scale, static_cast<unsigned long long>(stats.fallbacks),
                        stats.lastFallback != nullptr ? stats.lastFallback : "");
            drawn = false;
        }

        NativeGraphics::StopHardwareRenderer();
        NativeGraphics::HardwareSetSharpShadows(false);
    }
    else
    {
        drawn = false;
    }

    g_hardware.gs = nullptr;
    return drawn;
}

u32 Rgb(u32 pixel) { return pixel & 0x00FFFFFF; }

// Pixels of a (the software GS's picture) that b's sample points don't match (b at `scale` times a's size)
u32 Different(const Gs::DisplayImage& a, const Gs::DisplayImage& b, u32 scale)
{
    u32 different = 0;
    for (u32 y = 0; y < a.height; y++)
    {
        for (u32 x = 0; x < a.width; x++)
        {
            different += Rgb(a.pixels[y * a.width + x]) != Rgb(b.pixels[y * scale * b.width + x * scale]) ? 1 : 0;
        }
    }

    return different;
}

// What a picture holds: pixels of the floor, pixels of the shadow, pixels of anything else, and the blocks (a PS2 pixel's) that
// hold both floor and shadow: an edge drawn finer than the PS2's pixels
struct Counts
{
    u32 floor = 0;
    u32 shadow = 0;
    u32 other = 0;
    u32 cutBlocks = 0;
};

Counts Count(const Gs::DisplayImage& image, u32 scale, u32 floor, u32 shadow)
{
    Counts counts;
    for (u32 by = 0; by < image.height / scale; by++)
    {
        for (u32 bx = 0; bx < image.width / scale; bx++)
        {
            u32 inFloor = 0;
            u32 inShadow = 0;
            for (u32 y = 0; y < scale; y++)
            {
                for (u32 x = 0; x < scale; x++)
                {
                    const u32 pixel = Rgb(image.pixels[(by * scale + y) * image.width + bx * scale + x]);
                    inFloor += pixel == floor ? 1 : 0;
                    inShadow += pixel == shadow ? 1 : 0;
                }
            }

            counts.floor += inFloor;
            counts.shadow += inShadow;
            counts.other += scale * scale - inFloor - inShadow;
            counts.cutBlocks += inFloor != 0 && inShadow != 0 ? 1 : 0;
        }
    }

    return counts;
}

int g_failures = 0;

void Check(bool ok, const char* layout, const char* what, const std::string& detail)
{
    if (!ok)
    {
        g_failures++;
        std::printf("FAIL  %s: %s (%s)\n", layout, what, detail.c_str());
    }
}

void Save(const char* folder, const Layout& layout, const char* name, const Gs::DisplayImage& image)
{
    if (folder == nullptr)
    {
        return;
    }

    std::vector<u32> opaque = image.pixels;
    for (u32& pixel : opaque)
    {
        pixel |= 0xFF000000u;
    }

    const std::string path = std::string(folder) + "/shadow-" + std::to_string(layout.width) + "-" + name + ".png";
    if (!WritePng(path, opaque.data(), image.width, image.height))
    {
        g_failures++;
        std::printf("FAIL  can't write %s\n", path.c_str());
    }
}
}

int main(int argc, char** argv)
{
    const char* folder = argc > 1 ? argv[1] : nullptr;
    u32 skipped = 0;
    for (const Layout& layout : Layouts)
    {
        Gs::DisplayImage software;
        Render(layout, 0, false, software);
        Save(folder, layout, "software", software);

        // The software GS's own picture first: the floor, and a shadow darker by what the game asked, nothing else
        const u32 floor = Rgb(software.pixels[(Height - 8) * software.width + 8]);
        const u32 shadow = Rgb(software.pixels[230 * software.width + 270]);
        const Counts reference = Count(software, 1, floor, shadow);
        Check(software.width == layout.width && software.height == Height && reference.other == 0 && reference.shadow > 10000, layout.name,
              "the software GS's picture is floor and shadow",
              std::to_string(reference.floor) + " floor, " + std::to_string(reference.shadow) + " shadow, " + std::to_string(reference.other) + " other");
        // (a 16 bit frame keeps 5 bits a channel)
        const u32 kept = layout.framePsm == Gs::PSMCT32 ? 0xFFu : 0xF8u;
        u32 expected = 0;
        for (u32 shift = 0; shift < 24; shift += 8)
        {
            expected |= ((((FloorColour >> shift) & 0xFF) - Darkened) & kept) << shift;
        }
        Check(floor == (FloorColour & (kept | kept << 8 | kept << 16)) && shadow == expected, layout.name, "the shadow is darker by the game's alpha",
              "floor " + std::to_string(floor) + ", shadow " + std::to_string(shadow));

        Gs::DisplayImage native;
        if (!Render(layout, 1, false, native))
        {
            std::printf("SKIP  %s: no Metal renderer on this machine, or it didn't draw the pass\n", layout.name);
            skipped++;
            continue;
        }

        Save(folder, layout, "metal-1x", native);
        const u32 nativeDifferent = native.width == software.width && native.height == software.height ? Different(software, native, 1) : ~0u;
        Check(nativeDifferent == 0, layout.name, "Metal at 1x draws the software GS's picture", std::to_string(nativeDifferent) + " pixels differ");
        Gs::DisplayImage nativeSharp;
        Check(Render(layout, 1, true, nativeSharp) && nativeSharp.pixels == native.pixels, layout.name, "sharp shadows change nothing at 1x", "differs");

        // At 4x: as the GS's coordinates say, then sharp
        // (off: half a PS2 pixel, two pixels at 4x, along the top and the left; along the right too where the texture is as wide as
        // the picture, 512, and its coordinates wrap round to its first column)
        const u32 lines = layout.width * Scale * 2 + Height * Scale * 2 * (layout.width == 512 ? 2 : 1);
        for (const bool sharp : {false, true})
        {
            const char* name = sharp ? "metal-4x-sharp" : "metal-4x";
            Gs::DisplayImage scaled;
            Check(Render(layout, Scale, sharp, scaled), layout.name, "Metal at 4x draws the pass itself", name);
            Save(folder, layout, name, scaled);
            const bool sized = scaled.width == software.width * Scale && scaled.height == software.height * Scale;
            Check(sized, layout.name, "Metal at 4x draws 4 times the size", std::to_string(scaled.width) + "x" + std::to_string(scaled.height));
            if (!sized)
            {
                continue;
            }

            const u32 different = Different(software, scaled, Scale);
            const Counts counts = Count(scaled, Scale, floor, shadow);
            std::printf("%s, 4x%s: %u shadow pixels (software %u x 16 = %u), %u other, %u blocks cut by the edge, %u sample points differ\n",
                        layout.name, sharp ? " sharp" : "", counts.shadow, reference.shadow, reference.shadow * Scale * Scale, counts.other,
                        counts.cutBlocks, different);
            Check(counts.cutBlocks > 200, layout.name, "the shadow's edge is drawn at 4x", std::to_string(counts.cutBlocks) + " blocks cut by the edge");
            if (sharp)
            {
                Check(different == 0, layout.name, "sharp: every sample point is the software GS's pixel", std::to_string(different) + " differ");
                Check(counts.other == 0, layout.name, "sharp: only floor and shadow", std::to_string(counts.other) + " other pixels");
            }
            else
            {
                // (what the copy as the GS's coordinates say gives today; a change here is a change to the default picture)
                Check(different > 0 && different < 200, layout.name, "off: the shadow is out by under a PS2 pixel", std::to_string(different) + " differ");
                Check(counts.other <= lines && counts.other + 64 > lines, layout.name, "off: dark lines at the picture's edges only",
                      std::to_string(counts.other) + " other pixels");
            }
        }
    }

    if (skipped != 0)
    {
        // (ctest's SKIP_RETURN_CODE)
        return 77;
    }

    std::printf("%s\n", g_failures == 0 ? "shadow pass: ok" : "shadow pass: FAILED");
    return g_failures == 0 ? 0 : 1;
}
