// The Vulkan device's first step (ps2-native-runtime/docs/vulkan.md): start, make colour targets, clear one, read pixels back,
// let go, with the validation layer and synchronisation validation on and nothing said by them. (The targets' own tests are
// vulkan_target_test's; this one keeps the start-up, the first reads and what isn't built yet.) Exit 77 (ctest's skip) when the
// machine has no usable Vulkan; any other failure is a failure.
//
//   PS2_VULKAN_VALIDATION=1 vulkan_device_test [--sdl-video] [--refusal TEXT] [--unavailable TEXT]
//
// --sdl-video starts SDL's video first (SDL_VIDEODRIVER chooses the driver), so the device loads Vulkan through SDL.
// --refusal TEXT is for a run whose environment leaves the GPU with no blending path (PS2_VULKAN_HIDE, or a forced path the GPU
// has not: ctest sets them): the renderer's device must refuse to start and say why (TEXT is in the reason), the game must be left
// to draw with OpenGL, and the device the other tests use still starts and refuses what it is given to draw
#include "hw/vulkandevice.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace
{
int g_failures = 0;

#define CHECK(condition)                                                                      \
    do                                                                                        \
    {                                                                                         \
        if (!(condition))                                                                     \
        {                                                                                     \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);         \
            g_failures++;                                                                     \
        }                                                                                     \
    } while (0)

#define CHECK_PIXEL(target, x, y, expected)                                                                          \
    do                                                                                                               \
    {                                                                                                                \
        u32 got = 0;                                                                                                 \
        const bool read = device.ReadTargetPixel(target, x, y, &got);                                                \
        CHECK(read);                                                                                                 \
        if (read && got != (expected))                                                                               \
        {                                                                                                            \
            std::fprintf(stderr, "FAIL %s:%d: pixel %d,%d is %08x, expected %08x\n", __FILE__, __LINE__, x, y, got, \
                         static_cast<u32>(expected));                                                                \
            g_failures++;                                                                                            \
        }                                                                                                            \
    } while (0)

NativeGraphics::Target ColourTarget(u32 width, u32 height, u32 scale)
{
    NativeGraphics::Target target;
    target.width = width;
    target.height = height;
    target.scale = scale;
    target.cls = NativeGraphics::ClassColour32;
    target.psm = Gs::PSMCT32;
    return target;
}
}

int main(int argc, char** argv)
{
    using namespace NativeGraphics;

    if (argc > 1 && std::strcmp(argv[1], "--sdl-video") == 0 && !SDL_Init(SDL_INIT_VIDEO))
    {
        std::fprintf(stderr, "SKIP: SDL's video didn't start: %s\n", SDL_GetError());
        return 77;
    }
    const char* validation = std::getenv("PS2_VULKAN_VALIDATION");
    if (validation == nullptr || std::strcmp(validation, "1") != 0)
    {
        std::fprintf(stderr, "FAIL: PS2_VULKAN_VALIDATION=1 isn't set: the test proves nothing without the validation layer\n");
        return 1;
    }

    // --unavailable TEXT: the environment leaves no Vulkan to start (no loader, no driver: ctest sets it): the device and the renderer's
    // device don't start and don't crash, and say why (TEXT is in the reason), the probe says the same, and the game draws with OpenGL
    if (argc > 2 && std::strcmp(argv[1], "--unavailable") == 0)
    {
        const std::string expected = argv[2];
        HardwareStats stats{};
        VulkanDevice device(stats);
        CHECK(!device.Init());
        if (device.SkipReason().find("no Vulkan loader") != std::string::npos && expected.find("loader") == std::string::npos)
        {
            // (a machine with no loader at all can't show what a loader with no driver does)
            std::fprintf(stderr, "SKIP: %s\n", device.SkipReason().c_str());
            return 77;
        }
        CHECK(device.SkipReason().find(expected) != std::string::npos);
        Gs::Gs gs;
        std::unique_ptr<GpuDevice> made = MakeVulkanDevice(stats, gs);
        CHECK(made == nullptr || !made->Init());
        std::string summary;
        CHECK(!VulkanProbe(&summary));
        std::printf("unavailable: %s\n", summary.c_str());
        CHECK(summary.find(expected) != std::string::npos);
        if (g_failures != 0)
        {
            std::fprintf(stderr, "vulkan_device_test --unavailable: %d failed\n", g_failures);
            return 1;
        }
        std::printf("vulkan_device_test --unavailable: passed (nothing to start, the game would draw with OpenGL)\n");
        return 0;
    }

    if (argc > 2 && std::strcmp(argv[1], "--refusal") == 0)
    {
        const std::string expected = argv[2];
        HardwareStats stats{};
        // The device the tests use first: it starts whatever the GPU's paths are (a machine with no Vulkan at all skips)
        VulkanDevice device(stats);
        if (!device.Init())
        {
            std::fprintf(stderr, "%s: %s\n", device.SkipReason().empty() ? "FAIL" : "SKIP", device.SkipReason().c_str());
            return device.SkipReason().empty() ? 1 : 77;
        }
        // The renderer's device: it must not start, and the reason is in the log and in SkipReason
        Gs::Gs gs;
        std::unique_ptr<GpuDevice> made = MakeVulkanDevice(stats, gs);
        CHECK(made != nullptr);
        CHECK(made == nullptr || !made->Init());
        std::string summary;
        CHECK(!VulkanProbe(&summary));
        std::printf("refused: %s\n", summary.c_str());
        CHECK(summary.find(expected) != std::string::npos);
        // Asked again, it says the same and still does not crash (the game asks once for the renderer and once for the probe)
        CHECK(made == nullptr || !made->Init());
        made.reset();

        // The device the tests use started all the same, has no path, and refuses a draw (said, counted)
        CHECK(device.Blending() == BlendPath::None);
        CHECK(!device.ReadsDestination());
        CHECK(!device.SplitsAtOverlap());
        const u32 refusedBefore = device.RefusedCalls();
        device.DrawBatch(BatchKey{}, {}, {});
        CHECK(device.RefusedCalls() == refusedBefore + 1);
        Target target = ColourTarget(16, 16, 1);
        CHECK(device.MakeTarget(target));
        device.FreeTarget(target);
        device.Finish();
        CHECK(VulkanDevice::ValidationMessages() == 0);
        if (g_failures != 0)
        {
            std::fprintf(stderr, "vulkan_device_test --refusal: %d failed\n", g_failures);
            return 1;
        }
        std::printf("vulkan_device_test --refusal: passed (the renderer's device refuses, the game would draw with OpenGL)\n");
        return 0;
    }
    {
        HardwareStats stats{};
        VulkanDevice device(stats);
        if (!device.Init())
        {
            if (!device.SkipReason().empty())
            {
                std::fprintf(stderr, "SKIP: %s\n", device.SkipReason().c_str());
                return 77;
            }
            std::fprintf(stderr, "FAIL: the Vulkan device didn't start\n");
            return 1;
        }
        std::printf("device: %s, blending by %s\n", device.DeviceName().c_str(), VulkanDevice::BlendPathName(device.Blending()));

        // The device reads the destination exactly when the GPU has a blending path
        CHECK(device.ReadsDestination() == (device.Blending() != BlendPath::None));
        CHECK(device.MaxTargetSize() >= 4096);

        // A colour target, cleared, read; cleared again (the read's layout to the clear's) and read again
        Target target = ColourTarget(64, 32, 1);
        CHECK(device.MakeTarget(target));
        CHECK(target.texture != 0);
        const f32 first[4] = {51.0f / 255.0f, 102.0f / 255.0f, 204.0f / 255.0f, 1.0f};
        CHECK(device.ClearColour(target, first));
        CHECK_PIXEL(target, 0, 0, 0xFFCC6633u);
        CHECK_PIXEL(target, 63, 31, 0xFFCC6633u);
        CHECK_PIXEL(target, 17, 9, 0xFFCC6633u);
        const f32 second[4] = {1.0f, 0.0f, 51.0f / 255.0f, 0.0f};
        CHECK(device.ClearColour(target, second));
        CHECK_PIXEL(target, 0, 0, 0x003300FFu);
        CHECK_PIXEL(target, 40, 20, 0x003300FFu);

        // A target at the scale 2: the PS2's pixels are 2x2 here, and the whole picture reads back
        Target scaled = ColourTarget(16, 8, 2);
        CHECK(device.MakeTarget(scaled));
        CHECK(device.ClearColour(scaled, first));
        CHECK_PIXEL(scaled, 15, 7, 0xFFCC6633u);
        std::vector<u32> picture;
        device.ReadTargetScaled(scaled, picture);
        CHECK(picture.size() == 32 * 16);
        bool same = !picture.empty();
        for (u32 pixel : picture)
        {
            same = same && pixel == 0xFFCC6633u;
        }
        CHECK(same);
        // The first target is as it was left
        CHECK_PIXEL(target, 5, 5, 0x003300FFu);

        // What can't be made: a size the device can't do
        Target huge = ColourTarget(device.MaxTargetSize() + 1, 8, 1);
        CHECK(!device.MakeTarget(huge));
        CHECK(huge.texture == 0);

        // A depth target (step V2) is made, and holds the GS's value itself: a new one's pixels can be read
        Target depth = ColourTarget(16, 16, 1);
        depth.depth = true;
        depth.cls = ClassDepth32;
        depth.psm = Gs::PSMZ32;
        CHECK(device.MakeTarget(depth));
        CHECK(depth.texture != 0);
        u32 zero = 0;
        CHECK(device.ReadTargetPixel(depth, 3, 4, &zero));
        device.FreeTarget(depth);

        // What the draw is given that it can't use is refused, said and counted (it neither crashes nor pretends), the window's
        // copy of a picture it doesn't have too
        const u32 refusedBefore = device.RefusedCalls();
        device.DrawBatch(BatchKey{}, {}, {});
        CHECK(device.MergeCircuits(nullptr, 8, 8, 0.0f, false, 0) == 0);
        std::vector<u32> nothing = {1, 2, 3};
        device.ReadPicture(Picture{}, nothing);
        CHECK(nothing.empty());
        CHECK(device.RefusedCalls() == refusedBefore + 3);
        ShownTexture noShown = {};
        CHECK(!device.CopyPicture(Picture{}, 0, nullptr, &noShown));
        CHECK(device.RefusedCalls() == refusedBefore + 4);

        // A target let go of is gone: its read fails, and does not crash
        device.FreeTarget(scaled);
        CHECK(scaled.texture == 0);
        u32 value = 0;
        CHECK(!device.ReadTargetPixel(scaled, 0, 0, &value));
        CHECK(device.BarriersRecorded() > 0);

        device.FreeTarget(target);
        device.Finish();
    }

    // The factory the hardware renderer calls makes the same device
    {
        HardwareStats stats{};
        Gs::Gs gs;
        std::unique_ptr<GpuDevice> made = MakeVulkanDevice(stats, gs);
        CHECK(made != nullptr);
        // The factory's device is the renderer's: it starts only where it can draw (a GPU with no blending path is refused, and says
        // why)
        const bool starts = made != nullptr && made->Init();
        CHECK(starts == VulkanProbe(nullptr));
        CHECK(!starts || made->ReadsDestination());
    }

    // The probe the game's start-up uses says what would draw
    {
        std::string summary;
        CHECK(VulkanProbe(&summary));
        CHECK(summary.find("blending by") != std::string::npos);
        std::printf("probe: %s\n", summary.c_str());
    }

    // The device is gone: whatever the layer found while it was let go of is counted too
    CHECK(VulkanDevice::ValidationMessages() == 0);

    if (g_failures != 0)
    {
        std::fprintf(stderr, "vulkan_device_test: %d failed\n", g_failures);
        return 1;
    }
    std::printf("vulkan_device_test: passed, validation clean\n");
    return 0;
}
