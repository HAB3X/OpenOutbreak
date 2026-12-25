// The Vulkan barrier tracker's decisions (ps2-native-runtime/hw/hw/vulkanbarriers.h) against a recorder that keeps what it is
// given: no GPU needed. The first use of an image waits for nothing; a read after a write waits for it; a second read inside
// what the first made visible waits for nothing; a write after reads waits for them.
#include "hw/vulkanbarriers.h"

#include <cstdio>
#include <vector>

namespace
{
using namespace NativeGraphics::Vk;

struct Recorded
{
    bool isBuffer;
    VkImageMemoryBarrier2 image;
    VkBufferMemoryBarrier2 buffer;
};
std::vector<Recorded> g_recorded;

void VKAPI_CALL Record(VkCommandBuffer, const VkDependencyInfo* dependency)
{
    Recorded entry{};
    if (dependency->imageMemoryBarrierCount == 1)
    {
        entry.image = dependency->pImageMemoryBarriers[0];
    }
    else if (dependency->bufferMemoryBarrierCount == 1)
    {
        entry.isBuffer = true;
        entry.buffer = dependency->pBufferMemoryBarriers[0];
    }
    g_recorded.push_back(entry);
}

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

constexpr ImageUse Clear{VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT};
constexpr ImageUse Copy{VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT};
constexpr ImageUse Blit{VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT};
}

int main()
{
    BarrierTracker tracker(Record);
    const VkCommandBuffer commands = VK_NULL_HANDLE;
    const VkImage image = reinterpret_cast<VkImage>(static_cast<uintptr_t>(0x10));

    CHECK(!tracker.Use(commands, image, Clear));
    CHECK(g_recorded.empty());

    tracker.Add(image, VK_IMAGE_ASPECT_COLOR_BIT);

    // First use: out of UNDEFINED, nothing to wait for
    CHECK(tracker.Use(commands, image, Clear));
    CHECK(g_recorded.size() == 1);
    CHECK(g_recorded[0].image.oldLayout == VK_IMAGE_LAYOUT_UNDEFINED);
    CHECK(g_recorded[0].image.newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    CHECK(g_recorded[0].image.srcStageMask == 0);
    CHECK(g_recorded[0].image.srcAccessMask == 0);
    CHECK(g_recorded[0].image.dstStageMask == VK_PIPELINE_STAGE_2_CLEAR_BIT);
    CHECK(g_recorded[0].image.dstAccessMask == VK_ACCESS_2_TRANSFER_WRITE_BIT);
    CHECK(g_recorded[0].image.image == image);

    // A write to the same layout again: waits for the write before it
    CHECK(tracker.Use(commands, image, Clear));
    CHECK(g_recorded.size() == 2);
    CHECK(g_recorded[1].image.oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    CHECK(g_recorded[1].image.srcStageMask == VK_PIPELINE_STAGE_2_CLEAR_BIT);
    CHECK(g_recorded[1].image.srcAccessMask == VK_ACCESS_2_TRANSFER_WRITE_BIT);

    // A read after the write: the write's stage and access, the layout changed
    CHECK(tracker.Use(commands, image, Copy));
    CHECK(g_recorded.size() == 3);
    CHECK(g_recorded[2].image.oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    CHECK(g_recorded[2].image.newLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    CHECK(g_recorded[2].image.srcStageMask == VK_PIPELINE_STAGE_2_CLEAR_BIT);
    CHECK(g_recorded[2].image.srcAccessMask == VK_ACCESS_2_TRANSFER_WRITE_BIT);
    CHECK(g_recorded[2].image.dstStageMask == VK_PIPELINE_STAGE_2_COPY_BIT);
    CHECK(g_recorded[2].image.dstAccessMask == VK_ACCESS_2_TRANSFER_READ_BIT);

    // The same read again: what it needs is already visible
    CHECK(tracker.Use(commands, image, Copy));
    CHECK(g_recorded.size() == 3);

    // A read in another stage of the same layout: a new barrier (the first only made the write visible to the copy)
    CHECK(tracker.Use(commands, image, Blit));
    CHECK(g_recorded.size() == 4);
    CHECK(g_recorded[3].image.oldLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    CHECK(g_recorded[3].image.newLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    CHECK(g_recorded[3].image.dstStageMask == VK_PIPELINE_STAGE_2_BLIT_BIT);

    // A write after the two reads: it waits for both stages (no memory to make available: they only read)
    CHECK(tracker.Use(commands, image, Clear));
    CHECK(g_recorded.size() == 5);
    CHECK(g_recorded[4].image.oldLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    CHECK((g_recorded[4].image.srcStageMask & VK_PIPELINE_STAGE_2_COPY_BIT) != 0);
    CHECK((g_recorded[4].image.srcStageMask & VK_PIPELINE_STAGE_2_BLIT_BIT) != 0);
    CHECK(g_recorded[4].image.srcAccessMask == 0);

    // The host's read of a buffer a copy wrote
    const VkBuffer buffer = reinterpret_cast<VkBuffer>(static_cast<uintptr_t>(0x20));
    tracker.BufferToHost(commands, buffer);
    CHECK(g_recorded.size() == 6);
    CHECK(g_recorded[5].isBuffer);
    CHECK(g_recorded[5].buffer.srcStageMask == VK_PIPELINE_STAGE_2_COPY_BIT);
    CHECK(g_recorded[5].buffer.srcAccessMask == VK_ACCESS_2_TRANSFER_WRITE_BIT);
    CHECK(g_recorded[5].buffer.dstStageMask == VK_PIPELINE_STAGE_2_HOST_BIT);
    CHECK(g_recorded[5].buffer.dstAccessMask == VK_ACCESS_2_HOST_READ_BIT);
    CHECK(tracker.Recorded() == 6);

    // Let go of: unknown again
    tracker.Forget(image);
    CHECK(!tracker.Use(commands, image, Copy));
    CHECK(g_recorded.size() == 6);

    CHECK(BarrierTracker::Writes(VK_ACCESS_2_TRANSFER_WRITE_BIT));
    CHECK(BarrierTracker::Writes(VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_TRANSFER_READ_BIT));
    CHECK(!BarrierTracker::Writes(VK_ACCESS_2_TRANSFER_READ_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT));
    CHECK(!BarrierTracker::Writes(0));

    if (g_failures != 0)
    {
        std::fprintf(stderr, "vulkan_barriers_test: %d failed\n", g_failures);
        return 1;
    }
    std::printf("vulkan_barriers_test: passed\n");
    return 0;
}
