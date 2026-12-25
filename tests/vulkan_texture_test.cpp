// The Vulkan device's textures (ps2-native-runtime/docs/vulkan.md, step V2 part c) against the CPU: textures decoded from GS memory
// by the GPU compared texel by texel with the software GS's own decode (Gs::BackendTexel) for every texture format and every CLUT
// case, textures uploaded and read back, mipmaps against a plain 2 x 2 average, and the upscale against Catmull-Rom's cubic
// worked out on the CPU (the one check with a tolerance: one step of a colour, for the rounding of the GPU's floats). The validation
// layer and synchronisation validation are on; any message from them fails the test. Exit 77 (ctest's skip) when the machine has
// no usable Vulkan.
//
//   PS2_VULKAN_VALIDATION=1 vulkan_texture_test
#include "gs/backend.h"
#include "vulkan_test_support.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
using namespace NativeGraphics;
using VkTest::Random;

// Random memory with the values that matter to the decode: whole words of zero (a colour of zero, which TEXA's AEM looks for) and
// words with only the alpha bit set, among the random ones
void FillMemory(Gs::Gs& gs, Random& random)
{
    u32* words = reinterpret_cast<u32*>(gs.memory());
    for (u32 i = 0; i < Gs::LocalMemoryBytes / 4; i++)
    {
        u32 word = random.Next();
        switch (random.Below(8))
        {
        case 0: word = 0; break;
        case 1: word &= 0x80008000u; break;
        case 2: word &= 0xFF000000u; break;
        case 3: word &= 0x0F000000u | 0x00F0F0F0u; break;
        default: break;
        }
        words[i] = word;
    }
}

Gs::PageSet AllPages()
{
    Gs::PageSet pages;
    pages.set();
    return pages;
}

struct Format
{
    const char* name;
    u32 psm;
    bool indexed;
};

const Format Formats[] = {
    {"CT32", Gs::PSMCT32, false}, {"CT24", Gs::PSMCT24, false}, {"CT16", Gs::PSMCT16, false}, {"CT16S", Gs::PSMCT16S, false},
    {"Z32", Gs::PSMZ32, false},   {"Z24", Gs::PSMZ24, false},   {"Z16", Gs::PSMZ16, false},   {"Z16S", Gs::PSMZ16S, false},
    {"T8", Gs::PSMT8, true},      {"T4", Gs::PSMT4, true},      {"T8H", Gs::PSMT8H, true},    {"T4HL", Gs::PSMT4HL, true},
    {"T4HH", Gs::PSMT4HH, true},
};

constexpr u32 ClutFormats[] = {Gs::PSMCT32, Gs::PSMCT24, Gs::PSMCT16, Gs::PSMCT16S};

// One decode case: the GS set up as a game would (TEXA, the TEX0 that loads the CLUT), the GPU's decode of three levels, and the
// CPU's decode of every texel of them
void DecodeCase(VulkanDevice& device, const Format& format, u32 cpsm, u32 csm, Random& random)
{
    auto gs = std::make_unique<Gs::Gs>();
    FillMemory(*gs, random);

    Gs::RegTexa texa{};
    texa.value = 0;
    texa.ta0 = random.Below(256);
    texa.ta1 = random.Below(256);
    texa.aem = random.Below(2);
    gs->WriteRegister(Gs::TEXA, texa.value);

    // The three levels: 128 x 64, 64 x 32 and 32 x 16 texels in buffers 128 wide, at three bases
    const u32 bps[3] = {64, 160, 224};
    Gs::RegTex0 tex0{};
    tex0.value = 0;
    tex0.tbp0 = bps[0];
    tex0.tbw = 2;
    tex0.psm = format.psm;
    tex0.tw = 7;
    tex0.th = 6;
    tex0.tcc = 1;
    u32 csa = 0;
    if (format.indexed)
    {
        csa = random.Below(cpsm == Gs::PSMCT32 || cpsm == Gs::PSMCT24 ? 16 : (format.psm == Gs::PSMT8 || format.psm == Gs::PSMT8H) ? 2 : 32);
        if (format.psm == Gs::PSMT8 || format.psm == Gs::PSMT8H)
        {
            // An 8 bit index fills 256 entries: the 16 bit entries start at an even sixteen so they stay inside the buffer's 512
            csa &= (cpsm == Gs::PSMCT32 || cpsm == Gs::PSMCT24) ? 15u : 1u;
        }
        tex0.cbp = 400 + random.Below(40) * 32;
        tex0.cpsm = cpsm;
        tex0.csm = csm;
        tex0.csa = csa;
        tex0.cld = 1;
        if (csm != 0)
        {
            Gs::RegTexclut clutRegister{};
            clutRegister.value = 0;
            clutRegister.cbw = 2;
            clutRegister.cou = random.Below(4);
            clutRegister.cov = random.Below(32);
            gs->WriteRegister(Gs::TEXCLUT, clutRegister.value);
        }
    }
    gs->WriteRegister(Gs::TEX0_1, tex0.value);

    DecodeJob job = {};
    job.levelCount = 3;
    for (u32 i = 0; i < 3; i++)
    {
        Gs::TextureLevel& level = job.levels[i];
        level.bp = bps[i];
        level.bw = 2;
        level.psm = format.psm;
        level.width = 128u >> i;
        level.height = 64u >> i;
        job.rects[i] = Rect{0, 0, static_cast<s32>(level.width) - 1, static_cast<s32>(level.height) - 1};
    }
    job.indexed = format.indexed;
    job.cpsm = cpsm;
    job.csa = csa;
    job.ta0 = texa.ta0;
    job.ta1 = texa.ta1;
    job.aem = texa.aem;
    job.clut = gs->clut();
    job.clutVersion = gs->clutVersion();

    device.UploadMemory(AllPages(), gs->memory());
    const u32 widths[3] = {128, 64, 32};
    const u32 heights[3] = {64, 32, 16};
    const TextureId texture = device.MakeTexture(widths, heights, 3);
    CHECK(texture != 0);
    device.DecodeLevels(texture, job);

    for (u32 i = 0; i < 3; i++)
    {
        std::vector<u32> got;
        CHECK(device.ReadTexture(texture, i, got));
        std::vector<u32> expected(static_cast<size_t>(widths[i]) * heights[i]);
        for (u32 y = 0; y < heights[i]; y++)
        {
            for (u32 x = 0; x < widths[i]; x++)
            {
                expected[static_cast<size_t>(y) * widths[i] + x] = Gs::BackendTexel(*gs, job.levels[i], x, y, tex0);
            }
        }
        char what[160];
        std::snprintf(what, sizeof(what), "%s level %u (CLUT %s, cpsm %u, csm %u, csa %u, TEXA %u/%u/%u)", format.name, i,
                      format.indexed ? "used" : "unused", cpsm, csm, csa, static_cast<u32>(texa.ta0), static_cast<u32>(texa.ta1),
                      static_cast<u32>(texa.aem));
        CHECK(got.size() == expected.size());
        if (got.size() == expected.size())
        {
            VkTest::SameWords(what, got.data(), expected.data(), got.size(), widths[i]);
        }
    }

    // A part of one level decoded again from other memory: only the part changes, the rest stays
    auto other = std::make_unique<Gs::Gs>();
    FillMemory(*other, random);
    other->WriteRegister(Gs::TEXA, texa.value);
    other->WriteRegister(Gs::TEX0_1, tex0.value);
    device.UploadMemory(AllPages(), other->memory());
    DecodeJob part = job;
    part.clut = other->clut();
    for (u32 i = 0; i < 3; i++)
    {
        part.rects[i] = Rect{1, 1, 0, 0};
    }
    const Rect rect{5, 3, 17, 12};
    part.rects[0] = rect;
    // (the level's CLUT is the other memory's)
    device.DecodeLevels(texture, part);
    std::vector<u32> got;
    CHECK(device.ReadTexture(texture, 0, got));
    bool same = true;
    for (u32 y = 0; y < 64 && same; y++)
    {
        for (u32 x = 0; x < 128; x++)
        {
            const bool inside = static_cast<s32>(x) >= rect.left && static_cast<s32>(x) <= rect.right && static_cast<s32>(y) >= rect.top &&
                                static_cast<s32>(y) <= rect.bottom;
            const u32 expected = inside ? Gs::BackendTexel(*other, job.levels[0], x, y, tex0) : Gs::BackendTexel(*gs, job.levels[0], x, y, tex0);
            if (got[static_cast<size_t>(y) * 128 + x] != expected)
            {
                std::fprintf(stderr, "FAIL: %s part decode: texel %u,%u is %08x, expected %08x\n", format.name, x, y,
                             got[static_cast<size_t>(y) * 128 + x], expected);
                VkTest::g_failures++;
                same = false;
                break;
            }
        }
    }
    device.FreeTexture(texture);
}

// The CPU's mipmap: each texel the 2 x 2 above it averaged per channel, rounded to nearest, an odd side's last texel repeated
std::vector<u32> CpuDown(const std::vector<u32>& above, u32 width, u32 height, u32* outWidth, u32* outHeight)
{
    const u32 w = std::max(width >> 1, 1u);
    const u32 h = std::max(height >> 1, 1u);
    std::vector<u32> below(static_cast<size_t>(w) * h);
    for (u32 y = 0; y < h; y++)
    {
        for (u32 x = 0; x < w; x++)
        {
            u32 sum[4] = {2, 2, 2, 2};
            for (u32 dy = 0; dy < 2; dy++)
            {
                for (u32 dx = 0; dx < 2; dx++)
                {
                    const u32 t = above[static_cast<size_t>(std::min(y * 2 + dy, height - 1)) * width + std::min(x * 2 + dx, width - 1)];
                    for (u32 c = 0; c < 4; c++)
                    {
                        sum[c] += (t >> (8 * c)) & 255u;
                    }
                }
            }
            below[static_cast<size_t>(y) * w + x] = (sum[0] >> 2) | (sum[1] >> 2) << 8 | (sum[2] >> 2) << 16 | (sum[3] >> 2) << 24;
        }
    }
    *outWidth = w;
    *outHeight = h;
    return below;
}

u32 ChainOf(u32 width, u32 height)
{
    u32 levels = 1;
    while (std::max(width, height) >> levels != 0)
    {
        levels++;
    }
    return levels;
}

// A texture's whole chain compared with the CPU's mipmaps of the level above it
void CheckChain(VulkanDevice& device, TextureId texture, u32 width, u32 height, const char* what)
{
    std::vector<u32> above;
    CHECK(device.ReadTexture(texture, 0, above));
    u32 w = width;
    u32 h = height;
    for (u32 level = 1; level < ChainOf(width, height); level++)
    {
        u32 nw = 0;
        u32 nh = 0;
        const std::vector<u32> expected = CpuDown(above, w, h, &nw, &nh);
        std::vector<u32> got;
        CHECK(device.ReadTexture(texture, level, got));
        char name[128];
        std::snprintf(name, sizeof(name), "%s mipmap level %u", what, level);
        CHECK(got.size() == expected.size());
        if (got.size() == expected.size())
        {
            VkTest::SameWords(name, got.data(), expected.data(), got.size(), nw);
        }
        above = got;
        w = nw;
        h = nh;
    }
}

void TestUploadAndMipmaps(VulkanDevice& device, Random& random)
{
    // Sizes with odd sides and a side of 1 among them
    const u32 sizes[][2] = {{64, 64}, {37, 21}, {1, 9}, {16, 1}, {5, 5}, {100, 3}};
    for (const auto& size : sizes)
    {
        const u32 width = size[0];
        const u32 height = size[1];
        std::vector<u32> pixels(static_cast<size_t>(width) * height);
        for (u32& pixel : pixels)
        {
            pixel = random.Next();
        }
        const TextureId image = device.MakeImage(width, height, pixels.data());
        CHECK(image != 0);
        std::vector<u32> got;
        CHECK(device.ReadTexture(image, 0, got));
        VkTest::SameWords("an image read back", got.data(), pixels.data(), pixels.size(), width);
        char what[64];
        std::snprintf(what, sizeof(what), "a %ux%u image", width, height);
        CheckChain(device, image, width, height, what);
        device.FreeTexture(image);
    }

    // A texture made empty and written in parts, with a stride bigger than the part's width
    const u32 widths[1] = {50};
    const u32 heights[1] = {40};
    const TextureId texture = device.MakeTexture(widths, heights, 1);
    CHECK(texture != 0);
    std::vector<u32> whole(50 * 40);
    for (u32& pixel : whole)
    {
        pixel = random.Next();
    }
    device.UploadTexture(texture, 0, Rect{0, 0, 49, 39}, whole.data(), 50);
    std::vector<u32> piece(20 * 10);
    for (u32& pixel : piece)
    {
        pixel = random.Next();
    }
    // The part is rows 20 wide at the start of rows 32 apart
    std::vector<u32> wide(32 * 10);
    for (u32 y = 0; y < 10; y++)
    {
        for (u32 x = 0; x < 32; x++)
        {
            wide[y * 32 + x] = x < 20 ? piece[y * 20 + x] : 0xDEADBEEFu;
        }
    }
    device.UploadTexture(texture, 0, Rect{7, 11, 26, 20}, wide.data(), 32);
    for (u32 y = 0; y < 10; y++)
    {
        for (u32 x = 0; x < 20; x++)
        {
            whole[(11 + y) * 50 + 7 + x] = piece[y * 20 + x];
        }
    }
    std::vector<u32> got;
    CHECK(device.ReadTexture(texture, 0, got));
    VkTest::SameWords("a texture written in two uploads", got.data(), whole.data(), whole.size(), 50);

    // Things the device refuses: no texel to write outside the level, no level it doesn't have, no size of 0
    device.UploadTexture(texture, 0, Rect{40, 30, 60, 39}, whole.data(), 50);
    device.UploadTexture(texture, 5, Rect{0, 0, 1, 1}, whole.data(), 50);
    CHECK(device.ReadTexture(texture, 0, got));
    VkTest::SameWords("a texture after refused uploads", got.data(), whole.data(), whole.size(), 50);
    const u32 none[1] = {0};
    CHECK(device.MakeTexture(none, heights, 1) == 0);
    CHECK(device.MakeImage(0, 4, whole.data()) == 0);
    device.FreeTexture(texture);
}

// Catmull-Rom's cubic on the CPU: four weights for a fraction
void Weights(float t, float w[4])
{
    const float t2 = t * t;
    const float t3 = t2 * t;
    w[0] = -0.5f * t3 + t2 - 0.5f * t;
    w[1] = 1.5f * t3 - 2.5f * t2 + 1.0f;
    w[2] = -1.5f * t3 + 2.0f * t2 + 0.5f * t;
    w[3] = 0.5f * t3 - 0.5f * t2;
}

void TestUpscale(VulkanDevice& device, Random& random)
{
    for (const u32 scale : {2u, 3u})
    {
        const u32 width = 9;
        const u32 height = 6;
        std::vector<u32> pixels(width * height);
        for (u32& pixel : pixels)
        {
            pixel = random.Next();
        }
        const TextureId source = device.MakeImage(width, height, pixels.data());
        CHECK(source != 0);
        const TextureId big = device.MakeUpscaled(source, width, height, scale);
        CHECK(big != 0);
        std::vector<u32> got;
        CHECK(device.ReadTexture(big, 0, got));
        const u32 outWidth = width * scale;
        const u32 outHeight = height * scale;
        CHECK(got.size() == static_cast<size_t>(outWidth) * outHeight);
        u32 worst = 0;
        u32 wrong = 0;
        for (u32 y = 0; y < outHeight && got.size() == static_cast<size_t>(outWidth) * outHeight; y++)
        {
            for (u32 x = 0; x < outWidth; x++)
            {
                const float px = (static_cast<float>(x) + 0.5f) / static_cast<float>(scale) - 0.5f;
                const float py = (static_cast<float>(y) + 0.5f) / static_cast<float>(scale) - 0.5f;
                const float fx = std::floor(px);
                const float fy = std::floor(py);
                float wx[4];
                float wy[4];
                Weights(px - fx, wx);
                Weights(py - fy, wy);
                for (u32 c = 0; c < 4; c++)
                {
                    float sum = 0;
                    for (int j = 0; j < 4; j++)
                    {
                        for (int i = 0; i < 4; i++)
                        {
                            const int sx = std::clamp(static_cast<int>(fx) - 1 + i, 0, static_cast<int>(width) - 1);
                            const int sy = std::clamp(static_cast<int>(fy) - 1 + j, 0, static_cast<int>(height) - 1);
                            sum += static_cast<float>((pixels[static_cast<size_t>(sy) * width + sx] >> (8 * c)) & 255u) * wx[i] * wy[j];
                        }
                    }
                    const u32 expected = static_cast<u32>(std::clamp(std::lround(sum), 0l, 255l));
                    const u32 have = (got[static_cast<size_t>(y) * outWidth + x] >> (8 * c)) & 255u;
                    const u32 difference = have > expected ? have - expected : expected - have;
                    worst = std::max(worst, difference);
                    wrong += difference > 1 ? 1 : 0;
                }
            }
        }
        std::printf("upscale x%u: the biggest difference from the CPU's cubic is %u\n", scale, worst);
        CHECK(wrong == 0);
        CheckChain(device, big, outWidth, outHeight, "an upscaled texture");
        device.FreeTexture(big);
        device.FreeTexture(source);
    }
}
}

int main()
{
    VkTest::Context context;
    if (const int rc = context.Start())
    {
        return rc;
    }
    VulkanDevice& device = *context.device;
    device.InitMemory(MakeLayoutTables());

    Random random(20260102);
    TestUploadAndMipmaps(device, random);
    TestUpscale(device, random);

    for (const Format& format : Formats)
    {
        if (!format.indexed)
        {
            DecodeCase(device, format, 0, 0, random);
            continue;
        }
        // Every kind of CLUT entry, loaded as CSM1 (its 16 by 16 square), and as CSM2 (a line)
        for (const u32 cpsm : ClutFormats)
        {
            DecodeCase(device, format, cpsm, 0, random);
        }
        DecodeCase(device, format, Gs::PSMCT32, 1, random);
        DecodeCase(device, format, Gs::PSMCT16, 1, random);
    }
    return context.End("vulkan_texture_test");
}
