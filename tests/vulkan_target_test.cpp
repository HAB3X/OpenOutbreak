// The Vulkan device's targets, copies, command buffer ring and memory (ps2-native-runtime/docs/vulkan.md, step V2 part a), on
// whatever Vulkan the machine has (lavapipe in the Linux VM) with the validation layer and synchronisation validation on: any
// message from them fails the test. Exit 77 (ctest's skip) when the machine has no usable Vulkan.
//
//   PS2_VULKAN_VALIDATION=1 vulkan_target_test
#include "vulkan_test_support.h"

namespace
{
using namespace NativeGraphics;
using VkTest::Random;

Target MakeTargetRecord(u32 width, u32 height, u32 scale, bool depth)
{
    Target target;
    target.width = width;
    target.height = height;
    target.scale = scale;
    target.depth = depth;
    target.cls = depth ? ClassDepth32 : ClassColour32;
    target.psm = depth ? Gs::PSMZ32 : Gs::PSMCT32;
    return target;
}

// A colour as the 0 to 1 floats of a clear and as the bytes the target then holds (R in the lowest byte)
struct Colour
{
    f32 rgba[4];
    u32 bytes;
};

Colour ColourOf(u32 r, u32 g, u32 b, u32 a)
{
    return {{r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f}, r | g << 8 | b << 16 | a << 24};
}

bool PixelIs(VulkanDevice& device, Target& target, u32 x, u32 y, u32 expected)
{
    u32 got = 0;
    if (!device.ReadTargetPixel(target, x, y, &got) || got != expected)
    {
        std::fprintf(stderr, "FAIL: pixel %u,%u is %08x, expected %08x\n", x, y, got, expected);
        VkTest::g_failures++;
        return false;
    }
    return true;
}

void TestTargets(VulkanDevice& device)
{
    // Colour at the scale 1 and 2, depth at both: their size at the scale, and a fresh depth target reads (its value isn't
    // promised before something writes it)
    for (const u32 scale : {1u, 2u, 4u})
    {
        Target colour = MakeTargetRecord(48, 32, scale, false);
        Target depth = MakeTargetRecord(48, 32, scale, true);
        CHECK(device.MakeTarget(colour) && colour.texture != 0);
        CHECK(device.MakeTarget(depth) && depth.texture != 0);
        const Colour c = ColourOf(10 * scale, 200, 30, 255);
        CHECK(device.ClearColour(colour, c.rgba));
        CHECK(PixelIs(device, colour, 47, 31, c.bytes));
        std::vector<u32> picture;
        device.ReadTargetScaled(colour, picture);
        CHECK(picture.size() == static_cast<size_t>(48 * scale) * (32 * scale));
        std::vector<u32> expected(picture.size(), c.bytes);
        VkTest::SameWords("colour target read whole", picture.data(), expected.data(), picture.size(), 48 * scale);
        u32 value = 0;
        CHECK(device.ReadTargetPixel(depth, 47, 31, &value));
        device.ReadTargetScaled(depth, picture);
        CHECK(picture.size() == static_cast<size_t>(48 * scale) * (32 * scale));
        // A pixel past the target isn't there to read
        CHECK(!device.ReadTargetPixel(colour, 48, 0, &value));
        // A depth target can't be cleared as a colour one
        CHECK(!device.ClearColour(depth, c.rgba));
        device.FreeTarget(colour);
        device.FreeTarget(depth);
        CHECK(colour.texture == 0 && depth.texture == 0);
    }

    // Sizes: none at all, and past what the device can hold (Pending and Resolve have nothing to do)
    Target none = MakeTargetRecord(0, 32, 1, false);
    CHECK(!device.MakeTarget(none) && none.texture == 0);
    Target huge = MakeTargetRecord(device.MaxTargetSize() / 2 + 1, 8, 2, false);
    CHECK(!device.MakeTarget(huge) && huge.texture == 0);
    Target pending = MakeTargetRecord(8, 8, 1, false);
    CHECK(!device.Pending(pending));
    device.Resolve(pending);
    device.ClearDepth(pending);
}

void TestCopies(VulkanDevice& device)
{
    Target colour = MakeTargetRecord(64, 32, 2, false);
    Target other = MakeTargetRecord(16, 16, 1, false);
    Target depth = MakeTargetRecord(64, 32, 2, true);
    CHECK(device.MakeTarget(colour) && device.MakeTarget(other) && device.MakeTarget(depth));

    const Colour a = ColourOf(1, 2, 3, 4);
    const Colour b = ColourOf(250, 100, 50, 25);
    CHECK(device.ClearColour(colour, a.rgba));
    const TextureId first = device.CopyTarget(colour);
    CHECK(first != 0);
    // The copy is the target as it was: clearing the target after doesn't change it
    CHECK(device.ClearColour(colour, b.rgba));
    std::vector<u32> pixels;
    CHECK(device.ReadTexture(first, 0, pixels) && pixels.size() == 128 * 64);
    std::vector<u32> expected(pixels.size(), a.bytes);
    VkTest::SameWords("copy of a target as it was", pixels.data(), expected.data(), pixels.size(), 128);

    // The next copy of a target that size is the same texture, written again
    const TextureId second = device.CopyTarget(colour);
    CHECK(second == first);
    CHECK(device.ReadTexture(second, 0, pixels));
    expected.assign(pixels.size(), b.bytes);
    VkTest::SameWords("second copy over the first", pixels.data(), expected.data(), pixels.size(), 128);

    // Another size, and a depth target of the first's size, have copies of their own
    const Colour c = ColourOf(9, 8, 7, 6);
    CHECK(device.ClearColour(other, c.rgba));
    const TextureId third = device.CopyTarget(other);
    const TextureId fourth = device.CopyTarget(depth);
    CHECK(third != 0 && third != first && fourth != 0 && fourth != first && fourth != third);
    CHECK(device.ReadTexture(third, 0, pixels) && pixels.size() == 16 * 16 && pixels[0] == c.bytes && pixels[255] == c.bytes);
    CHECK(device.ReadTexture(fourth, 0, pixels) && pixels.size() == 128 * 64);

    // Copies let go of: gone, and the next copy makes one again
    const u32 images = device.ImageCount();
    device.DropCopies();
    CHECK(device.ImageCount() == images - 3);
    CHECK(!device.ReadTexture(first, 0, pixels));
    const TextureId again = device.CopyTarget(colour);
    CHECK(again != 0 && device.ReadTexture(again, 0, pixels) && pixels[100] == b.bytes);
    device.DropCopies();

    // Not a target of the device's
    Target nothing = MakeTargetRecord(8, 8, 1, false);
    CHECK(device.CopyTarget(nothing) == 0);

    device.FreeTarget(colour);
    device.FreeTarget(other);
    device.FreeTarget(depth);
    device.Finish();
}

// A lot recorded without waiting: the buffers fill and are sent, the ring comes round, and every target holds its last colour
void TestRing(VulkanDevice& device)
{
    constexpr u32 TargetCount = 8;
    Target targets[TargetCount];
    for (u32 i = 0; i < TargetCount; i++)
    {
        targets[i] = MakeTargetRecord(32, 16, 1, false);
        CHECK(device.MakeTarget(targets[i]));
    }

    Random random(777);
    u32 last[TargetCount] = {};
    device.Finish();
    const u32 submitsBefore = device.Submits();
    for (u32 round = 0; round < 400; round++)
    {
        const u32 which = random.Below(TargetCount);
        const Colour c = ColourOf(random.Below(256), random.Below(256), random.Below(256), random.Below(256));
        CHECK(device.ClearColour(targets[which], c.rgba));
        last[which] = c.bytes;
        // Never more command buffers going than the ring has
        if (device.InFlight() > VulkanDevice::RingSize)
        {
            CHECK(device.InFlight() <= VulkanDevice::RingSize);
            break;
        }
    }
    // 400 clears each a barrier and a clear: the buffers were sent as they filled, with no wait between
    CHECK(device.Submits() - submitsBefore >= 3);
    for (u32 i = 0; i < TargetCount; i++)
    {
        if (last[i] != 0)
        {
            PixelIs(device, targets[i], 31, 15, last[i]);
        }
    }

    // Sending by hand, round the ring many times over: each send waits for its slot's fence only when the ring has come round
    for (u32 round = 0; round < 40; round++)
    {
        const Colour c = ColourOf(round, round * 2, round * 3, 255);
        CHECK(device.ClearColour(targets[round % TargetCount], c.rgba));
        last[round % TargetCount] = c.bytes;
        CHECK(device.Flush());
        CHECK(device.InFlight() <= VulkanDevice::RingSize);
    }
    for (u32 i = 0; i < TargetCount; i++)
    {
        PixelIs(device, targets[i], 0, 0, last[i]);
    }

    // Finish waits for everything: nothing is in flight after it, and nothing waits to be destroyed
    for (u32 i = 0; i < TargetCount; i++)
    {
        device.FreeTarget(targets[i]);
    }
    device.Finish();
    CHECK(device.InFlight() == 0);
    CHECK(device.PendingDestroys() == 0);
}

// Things let go of are destroyed when the GPU has finished with the commands that could use them, not before
void TestDeferredFree(VulkanDevice& device)
{
    device.Finish();
    const u32 images = device.ImageCount();
    for (u32 round = 0; round < 30; round++)
    {
        Target target = MakeTargetRecord(64, 64, 1, false);
        CHECK(device.MakeTarget(target));
        const Colour c = ColourOf(round, 0, 0, 255);
        CHECK(device.ClearColour(target, c.rgba));
        // Recorded but not sent: the destroy waits for the commands, which haven't gone yet
        device.FreeTarget(target);
        CHECK(device.PendingDestroys() >= 1);
        // Sent and in flight (the fence not looked at): the destroy still waits
        CHECK(device.Flush());
        CHECK(device.PendingDestroys() >= 1);
        CHECK(device.ImageCount() == images);
    }
    device.Finish();
    CHECK(device.PendingDestroys() == 0);
    CHECK(device.InFlight() == 0);

    // A target in flight in one buffer and read in the next
    Target target = MakeTargetRecord(16, 16, 1, false);
    CHECK(device.MakeTarget(target));
    const Colour c = ColourOf(11, 22, 33, 44);
    CHECK(device.ClearColour(target, c.rgba));
    CHECK(device.Flush());
    CHECK(PixelIs(device, target, 5, 5, c.bytes));
    device.FreeTarget(target);
    device.Finish();
}

// Hundreds of textures from a few memory objects, and everything coming back
void TestMemory(VulkanDevice& device)
{
    // 300 textures of 256 x 256 with three levels (260 KB each, 78 MB together) alive at once, level 0 written: the device
    // asks the driver for a handful of memory objects, not 300. Run twice: the first run makes the staging buffers and the
    // readback buffer that stay, the second must leave the pieces of memory held exactly as it found them
    std::vector<u32> texels(256 * 256);
    for (size_t i = 0; i < texels.size(); i++)
    {
        texels[i] = static_cast<u32>(i * 2654435761u);
    }
    u32 asked[2] = {};
    u32 piecesBefore[2] = {};
    u32 piecesAfter[2] = {};
    for (u32 pass = 0; pass < 2; pass++)
    {
        device.Finish();
        piecesBefore[pass] = device.MemoryPieces();
        const u32 allocations = device.MemoryAllocations();
        std::vector<TextureId> textures;
        for (u32 i = 0; i < 300; i++)
        {
            const u32 widths[3] = {256, 128, 64};
            const u32 heights[3] = {256, 128, 64};
            const TextureId texture = device.MakeTexture(widths, heights, 3);
            CHECK(texture != 0);
            textures.push_back(texture);
            texels[0] = i;
            device.UploadTexture(texture, 0, Rect{0, 0, 255, 255}, texels.data(), 256);
        }
        asked[pass] = device.MemoryAllocations() - allocations;
        CHECK(device.MemoryPieces() >= piecesBefore[pass] + 300);
        std::vector<u32> back;
        for (const u32 which : {0u, 150u, 299u})
        {
            texels[0] = which;
            CHECK(device.ReadTexture(textures[which], 0, back) && back == texels);
        }
        for (const TextureId texture : textures)
        {
            device.FreeTexture(texture);
        }
        device.Finish();
        piecesAfter[pass] = device.MemoryPieces();
        CHECK(device.PendingDestroys() == 0);
    }
    std::printf("300 textures of 260 KB: %u memory objects asked for in the first run, %u in the second\n", asked[0], asked[1]);
    CHECK(asked[0] <= 8 && asked[1] <= 8);
    CHECK(piecesAfter[1] == piecesBefore[1]);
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
    TestTargets(device);
    TestCopies(device);
    TestRing(device);
    TestDeferredFree(device);
    TestMemory(device);
    return context.End("vulkan_target_test");
}
