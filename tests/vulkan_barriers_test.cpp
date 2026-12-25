// The Vulkan barrier tracker's decisions (ps2-native-runtime/hw/hw/vulkanbarriers.h) against a recorder that keeps what it is
// given: no GPU needed. The first use of an image waits for nothing; a read after a write waits for it; a second read inside
// what the first made visible waits for nothing; a write after reads waits for them. Buffers go the same way, with no layout.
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
// The commands recorded (a command may hold several barriers)
std::vector<u32> g_calls;

// Keeps every barrier of a command, in order (the checks above look at single-barrier commands, one entry each)
void RecordInto(std::vector<Recorded>& list, std::vector<u32>& calls, const VkDependencyInfo* dependency)
{
    for (u32 i = 0; i < dependency->imageMemoryBarrierCount; i++)
    {
        Recorded entry{};
        entry.image = dependency->pImageMemoryBarriers[i];
        list.push_back(entry);
    }
    for (u32 i = 0; i < dependency->bufferMemoryBarrierCount; i++)
    {
        Recorded entry{};
        entry.isBuffer = true;
        entry.buffer = dependency->pBufferMemoryBarriers[i];
        list.push_back(entry);
    }
    calls.push_back(dependency->imageMemoryBarrierCount + dependency->bufferMemoryBarrierCount);
}

void VKAPI_CALL Record(VkCommandBuffer, const VkDependencyInfo* dependency) { RecordInto(g_recorded, g_calls, dependency); }

// The second recorder: a tracker used with UseMany, compared with one used with Use alone
std::vector<Recorded> g_manyRecorded;
std::vector<u32> g_manyCalls;
void VKAPI_CALL RecordMany(VkCommandBuffer, const VkDependencyInfo* dependency) { RecordInto(g_manyRecorded, g_manyCalls, dependency); }

bool SameBarrier(const VkImageMemoryBarrier2& a, const VkImageMemoryBarrier2& b)
{
    return a.srcStageMask == b.srcStageMask && a.srcAccessMask == b.srcAccessMask && a.dstStageMask == b.dstStageMask &&
           a.dstAccessMask == b.dstAccessMask && a.oldLayout == b.oldLayout && a.newLayout == b.newLayout && a.image == b.image;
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
constexpr VkPipelineStageFlags2 Compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
constexpr VkAccessFlags2 StorageWrite = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
constexpr VkAccessFlags2 StorageRead = VK_ACCESS_2_SHADER_STORAGE_READ_BIT;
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

    // A buffer: unknown until added, and its first use (a write) waits for nothing, so records nothing
    const VkBuffer memory = reinterpret_cast<VkBuffer>(static_cast<uintptr_t>(0x30));
    CHECK(!tracker.UseBuffer(commands, memory, Compute, StorageWrite));
    tracker.AddBuffer(memory);
    CHECK(tracker.UseBuffer(commands, memory, Compute, StorageWrite));
    CHECK(g_recorded.size() == 6);
    // A write after a write: waits for it
    CHECK(tracker.UseBuffer(commands, memory, Compute, StorageRead | StorageWrite));
    CHECK(g_recorded.size() == 7);
    CHECK(g_recorded[6].isBuffer);
    CHECK(g_recorded[6].buffer.buffer == memory);
    CHECK(g_recorded[6].buffer.srcStageMask == Compute);
    CHECK(g_recorded[6].buffer.srcAccessMask == StorageWrite);
    CHECK(g_recorded[6].buffer.dstStageMask == Compute);
    CHECK(g_recorded[6].buffer.dstAccessMask == (StorageRead | StorageWrite));
    // A copy reading what the shader wrote: a barrier; the same read again: none; a read in another stage: one more
    CHECK(tracker.UseBuffer(commands, memory, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT));
    CHECK(g_recorded.size() == 8);
    CHECK(g_recorded[7].buffer.srcStageMask == Compute);
    CHECK(g_recorded[7].buffer.dstStageMask == VK_PIPELINE_STAGE_2_COPY_BIT);
    CHECK(tracker.UseBuffer(commands, memory, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT));
    CHECK(g_recorded.size() == 8);
    CHECK(tracker.UseBuffer(commands, memory, Compute, StorageRead));
    CHECK(g_recorded.size() == 9);
    // A write after those reads waits for both stages
    CHECK(tracker.UseBuffer(commands, memory, Compute, StorageWrite));
    CHECK(g_recorded.size() == 10);
    CHECK((g_recorded[9].buffer.srcStageMask & VK_PIPELINE_STAGE_2_COPY_BIT) != 0);
    CHECK((g_recorded[9].buffer.srcStageMask & Compute) != 0);
    // A fresh buffer whose first use is a read waits for nothing
    const VkBuffer fresh = reinterpret_cast<VkBuffer>(static_cast<uintptr_t>(0x40));
    tracker.AddBuffer(fresh);
    CHECK(tracker.UseBuffer(commands, fresh, Compute, StorageRead));
    CHECK(g_recorded.size() == 10);
    tracker.ForgetBuffer(memory);
    CHECK(!tracker.UseBuffer(commands, memory, Compute, StorageRead));
    CHECK(tracker.Recorded() == 10);

    // Let go of: unknown again
    tracker.Forget(image);
    CHECK(!tracker.Use(commands, image, Copy));
    CHECK(g_recorded.size() == 10);

    CHECK(BarrierTracker::Writes(VK_ACCESS_2_TRANSFER_WRITE_BIT));
    CHECK(BarrierTracker::Writes(VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_TRANSFER_READ_BIT));
    CHECK(!BarrierTracker::Writes(VK_ACCESS_2_TRANSFER_READ_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT));
    CHECK(!BarrierTracker::Writes(0));

    // UseMany: the same barriers as one Use for each image, recorded in one command
    {
        constexpr VkPipelineStageFlags2 Fragment = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        constexpr VkAccessFlags2 StorageBoth = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
        const ImageUse uses[] = {
            {VK_IMAGE_LAYOUT_GENERAL, Fragment, StorageBoth},
            {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, Fragment, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT},
            {VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT},
            {VK_IMAGE_LAYOUT_GENERAL, Compute, StorageRead},
        };
        VkImage images[3];
        for (u32 i = 0; i < 3; i++)
        {
            images[i] = reinterpret_cast<VkImage>(static_cast<uintptr_t>(0x100 + i * 8));
        }
        g_recorded.clear();
        g_calls.clear();
        BarrierTracker single(Record);
        BarrierTracker many(RecordMany);
        for (VkImage i : images)
        {
            single.Add(i, VK_IMAGE_ASPECT_COLOR_BIT);
            many.Add(i, VK_IMAGE_ASPECT_COLOR_BIT);
        }

        // The first uses: a layout change for each image, in one command
        BarrierTracker::Request first[3] = {{images[0], uses[0]}, {images[1], uses[1]}, {images[2], uses[2]}};
        CHECK(many.UseMany(commands, first, 3));
        CHECK(g_manyCalls.size() == 1 && g_manyCalls[0] == 3);
        CHECK(many.Recorded() == 1 && many.RecordedBarriers() == 3);
        for (const auto& request : first)
        {
            CHECK(single.Use(commands, request.image, request.use));
        }
        CHECK(single.Recorded() == 3);
        CHECK(g_manyRecorded.size() == g_recorded.size());
        for (size_t i = 0; i < g_manyRecorded.size() && i < g_recorded.size(); i++)
        {
            CHECK(SameBarrier(g_manyRecorded[i].image, g_recorded[i].image));
        }

        // The same uses again: the first image (a write) waits for its last write, the others (a read of what is made visible, and
        // a write after a write) as Use says; where Use records nothing UseMany records nothing
        g_manyRecorded.clear();
        g_manyCalls.clear();
        g_recorded.clear();
        g_calls.clear();
        CHECK(many.UseMany(commands, first, 3));
        for (const auto& request : first)
        {
            CHECK(single.Use(commands, request.image, request.use));
        }
        CHECK(g_manyCalls.size() == 1);
        CHECK(g_manyRecorded.size() == g_recorded.size() && !g_recorded.empty());
        for (size_t i = 0; i < g_manyRecorded.size() && i < g_recorded.size(); i++)
        {
            CHECK(SameBarrier(g_manyRecorded[i].image, g_recorded[i].image));
        }
        // (the first image's write after its write: the fragment stage waits for the fragment stage's storage write)
        CHECK(!g_manyRecorded.empty() && g_manyRecorded[0].image.image == images[0] &&
              (g_manyRecorded[0].image.srcAccessMask & VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) != 0);

        // A pseudo-random run of draw-like sets of uses: the two trackers record the same barriers in the same order
        g_manyRecorded.clear();
        g_manyCalls.clear();
        g_recorded.clear();
        g_calls.clear();
        u32 seed = 12345;
        auto next = [&] {
            seed = seed * 1664525u + 1013904223u;
            return seed >> 16;
        };
        for (u32 step = 0; step < 300; step++)
        {
            BarrierTracker::Request set[3];
            u32 count = 0;
            for (u32 i = 0; i < 3; i++)
            {
                if ((next() & 3) != 0)
                {
                    set[count++] = {images[i], uses[next() % 4]};
                }
            }
            CHECK(many.UseMany(commands, set, count));
            for (u32 i = 0; i < count; i++)
            {
                CHECK(single.Use(commands, set[i].image, set[i].use));
            }
        }
        CHECK(g_manyRecorded.size() == g_recorded.size() && !g_recorded.empty());
        for (size_t i = 0; i < g_manyRecorded.size() && i < g_recorded.size(); i++)
        {
            CHECK(SameBarrier(g_manyRecorded[i].image, g_recorded[i].image));
        }
        // Fewer commands for the same barriers
        CHECK(g_manyCalls.size() < g_calls.size());
        // (every barrier the single tracker made, the many tracker counted: the same total, in fewer commands)
        CHECK(many.RecordedBarriers() == single.RecordedBarriers());
        CHECK(many.Recorded() < single.Recorded());
        std::printf("UseMany: %zu barriers in %zu commands (one at a time: %zu commands)\n", g_manyRecorded.size(), g_manyCalls.size(),
                    g_calls.size());

        // An image the tracker doesn't know, an image twice, too many images: refused, nothing recorded, hazards untouched
        const size_t before = g_manyRecorded.size();
        const VkImage unknown = reinterpret_cast<VkImage>(static_cast<uintptr_t>(0x900));
        BarrierTracker::Request bad[2] = {{images[0], uses[3]}, {unknown, uses[3]}};
        CHECK(!many.UseMany(commands, bad, 2));
        BarrierTracker::Request twice[2] = {{images[0], uses[3]}, {images[0], uses[3]}};
        CHECK(!many.UseMany(commands, twice, 2));
        BarrierTracker::Request nine[9] = {};
        CHECK(!many.UseMany(commands, nine, 9));
        CHECK(g_manyRecorded.size() == before);
        // (the refused sets changed nothing: the next use records what a tracker that never saw them would)
        BarrierTracker::Request again[1] = {{images[0], uses[0]}};
        CHECK(many.UseMany(commands, again, 1));
        CHECK(single.Use(commands, images[0], uses[0]));
        CHECK(g_manyRecorded.size() == g_recorded.size());
        CHECK(SameBarrier(g_manyRecorded.back().image, g_recorded.back().image));
        // An empty set records nothing
        CHECK(many.UseMany(commands, nullptr, 0));
        CHECK(g_manyRecorded.size() == g_recorded.size());
    }

    if (g_failures != 0)
    {
        std::fprintf(stderr, "vulkan_barriers_test: %d failed\n", g_failures);
        return 1;
    }
    std::printf("vulkan_barriers_test: passed\n");
    return 0;
}
