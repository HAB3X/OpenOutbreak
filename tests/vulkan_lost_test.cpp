// The graphics card stopping in the middle of a run (VK_ERROR_DEVICE_LOST), caused here by PS2_VULKAN_LOSE_AFTER: after the third
// command buffer none is sent, as if the card had gone. The device must say so once, write the note the next start reads, answer every
// later call with a refusal and no wait (a wait for work the card will never finish would hang this test), and cost the layer's
// validation nothing.
#include "hw/vulkangpu.h"
#include "vulkan_test_support.h"

#include <filesystem>
#include <unistd.h>

namespace
{
using namespace NativeGraphics;

Target MakeTargetRecord()
{
    Target target;
    target.width = 32;
    target.height = 16;
    target.scale = 1;
    target.cls = ClassColour32;
    target.psm = Gs::PSMCT32;
    return target;
}
}

int main()
{
    const char* validation = std::getenv("PS2_VULKAN_VALIDATION");
    if (validation == nullptr || std::strcmp(validation, "1") != 0)
    {
        std::fprintf(stderr, "FAIL: PS2_VULKAN_VALIDATION=1 isn't set: the test proves nothing without the validation layer\n");
        return 1;
    }
    const std::string folder = (std::filesystem::temp_directory_path() / ("ps2_vulkan_lost_test_" + std::to_string(getpid()))).string();
    std::filesystem::create_directories(folder);
    VulkanGpu::SetSettingsFolder(folder);
    VulkanGpu::ForgetLost(folder);
    std::string what;
    CHECK(!VulkanGpu::LostLastTime(folder, &what));
    setenv("PS2_VULKAN_LOSE_AFTER", "3", 1);

    HardwareStats stats{};
    // (the renderer's kind of device: the one that reads the variable)
    auto device = std::make_unique<VulkanDevice>(stats, true);
    if (!device->Init())
    {
        std::fprintf(stderr, "SKIP: %s\n", device->SkipReason().c_str());
        std::filesystem::remove_all(folder);
        return device->SkipReason().empty() ? 1 : 77;
    }
    Target colour = MakeTargetRecord();
    CHECK(device->MakeTarget(colour));
    CHECK(!device->GpuLost());

    // Each clear and read is a command buffer sent and waited for: the first ones work, then the card is gone
    u32 worked = 0, failed = 0;
    for (u32 i = 0; i < 12; i++)
    {
        const f32 c[4] = {0.25f, 0.5f, 0.75f, 1.0f};
        u32 pixel = 0;
        const bool ok = device->ClearColour(colour, c) && device->ReadTargetPixel(colour, 3, 3, &pixel);
        (ok ? worked : failed)++;
    }
    std::printf("lost: %u clears and reads worked, %u failed after the card went\n", worked, failed);
    CHECK(worked >= 1 && worked <= 3);
    CHECK(failed >= 9);
    CHECK(device->GpuLost());

    // After the loss everything answers at once and quietly: no crash, no wait
    CHECK(!device->ClearColour(colour, std::array<f32, 4>{0, 0, 0, 0}.data()));
    u32 pixel = 0;
    CHECK(!device->ReadTargetPixel(colour, 0, 0, &pixel));
    device->DrawBatch(BatchKey{}, {}, {});
    device->PictureDone();
    device->Finish();
    device->FreeTarget(colour);

    // The note for the next start
    CHECK(VulkanGpu::LostLastTime(folder, &what));
    std::printf("note: %s\n", what.c_str());
    CHECK(what.find("PS2_VULKAN_LOSE_AFTER") != std::string::npos);
    device.reset();
    VulkanGpu::ForgetLost(folder);
    CHECK(!VulkanGpu::LostLastTime(folder, &what));

    std::filesystem::remove_all(folder);
    CHECK(VulkanGpu::ValidationMessages() == 0);
    if (VkTest::g_failures != 0)
    {
        std::fprintf(stderr, "vulkan_lost_test: %d failed\n", VkTest::g_failures);
        return 1;
    }
    std::printf("vulkan_lost_test: passed, validation clean\n");
    return 0;
}
