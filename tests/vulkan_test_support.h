#pragma once

// What the Vulkan device's tests share (vulkan_target_test, vulkan_memory_test, vulkan_texture_test): the check macro, a random
// number generator with a fixed seed, starting the device with the validation layer on (exit 77, ctest's skip, when the machine
// has no Vulkan), and a comparison that says where the first differences are.
#include "hw/vulkandevice.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace VkTest
{
inline int g_failures = 0;

// The environment and the process number, the same on Windows (the C runtime's names there)
inline void SetEnv(const char* name, const char* value)
{
#ifdef _WIN32
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}
inline void UnsetEnv(const char* name)
{
#ifdef _WIN32
    _putenv_s(name, "");
#else
    unsetenv(name);
#endif
}
inline int ProcessId()
{
#ifdef _WIN32
    return _getpid();
#else
    return getpid();
#endif
}

#define CHECK(condition)                                                                      \
    do                                                                                        \
    {                                                                                         \
        if (!(condition))                                                                     \
        {                                                                                     \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);         \
            VkTest::g_failures++;                                                             \
        }                                                                                     \
    } while (0)

// xorshift64*: the same numbers on every machine for a seed
class Random
{
public:
    explicit Random(uint64_t seed) : state_(seed != 0 ? seed : 1) {}
    uint32_t Next()
    {
        state_ ^= state_ >> 12;
        state_ ^= state_ << 25;
        state_ ^= state_ >> 27;
        return static_cast<uint32_t>((state_ * 0x2545F4914F6CDD1Dull) >> 32);
    }
    // 0 to count - 1
    uint32_t Below(uint32_t count) { return Next() % count; }

private:
    uint64_t state_;
};

// Two lists of words compared: false (and the first few differences printed, with how many there are) when they differ
inline bool SameWords(const char* what, const uint32_t* got, const uint32_t* expected, size_t count, size_t width = 0)
{
    size_t different = 0;
    for (size_t i = 0; i < count; i++)
    {
        if (got[i] != expected[i])
        {
            if (different < 4)
            {
                if (width != 0)
                {
                    std::fprintf(stderr, "  %s: at %zu,%zu got %08x, expected %08x\n", what, i % width, i / width, got[i], expected[i]);
                }
                else
                {
                    std::fprintf(stderr, "  %s: at word %zu got %08x, expected %08x\n", what, i, got[i], expected[i]);
                }
            }
            different++;
        }
    }
    if (different != 0)
    {
        std::fprintf(stderr, "FAIL %s: %zu of %zu words differ\n", what, different, count);
        g_failures++;
    }
    return different == 0;
}

// The device, started the way the tests need it. Returns 0 when it is ready, 77 when this machine has no Vulkan (ctest's skip),
// 1 for any other failure
class Context
{
public:
    int Start()
    {
        const char* validation = std::getenv("PS2_VULKAN_VALIDATION");
        if (validation == nullptr || std::strcmp(validation, "1") != 0)
        {
            std::fprintf(stderr, "FAIL: PS2_VULKAN_VALIDATION=1 isn't set: the test proves nothing without the validation layer\n");
            return 1;
        }
        device = std::make_unique<NativeGraphics::VulkanDevice>(stats);
        if (!device->Init())
        {
            if (!device->SkipReason().empty())
            {
                std::fprintf(stderr, "SKIP: %s\n", device->SkipReason().c_str());
                return 77;
            }
            std::fprintf(stderr, "FAIL: the Vulkan device didn't start\n");
            return 1;
        }
        std::printf("device: %s\n", device->DeviceName().c_str());
        return 0;
    }

    // The end: the device let go of, then the validation layer's message count read (what it found while the device was
    // destroyed counts too)
    int End(const char* name)
    {
        device.reset();
        CHECK(NativeGraphics::VulkanDevice::ValidationMessages() == 0);
        if (g_failures != 0)
        {
            std::fprintf(stderr, "%s: %d failed\n", name, g_failures);
            return 1;
        }
        std::printf("%s: passed, validation clean\n", name);
        return 0;
    }

    NativeGraphics::HardwareStats stats{};
    std::unique_ptr<NativeGraphics::VulkanDevice> device;
};
}
