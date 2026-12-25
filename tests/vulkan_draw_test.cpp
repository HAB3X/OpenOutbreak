// The Vulkan device's drawing (ps2-native-runtime/docs/vulkan.md, step V3) against the software GS. The same register writes go to
// two GSs filled with the same local memory: one draws with the CPU's code (the reference), the other has the hardware renderer
// (HwGs) on the Vulkan device as its backend. After each case the second's pages are made current and every byte of the two
// local memories is compared, so a stray write or a lost bit shows. Cases are hand-made one-primitive batches: every blend
// factor combination, every depth test, alpha test with each failure mode, the frame masks, destination alpha test, the colour
// formats, wrap and clamp, dither, the primitive shapes. One test with many overlapping blended primitives checks that a batch
// draws them in order, and one with a tiny descriptor pool checks that pools grow.
//
// The validation layer and synchronisation validation are on; any message from them fails the test. Exit 77 (ctest's skip) when
// the machine has no usable Vulkan or its Vulkan can't read the destination in a shader (no pixel interlock).
//
//   PS2_VULKAN_VALIDATION=1 vulkan_draw_test [--only NAME]
//
// Note on what a pass proves: lavapipe (the software Vulkan the tests run on) has the pixel interlock as a no-op, because it runs
// one fragment at a time. The ordering test then proves the batch's results, not the GPU's ordering; real GPUs must confirm that
// (docs/vulkan.md, step V6).
#include "gs/gs.h"
#include "hw/gpudevice.h"
#include "hardware.h"
#include "hw/hwgs.h"
#include "native.h"
#include "vulkan_test_support.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>
#include <memory>

// What the hardware renderer's file asks of the program it is in. This test starts no window, no OpenGL and no game: it draws
// with the Vulkan device alone, so none of these is ever called (the replacement textures' folder is empty)
namespace Native
{
std::string SettingsFolder() { return std::string(); }
}
namespace NativeGraphics
{
Hardware& GetHardware()
{
    std::fprintf(stderr, "FAIL: the draw test has no hardware\n");
    std::abort();
}
bool RenderContext(SDL_Window**, SDL_GLContext*) { return false; }
bool PresenterContext(SDL_Window**, SDL_GLContext*) { return false; }
}

namespace
{
using namespace NativeGraphics;
using VkTest::Random;

// The picture is 128 x 128 samples: a frame of 8 pages from page 0 and a depth buffer of 8 pages from page 8
constexpr u32 Size = 128;
constexpr u32 FramePage = 0;
constexpr u32 DepthPage = 8;
constexpr u32 MemoryPages = 16;

VulkanDevice* g_device = nullptr;
u32 g_poolSets = 0;

// The factory HwGs is given: a device that is kept in sight so the test can read its counters
std::unique_ptr<GpuDevice> MakeTestDevice(HardwareStats& stats, const Gs::Gs&)
{
    auto device = std::make_unique<VulkanDevice>(stats);
    if (g_poolSets != 0)
    {
        device->SetPoolSets(g_poolSets);
    }
    g_device = device.get();
    return device;
}

enum Shape
{
    Triangle,
    Sprite,
    Line,
    Point,
};

// One hand-made primitive and the state it is drawn with (the GS's registers in their own units)
struct Case
{
    const char* name = "";
    u32 framePsm = Gs::PSMCT32;  // CT32, CT24, CT16, CT16S
    u32 depthPsm = Gs::PSMZ32;   // Z32, Z24, Z16, Z16S
    u32 fbmsk = 0;
    u32 zmsk = 1;                // 1: the depth isn't written
    u32 ztst = 1;                // ALWAYS
    u32 ate = 0, atst = 1, aref = 0, afail = 0;
    u32 date = 0, datm = 0;
    u32 abe = 0, a = 0, b = 1, c = 0, d = 1, fix = 0x40;
    u32 colclamp = 1, pabe = 0, fba = 0;
    u32 dthe = 0;
    u64 dimx = 0;
    Shape shape = Triangle;
    u32 colour = 0x80402010;     // R, G, B, A in the low to high bytes
    u32 z = 0x1000;
};

u64 Xyz(s32 x, s32 y, u32 z) { return static_cast<u64>(static_cast<u16>(x * 16)) | static_cast<u64>(static_cast<u16>(y * 16)) << 16 | static_cast<u64>(z) << 32; }

void Send(Gs::Gs& gs, const Case& c)
{
    using namespace Gs;
    gs.WriteRegister(FRAME_1, FramePage | 2ull << 16 | static_cast<u64>(c.framePsm) << 24 | static_cast<u64>(c.fbmsk) << 32);
    gs.WriteRegister(ZBUF_1, DepthPage | static_cast<u64>(c.depthPsm & 0xF) << 24 | static_cast<u64>(c.zmsk) << 32);
    gs.WriteRegister(XYOFFSET_1, 0);
    gs.WriteRegister(SCISSOR_1, 0ull | static_cast<u64>(Size - 1) << 16 | 0ull << 32 | static_cast<u64>(Size - 1) << 48);
    gs.WriteRegister(TEST_1, c.ate | c.atst << 1 | c.aref << 4 | c.afail << 12 | c.date << 14 | c.datm << 15 | 1u << 16 | c.ztst << 17);
    gs.WriteRegister(ALPHA_1, c.a | c.b << 2 | c.c << 4 | c.d << 6 | static_cast<u64>(c.fix) << 32);
    gs.WriteRegister(COLCLAMP, c.colclamp);
    gs.WriteRegister(PABE, c.pabe);
    gs.WriteRegister(FBA_1, c.fba);
    gs.WriteRegister(DTHE, c.dthe);
    gs.WriteRegister(DIMX, c.dimx);
    const u32 prim = c.shape == Triangle ? 3 : c.shape == Sprite ? 6 : c.shape == Line ? 1 : 0;
    gs.WriteRegister(PRIM, prim | static_cast<u64>(c.abe) << 6);
    gs.WriteRegister(RGBAQ, c.colour | 0x3F800000ull << 32);
    switch (c.shape)
    {
    case Triangle:
        gs.WriteRegister(XYZ2, Xyz(8, 8, c.z));
        gs.WriteRegister(XYZ2, Xyz(120, 24, c.z));
        gs.WriteRegister(XYZ2, Xyz(40, 116, c.z));
        break;
    case Sprite:
        gs.WriteRegister(XYZ2, Xyz(10, 12, c.z));
        gs.WriteRegister(XYZ2, Xyz(110, 100, c.z));
        break;
    case Line:
        gs.WriteRegister(XYZ2, Xyz(6, 9, c.z));
        gs.WriteRegister(XYZ2, Xyz(118, 70, c.z));
        break;
    case Point:
        gs.WriteRegister(XYZ2, Xyz(33, 44, c.z));
        break;
    }
}

// Both GSs, their memory the same, the second drawing on the GPU
class Pair
{
public:
    Pair(Random& random) : random_(random)
    {
        ref_ = std::make_unique<Gs::Gs>();
        hw_ = std::make_unique<Gs::Gs>();
        Fill(true);
        backend_ = MakeHardwareBackend(*hw_, 1, MakeTestDevice, &stats);
    }
    ~Pair()
    {
        backend_.reset();
    }
    bool Started() const { return backend_ != nullptr; }

    // Random words in the frame and depth pages, the same in both, the GPU's copies told they're out of date. Words of zero,
    // of only the top byte and of an all-ones colour are among them, as the blends and tests meet them in a game
    void Fill(bool first = false)
    {
        u32* a = reinterpret_cast<u32*>(ref_->memory());
        u32* b = reinterpret_cast<u32*>(hw_->memory());
        for (u32 i = 0; i < MemoryPages * 2048; i++)
        {
            u32 word = random_.Next();
            switch (random_.Below(10))
            {
            case 0: word = 0; break;
            case 1: word &= 0xFF000000u; break;
            case 2: word |= 0x00FFFFFFu; break;
            case 3: word &= 0x80008000u; break;
            default: break;
            }
            a[i] = b[i] = word;
        }
        if (!first)
        {
            for (u32 page = 0; page < MemoryPages; page++)
            {
                backend_->CpuWrote(page);
            }
        }
    }

    // The same case drawn by each; the GPU's drawing then made current and every byte compared
    bool Run(const Case& c, size_t allowed = 0)
    {
        Send(*ref_, c);
        Send(*hw_, c);
        return Compare(c.name, allowed);
    }
    // The GPU's drawing made current in the hardware GS's local memory
    void MakeCurrent()
    {
        Gs::PageSet pages;
        pages.reset();
        for (u32 page = 0; page < MemoryPages; page++)
        {
            pages.set(page);
        }
        backend_->BeforeCpuRead(pages);
    }
    // Every byte of the two local memories compared; more than `allowed` words that differ fails (what the exceptions are: where
    // it is used)
    bool Compare(const char* what, size_t allowed = 0)
    {
        MakeCurrent();
        const u32* a = reinterpret_cast<const u32*>(ref_->memory());
        const u32* b = reinterpret_cast<const u32*>(hw_->memory());
        size_t different = 0;
        for (u32 i = 0; i < MemoryPages * 2048; i++)
        {
            if (a[i] != b[i])
            {
                if (different < 3)
                {
                    std::fprintf(stderr, "  %s: word %u (page %u) is %08x, the software GS has %08x\n", what, i, i / 2048, b[i], a[i]);
                }
                different++;
            }
        }
        if (different > allowed)
        {
            std::fprintf(stderr, "FAIL %s: %zu words differ\n", what, different);
            VkTest::g_failures++;
        }
        else if (different != 0)
        {
            std::printf("  %s: %zu words differ (allowed: up to %zu)\n", what, different, allowed);
        }
        return different <= allowed;
    }

    Gs::Gs& Reference() { return *ref_; }
    Gs::Gs& Hardware() { return *hw_; }
    const HardwareStats* stats = nullptr;

private:
    Random& random_;
    std::unique_ptr<Gs::Gs> ref_;
    std::unique_ptr<Gs::Gs> hw_;
    std::unique_ptr<Gs::Backend> backend_;

public:
    Gs::Backend& Backend() { return *backend_; }
};

const u32 FramePsms[] = {Gs::PSMCT32, Gs::PSMCT24, Gs::PSMCT16, Gs::PSMCT16S};
const u32 DepthPsms[] = {Gs::PSMZ32, Gs::PSMZ24, Gs::PSMZ16, Gs::PSMZ16S};
const u32 ValidAB[] = {0, 1, 2};

u32 ColourOf(Random& random) { return random.Next(); }

// Cases that set the same fields over and over share a way to name themselves
char g_nameBuffer[128];
const char* Name(const char* format, u32 a = 0, u32 b = 0, u32 c = 0, u32 d = 0, u32 e = 0)
{
    std::snprintf(g_nameBuffer, sizeof(g_nameBuffer), format, a, b, c, d, e);
    return g_nameBuffer;
}

// Every blend factor combination (A - B) * C + D, in every colour format, with the colours clamped and wrapped
void BlendCases(Pair& pair, Random& random)
{
    u32 cases = 0;
    for (u32 clamp = 0; clamp < 2; clamp++)
    {
        for (u32 psm : FramePsms)
        {
            for (u32 a : ValidAB)
            {
                for (u32 b : ValidAB)
                {
                    for (u32 c = 0; c < 3; c++)
                    {
                        for (u32 d : ValidAB)
                        {
                            Case t;
                            t.name = Name("blend psm %x A%u B%u C%u D%u", psm, a, b, c, d);
                            t.framePsm = psm;
                            t.abe = 1;
                            t.a = a;
                            t.b = b;
                            t.c = c;
                            t.d = d;
                            t.fix = random.Below(256);
                            t.colclamp = clamp;
                            t.colour = ColourOf(random);
                            t.shape = (cases % 5 == 4) ? Sprite : Triangle;
                            pair.Fill();
                            pair.Run(t);
                            cases++;
                        }
                    }
                }
            }
        }
    }
    std::printf("blend: %u cases\n", cases);
}

// The depth test, its write, each depth format, with some of the colour formats
void DepthCases(Pair& pair, Random& random)
{
    u32 cases = 0;
    for (u32 depthPsm : DepthPsms)
    {
        for (u32 ztst = 0; ztst < 4; ztst++)
        {
            for (u32 zmsk = 0; zmsk < 2; zmsk++)
            {
                for (u32 psm : {Gs::PSMCT32, Gs::PSMCT24, Gs::PSMCT16})
                {
                    for (u32 abe = 0; abe < 2; abe++)
                    {
                        Case t;
                        t.name = Name("depth z %x ztst %u zmsk %u psm %x abe %u", depthPsm, ztst, zmsk, psm, abe);
                        t.depthPsm = depthPsm;
                        t.ztst = ztst;
                        t.zmsk = zmsk;
                        t.framePsm = psm;
                        t.abe = abe;
                        t.a = 0;
                        t.b = 2;
                        t.c = 0;
                        t.d = 1;
                        t.colour = ColourOf(random);
                        const u32 limit = depthPsm == Gs::PSMZ16 || depthPsm == Gs::PSMZ16S ? 0xFFFF : depthPsm == Gs::PSMZ24 ? 0xFFFFFF : 0xFFFFFFFF;
                        t.z = random.Next() & limit;
                        // The middle of the range is where a random depth buffer's words fall about half the time each way
                        if (random.Below(2) == 0)
                        {
                            t.z = (limit / 2) + random.Below(1000);
                        }
                        pair.Fill();
                        pair.Run(t);
                        cases++;
                    }
                }
            }
        }
    }
    std::printf("depth: %u cases\n", cases);
}

// Every alpha test mode with every failure mode: what each leaves of the colour and the depth
void AlphaTestCases(Pair& pair, Random& random)
{
    u32 cases = 0;
    const u32 refs[] = {0, 0x40, 0x80, 0xFF};
    const u32 alphas[] = {0, 0x3F, 0x40, 0x80, 0xC0, 0xFF};
    for (u32 psm : {Gs::PSMCT32, Gs::PSMCT16})
    {
        for (u32 atst = 0; atst < 8; atst++)
        {
            for (u32 afail = 0; afail < 4; afail++)
            {
                for (u32 aref : refs)
                {
                    const u32 alpha = alphas[random.Below(6)];
                    Case t;
                    t.name = Name("alpha test psm %x atst %u afail %u aref %x alpha %x", psm, atst, afail, aref, alpha);
                    t.framePsm = psm;
                    t.ate = 1;
                    t.atst = atst;
                    t.afail = afail;
                    t.aref = aref;
                    t.zmsk = 0;
                    t.ztst = 2;
                    t.colour = (ColourOf(random) & 0x00FFFFFF) | alpha << 24;
                    t.z = 0x7FFFFFFF;
                    pair.Fill();
                    pair.Run(t);
                    cases++;
                }
            }
        }
    }
    std::printf("alpha test: %u cases\n", cases);
}

// Frame masks (the pixels' bits the draw keeps), in each colour format, with and without blending
void FrameMaskCases(Pair& pair, Random& random)
{
    u32 cases = 0;
    for (u32 psm : FramePsms)
    {
        for (u32 i = 0; i < 24; i++)
        {
            Case t;
            t.name = Name("frame mask psm %x case %u", psm, i);
            t.framePsm = psm;
            t.fbmsk = i == 0 ? 0xFFFFFFFF : i == 1 ? 0xFF000000 : i == 2 ? 0x00FFFFFF : i == 3 ? 0x80000000 : random.Next();
            t.abe = i & 1;
            t.zmsk = 0;
            t.ztst = 1;
            t.colour = ColourOf(random);
            pair.Fill();
            pair.Run(t);
            cases++;
        }
    }
    std::printf("frame mask: %u cases\n", cases);
}

// The destination alpha test, with and without the depth write, and the forced alpha bit (FBA)
void DestinationAlphaCases(Pair& pair, Random& random)
{
    u32 cases = 0;
    for (u32 psm : FramePsms)
    {
        for (u32 date = 0; date < 2; date++)
        {
            for (u32 datm = 0; datm < 2; datm++)
            {
                for (u32 fba = 0; fba < 2; fba++)
                {
                    for (u32 zmsk = 0; zmsk < 2; zmsk++)
                    {
                        Case t;
                        t.name = Name("destination alpha psm %x date %u datm %u fba %u zmsk %u", psm, date, datm, fba, zmsk);
                        t.framePsm = psm;
                        t.date = date;
                        t.datm = datm;
                        t.fba = fba;
                        t.zmsk = zmsk;
                        t.ztst = 1;
                        t.abe = fba;
                        t.colour = ColourOf(random);
                        pair.Fill();
                        pair.Run(t);
                        cases++;
                    }
                }
            }
        }
    }
    std::printf("destination alpha and FBA: %u cases\n", cases);
}

// PABE (blend only where the source alpha's top bit is set), with each destination format
void PabeCases(Pair& pair, Random& random)
{
    u32 cases = 0;
    for (u32 psm : FramePsms)
    {
        for (u32 alpha : {0x00u, 0x7Fu, 0x80u, 0xFFu})
        {
            Case t;
            t.name = Name("pabe psm %x alpha %x", psm, alpha);
            t.framePsm = psm;
            t.abe = 1;
            t.pabe = 1;
            t.a = 0;
            t.b = 1;
            t.c = 0;
            t.d = 1;
            t.colour = (ColourOf(random) & 0xFFFFFF) | alpha << 24;
            pair.Fill();
            pair.Run(t);
            cases++;
        }
    }
    std::printf("pabe: %u cases\n", cases);
}

// Dither of the 16 bit formats, with random matrices
void DitherCases(Pair& pair, Random& random)
{
    u32 cases = 0;
    for (u32 psm : {Gs::PSMCT16, Gs::PSMCT16S, Gs::PSMCT32})
    {
        for (u32 i = 0; i < 6; i++)
        {
            Case t;
            t.name = Name("dither psm %x case %u", psm, i);
            t.framePsm = psm;
            t.dthe = 1;
            t.dimx = (static_cast<u64>(random.Next()) << 32 | random.Next()) & 0x7777777777777777ull;
            t.abe = i & 1;
            t.colour = ColourOf(random);
            pair.Fill();
            pair.Run(t);
            cases++;
        }
    }
    std::printf("dither: %u cases\n", cases);
}

// A frame in a depth format (a game that draws the depth buffer's bits as a colour, or a shadow's into it), each with and without
// blending and a frame mask. The 32 and 24 bit ones are compared with the software GS. The 16 bit ones are not: the software GS
// writes a colour into a Z16 frame as its low 16 bits as they are, where both GPU devices (this one and Metal) pack it as a 16 bit
// colour, as for a CT16 frame (nothing in the games uses such a frame). Those are checked against the packing itself
void DepthFrameCases(Pair& pair, Random& random)
{
    u32 cases = 0;
    for (u32 psm : DepthPsms)
    {
        for (u32 abe = 0; abe < 2; abe++)
        {
            for (u32 masked = 0; masked < 2; masked++)
            {
                Case t;
                t.name = Name("depth format frame psm %x abe %u masked %u", psm, abe, masked);
                t.framePsm = psm;
                t.abe = abe;
                t.fbmsk = masked ? random.Next() : 0;
                t.colour = ColourOf(random);
                pair.Fill();
                if (psm == Gs::PSMZ16 || psm == Gs::PSMZ16S)
                {
                    if (abe == 0 && masked == 0)
                    {
                        // A plain draw: the pixel inside the triangle is the colour packed as 5 5 5 1 bits
                        Send(pair.Hardware(), t);
                        pair.MakeCurrent();
                        const u32 c = t.colour;
                        const u32 packed = (c & 0xFF) >> 3 | ((c >> 8) & 0xFF) >> 3 << 5 | ((c >> 16) & 0xFF) >> 3 << 10 | ((c >> 24) & 0x80) << 8;
                        const u32 got = pair.Hardware().ReadPixel(psm, 60, 40, FramePage * 32, 2);
                        if (got != packed)
                        {
                            std::fprintf(stderr, "FAIL %s: pixel is %04x, a 16 bit colour packs to %04x\n", t.name, got, packed);
                            VkTest::g_failures++;
                        }
                        cases++;
                    }
                    continue;
                }
                pair.Run(t);
                cases++;
            }
        }
    }
    std::printf("frames in depth formats: %u cases\n", cases);
}

// The shapes: a triangle, a sprite, a line and a point, each plain and blended
void ShapeCases(Pair& pair, Random& random)
{
    u32 cases = 0;
    for (Shape shape : {Triangle, Sprite, Line, Point})
    {
        for (u32 abe = 0; abe < 2; abe++)
        {
            for (u32 psm : {Gs::PSMCT32, Gs::PSMCT16})
            {
                Case t;
                t.name = Name("shape %u abe %u psm %x", static_cast<u32>(shape), abe, psm);
                t.shape = shape;
                t.abe = abe;
                t.framePsm = psm;
                t.zmsk = 0;
                t.colour = ColourOf(random);
                pair.Fill();
                // The software GS draws a line as one pixel for each step along its longer side, each pixel rounded; the GPU draws it
                // by its own line rule (as the Metal device does, which also draws lines with Metal's own rule), which picks other
                // pixels along parts of it and at its ends. The difference is bounded by the line's length
                pair.Run(t, shape == Line ? 112 : 0);
                cases++;
            }
        }
    }
    std::printf("shapes: %u cases\n", cases);
}

// True when the sample point of a pixel lies exactly on one of the triangle's edges (the corners are in sixteenths of a pixel). The GS
// samples a pixel at its top-left corner; the GPU renderer moves the picture half a pixel so the GPU's pixel centres are those
// points. What a rasteriser does with a point exactly on an edge is its own rule (the software GS's, and each GPU's: the Vulkan
// specification leaves it to the implementation), so the order test leaves such triangles out and draws only ones every
// rasteriser agrees on
bool SampleOnEdge(const s32 (&x)[3], const s32 (&y)[3])
{
    for (u32 e = 0; e < 3; e++)
    {
        const s32 xa = x[e], ya = y[e], xb = x[(e + 1) % 3], yb = y[(e + 1) % 3];
        const s32 dx = xb - xa, dy = yb - ya;
        for (s32 j = std::max(0, std::min(ya, yb) / 16); j <= std::min<s32>(Size - 1, std::max(ya, yb) / 16 + 1); j++)
        {
            for (s32 i = std::max(0, std::min(xa, xb) / 16); i <= std::min<s32>(Size - 1, std::max(xa, xb) / 16 + 1); i++)
            {
                if (dx * (16 * j - ya) - dy * (16 * i - xa) == 0)
                {
                    return true;
                }
            }
        }
    }
    return false;
}

u64 XyzSixteenths(s32 x, s32 y, u32 z) { return static_cast<u64>(static_cast<u16>(x)) | static_cast<u64>(static_cast<u16>(y)) << 16 | static_cast<u64>(z) << 32; }

// Many triangles, all over the same pixels, each blending over what the ones before left: the result depends on the order they
// are drawn in. One batch (one state), so the order is the device's to keep (the interlock). The same triangles go to both GSs
void OrderCase(Pair& pair, Random& random)
{
    pair.Fill();
    constexpr u32 Triangles = 300;
    const u64 batchesBefore = pair.stats->batches;
    Case t;
    t.name = "order";
    t.abe = 1;
    t.a = 0;
    t.b = 1;
    t.c = 0;
    t.d = 1;
    t.zmsk = 1;
    t.ztst = 1;
    std::vector<u64> colours;
    std::vector<u64> corners;
    u32 rejected = 0;
    while (colours.size() < Triangles)
    {
        s32 x[3], y[3];
        for (u32 k = 0; k < 3; k++)
        {
            // Each corner a random point of a region (in sixteenths of a pixel), the three far enough apart to be a real triangle
            x[k] = static_cast<s32>(random.Below((k == 0 ? 40 : 90) * 16)) + (k == 1 ? 30 * 16 : k == 2 ? 5 * 16 : 0);
            y[k] = static_cast<s32>(random.Below((k == 0 ? 40 : 90) * 16)) + (k == 2 ? 30 * 16 : 0);
        }
        const u32 colour = random.Next() | 0x20000000;
        if (SampleOnEdge(x, y))
        {
            rejected++;
            continue;
        }
        colours.push_back(colour);
        for (u32 k = 0; k < 3; k++)
        {
            corners.push_back(XyzSixteenths(x[k], y[k], 0));
        }
    }
    for (Gs::Gs* gs : {&pair.Reference(), &pair.Hardware()})
    {
        // (the state and one triangle of its own colour, then the rest with the same state)
        Send(*gs, t);
        for (u32 i = 0; i < Triangles; i++)
        {
            gs->WriteRegister(Gs::RGBAQ, colours[i] | 0x3F800000ull << 32);
            for (u32 k = 0; k < 3; k++)
            {
                gs->WriteRegister(Gs::XYZ2, corners[i * 3 + k]);
            }
        }
    }
    pair.Compare("order of overlapping blended triangles");
    // Where the device orders the pixels itself (the interlock, the attachment path) they went to the GPU as a batch or two that held
    // them all, not a draw each. Where it doesn't (the feedback and copy paths) HwGs cut the batch wherever two triangles overlap:
    // many batches, but not more than a batch for each triangle, and the cut must have happened (the triangles do overlap)
    const u64 batches = pair.stats->batches - batchesBefore;
    std::printf("order: %u overlapping blended triangles (%u more chosen and left out: a sample point on an edge) in %llu batch(es)\n",
                Triangles + 1, rejected, static_cast<unsigned long long>(batches));
    // (decided by the path, not by what the device says it needs: the test is what checks that the device says it)
    if (g_device->Blending() == BlendPath::Feedback || g_device->Blending() == BlendPath::CopyOfTarget)
    {
        CHECK(g_device->SplitsAtOverlap());
        CHECK(batches > 20 && batches <= Triangles + 1);
    }
    else
    {
        CHECK(batches >= 1 && batches < 20);
    }
}

// A tiny descriptor pool and many batches before anything is read: the pools grow (with reuse off, a set for each batch)
void PoolCase(Pair& pair, Random& random)
{
    // (a set for each draw: with sets reused these draws, which bind the same images, would share one)
    g_device->SetReuse(false);
    pair.Fill();
    const u32 poolsBefore = g_device->DescriptorPools();
    for (Gs::Gs* gs : {&pair.Reference(), &pair.Hardware()})
    {
        Random again(77);
        for (u32 i = 0; i < 40; i++)
        {
            Case t;
            t.abe = 1;
            // A different blend each time: a batch each
            t.a = i % 3;
            t.b = (i / 3) % 3;
            t.c = (i / 9) % 3;
            t.d = 1;
            t.fix = i * 6;
            t.colour = again.Next();
            Send(*gs, t);
        }
    }
    (void)random;
    pair.Compare("40 batches in a pool of 4 sets");
    std::printf("pools: %u before, %u after 40 batches in pools of %u sets\n", poolsBefore, g_device->DescriptorPools(), g_poolSets);
    CHECK(g_device->DescriptorPools() > poolsBefore);
}

// Draws that bind the same images and have the same constants share one descriptor set and one staged copy of the constants
void ReuseCase(Pair& pair, Random& random)
{
    pair.Fill();
    const VulkanCounts before = g_device->Counts();
    for (Gs::Gs* gs : {&pair.Reference(), &pair.Hardware()})
    {
        Random again(91);
        for (u32 i = 0; i < 40; i++)
        {
            Case t;
            t.abe = 1;
            // A different blend each time: a batch each (the constants differ in the blend fields, the images are the same)
            t.a = i % 3;
            t.b = (i / 3) % 3;
            t.c = (i / 9) % 3;
            t.d = 1;
            t.fix = i * 6;
            t.colour = again.Next();
            Send(*gs, t);
        }
    }
    (void)random;
    pair.Compare("40 batches that bind the same images");
    const VulkanCounts after = g_device->Counts();
    const u64 draws = after.draws - before.draws;
    const u64 made = after.descriptorSets - before.descriptorSets;
    const u64 reused = after.descriptorSetsReused - before.descriptorSetsReused;
    std::printf("reuse: %llu draws, %llu descriptor sets made, %llu reused\n", static_cast<unsigned long long>(draws),
                static_cast<unsigned long long>(made), static_cast<unsigned long long>(reused));
    CHECK(draws >= 40);
    CHECK(made < draws / 2);
    CHECK(reused > draws / 2);
}

// A scene's draws a second time after the specialised pipelines for the first have been made: the pictures are those of the general
// pipeline (the compare against the software renderer), and the draws used the specialised pipelines
void SpecialiseCase(Pair& pair, Random& random)
{
    pair.Fill();
    const VulkanCounts before = g_device->Counts();
    for (u32 round = 0; round < 2; round++)
    {
        for (Gs::Gs* gs : {&pair.Reference(), &pair.Hardware()})
        {
            Random again(33);
            for (u32 i = 0; i < 30; i++)
            {
                Case t;
                t.abe = 1;
                t.a = i % 3;
                t.b = (i / 3) % 3;
                t.c = (i / 9) % 3;
                t.d = (i / 27) % 3;
                t.fix = i * 7;
                t.colour = again.Next();
                Send(*gs, t);
            }
        }
        pair.Compare("30 batches with specialised pipelines");
        // (the first round asked for them; they are ready before the second)
        g_device->WaitForPipelines();
    }
    (void)random;
    const VulkanCounts after = g_device->Counts();
    const u64 specialised = after.drawsSpecialised - before.drawsSpecialised;
    const u64 general = after.drawsWaitingForPipeline - before.drawsWaitingForPipeline;
    std::printf("specialise: %llu draws used a specialised pipeline, %llu the general one; %llu specialised pipelines made\n",
                static_cast<unsigned long long>(specialised), static_cast<unsigned long long>(general),
                static_cast<unsigned long long>(after.pipelinesSpecialised - before.pipelinesSpecialised));
    if (g_device->Specialises())
    {
        CHECK(specialised >= 30);
        CHECK(after.pipelinesSpecialised > before.pipelinesSpecialised);
    }
    else
    {
        CHECK(specialised == 0 && after.pipelinesSpecialised == before.pipelinesSpecialised);
    }
}

struct Test
{
    const char* name;
    void (*run)(Pair&, Random&);
    u32 poolSets;
};

const Test Tests[] = {
    {"blend", BlendCases, 0},
    {"depth", DepthCases, 0},
    {"alphatest", AlphaTestCases, 0},
    {"framemask", FrameMaskCases, 0},
    {"destinationalpha", DestinationAlphaCases, 0},
    {"pabe", PabeCases, 0},
    {"dither", DitherCases, 0},
    {"depthframes", DepthFrameCases, 0},
    {"shapes", ShapeCases, 0},
    {"order", OrderCase, 0},
    {"pools", PoolCase, 4},
    {"reuse", ReuseCase, 0},
    {"specialise", SpecialiseCase, 0},
};
}

int main(int argc, char** argv)
{
    const char* only = nullptr;
    for (int i = 1; i + 1 < argc; i++)
    {
        if (std::strcmp(argv[i], "--only") == 0)
        {
            only = argv[i + 1];
        }
    }

    VkTest::Context context;
    const int started = context.Start();
    if (started != 0)
    {
        return started;
    }
    // PS2_VULKAN_BLEND forces a path (the ctest entries do): the test must run on that path, not on another one or none
    const char* forced = std::getenv("PS2_VULKAN_BLEND");
    const bool forcedOne = forced != nullptr && forced[0] != '\0' && std::strcmp(forced, "barriers") != 0;
    std::printf("blending path: %s\n", BlendPathName(context.device->Blending()));
    if (!context.device->ReadsDestination())
    {
        if (forcedOne)
        {
            std::fprintf(stderr, "FAIL: PS2_VULKAN_BLEND=%s but the device has no such path\n", forced);
            return 1;
        }
        std::fprintf(stderr, "SKIP: this GPU has no way to read the destination in a shader: nothing to draw with\n");
        return 77;
    }
    if (forcedOne && std::strcmp(BlendPathWord(context.device->Blending()), forced) != 0)
    {
        std::fprintf(stderr, "FAIL: PS2_VULKAN_BLEND=%s but the device took the %s path\n", forced, BlendPathWord(context.device->Blending()));
        return 1;
    }
    // (HwGs makes its own devices)
    context.device.reset();

    for (const Test& test : Tests)
    {
        if (only != nullptr && std::strcmp(only, test.name) != 0)
        {
            continue;
        }
        g_poolSets = test.poolSets;
        Random random(0x5EED0000u + static_cast<u32>(std::strlen(test.name)));
        Pair pair(random);
        if (!pair.Started())
        {
            std::fprintf(stderr, "FAIL: the hardware renderer didn't start on the Vulkan device\n");
            return 1;
        }
        const u64 drawnBefore = pair.stats->drawn;
        const u64 fallbacksBefore = pair.stats->fallbacks;
        test.run(pair, random);
        const u64 drawn = pair.stats->drawn - drawnBefore;
        const u64 fallbacks = pair.stats->fallbacks - fallbacksBefore;
        std::printf("%s: drawn by the GPU %llu, left to the software rasteriser %llu", test.name, static_cast<unsigned long long>(drawn),
                    static_cast<unsigned long long>(fallbacks));
        if (fallbacks != 0 && pair.stats->lastFallback != nullptr)
        {
            std::printf(" (last: %s)", pair.stats->lastFallback);
        }
        std::printf("\n");
        // A case the GPU didn't draw proves nothing about the GPU: every one must have been drawn by it
        CHECK(drawn > 0);
        CHECK(fallbacks == 0);
        CHECK(g_device->RefusedCalls() == 0);
    }
    g_device = nullptr;
    CHECK(VulkanDevice::ValidationMessages() == 0);
    if (VkTest::g_failures != 0)
    {
        std::fprintf(stderr, "vulkan_draw_test: %d failed\n", VkTest::g_failures);
        return 1;
    }
    std::printf("vulkan_draw_test: passed, validation clean\n");
    return 0;
}
