// The Vulkan pipeline cache file (vulkangpu.cpp): a first run writes it, a second run reads it back, and a file that is not this GPU's
// and this driver's, or is not a cache at all, is left unused and replaced. Each round makes the GPU the way the program does, with
// the validation layer on.
#include "hw/vulkangpu.h"
#include "vulkan_test_support.h"

#include <filesystem>
#include <fstream>

namespace
{
using namespace NativeGraphics;

std::vector<char> ReadFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    std::vector<char> data;
    if (in)
    {
        data.resize(static_cast<size_t>(in.tellg()));
        in.seekg(0);
        in.read(data.data(), static_cast<std::streamsize>(data.size()));
    }
    return data;
}

void WriteFile(const std::string& path, const std::vector<char>& data)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
}

// One round: a GPU made and let go of. Returns the bytes it read from the file (-1: no usable Vulkan)
long Round()
{
    std::string reason;
    std::shared_ptr<VulkanGpu> gpu = VulkanGpu::Make(true, nullptr, &reason);
    if (gpu == nullptr)
    {
        std::fprintf(stderr, "SKIP: %s\n", reason.c_str());
        return -1;
    }
    CHECK(gpu->pipelineCache != VK_NULL_HANDLE);
    // (a draw's pipelines are made by a device: this one makes the kernels' and the draw's through the gpu's cache)
    {
        HardwareStats stats{};
        NativeGraphics::VulkanDevice device(stats, true, gpu);
        CHECK(device.Init());
    }
    const long loaded = static_cast<long>(gpu->pipelineCacheLoaded);
    return loaded;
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
    const std::string path = (std::filesystem::temp_directory_path() / ("ps2_vulkan_cache_test_" + std::to_string(VkTest::ProcessId()) + ".bin")).string();
    std::filesystem::remove(path);
    VkTest::SetEnv("PS2_VULKAN_CACHE", path.c_str());

    // No file yet: nothing read; the file is written when the GPU is let go of
    long loaded = Round();
    if (loaded < 0)
    {
        return 77;
    }
    CHECK(loaded == 0);
    std::vector<char> first = ReadFile(path);
    std::printf("first run: wrote %zu bytes\n", first.size());
    CHECK(first.size() >= 16);
    // (the header: version 1 after the size field)
    CHECK(first.size() >= 8 && *reinterpret_cast<const uint32_t*>(first.data() + 4) == 1);
    CHECK(!std::filesystem::exists(path + ".new"));

    // The file is read back whole
    loaded = Round();
    std::printf("second run: read %ld bytes\n", loaded);
    CHECK(loaded == static_cast<long>(first.size()));

    // A file for another GPU (the vendor id changed): not used, and replaced by this GPU's
    std::vector<char> other = first;
    other[8] ^= 0x55;
    WriteFile(path, other);
    loaded = Round();
    std::printf("another GPU's file: read %ld bytes\n", loaded);
    CHECK(loaded == 0);
    std::vector<char> replaced = ReadFile(path);
    CHECK(replaced.size() >= 16 && std::memcmp(replaced.data() + 8, first.data() + 8, 8) == 0);

    // Not a cache at all: not used (the driver is never given it), and replaced
    WriteFile(path, std::vector<char>(1000, 'x'));
    loaded = Round();
    std::printf("garbage file: read %ld bytes\n", loaded);
    CHECK(loaded == 0);
    CHECK(ReadFile(path).size() >= 16);

    // A file cut short: not used
    std::vector<char> cut(first.begin(), first.begin() + 12);
    WriteFile(path, cut);
    loaded = Round();
    std::printf("cut file: read %ld bytes\n", loaded);
    CHECK(loaded == 0);

    // No file named: the cache lives in memory only, and nothing is written
    std::filesystem::remove(path);
    VkTest::UnsetEnv("PS2_VULKAN_CACHE");
    loaded = Round();
    CHECK(loaded == 0);
    CHECK(!std::filesystem::exists(path));

    std::filesystem::remove(path);
    CHECK(VulkanGpu::ValidationMessages() == 0);
    if (VkTest::g_failures != 0)
    {
        std::fprintf(stderr, "vulkan_pipeline_cache_test: %d failed\n", VkTest::g_failures);
        return 1;
    }
    std::printf("vulkan_pipeline_cache_test: passed, validation clean\n");
    return 0;
}
