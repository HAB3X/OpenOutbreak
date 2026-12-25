// The choice of the Vulkan device's blending path (hw/hw/vulkanblend.h): what the GPU offers in, the path out, the override table, the
// forced path (PS2_VULKAN_BLEND) and the capabilities taken out of the list (PS2_VULKAN_HIDE). No GPU is needed: the choice is
// made on lists. The tests on a GPU run each path (vulkan_draw_* in CMake).
#include "hw/vulkanblend.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace NativeGraphics;

namespace
{
int g_failures = 0;

#define CHECK(condition)                                                                 \
    do                                                                                   \
    {                                                                                    \
        if (!(condition))                                                                \
        {                                                                                \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);    \
            g_failures++;                                                                \
        }                                                                                \
    } while (0)

constexpr u32 Nvidia = 0x10DE;
constexpr u32 Intel = 0x8086;
constexpr u32 Amd = 0x1002;
constexpr u32 Mesa = 0x10005;

BlendCaps Caps(bool interlock, bool attachment, bool stores, u32 vendor = Mesa, bool windows = false)
{
    BlendCaps caps;
    caps.interlock = interlock;
    caps.attachment = attachment;
    caps.stores = stores;
    caps.vendor = vendor;
    caps.windows = windows;
    return caps;
}

BlendPath Choose(const BlendCaps& caps, const char* forced = nullptr, const char* hidden = nullptr, std::vector<std::string>* log = nullptr)
{
    return ChooseBlendPath(caps, forced, hidden, BlendOverrides(), log);
}

bool Mentions(const std::vector<std::string>& log, const char* text)
{
    for (const std::string& line : log)
    {
        if (line.find(text) != std::string::npos)
        {
            return true;
        }
    }
    return false;
}
}

int main()
{
    // The ladder, best first
    CHECK(Choose(Caps(true, true, true)) == BlendPath::PixelInterlock);
    CHECK(Choose(Caps(false, true, true)) == BlendPath::RasterizationOrder);
    CHECK(Choose(Caps(false, false, true)) == BlendPath::Feedback);
    // The interlock needs stores (its shader writes storage images); the attachment path doesn't
    CHECK(Choose(Caps(true, false, false)) == BlendPath::None);
    CHECK(Choose(Caps(true, true, false)) == BlendPath::RasterizationOrder);
    {
        std::vector<std::string> log;
        CHECK(Choose(Caps(false, false, false), nullptr, nullptr, &log) == BlendPath::None);
        CHECK(!log.empty());
    }

    // The override table: where it names the automatic choice for the vendor, it replaces it; a row for Windows only does nothing
    // elsewhere; a row never replaces a path with one the GPU can't take
    {
        std::vector<std::string> log;
        CHECK(Choose(Caps(false, false, true, Nvidia), nullptr, nullptr, &log) == BlendPath::CopyOfTarget);
        CHECK(Mentions(log, "override table"));
    }
    CHECK(Choose(Caps(false, false, true, Intel, false)) == BlendPath::Feedback);
    CHECK(Choose(Caps(false, false, true, Intel, true)) == BlendPath::CopyOfTarget);
    CHECK(Choose(Caps(false, false, true, Amd, true)) == BlendPath::Feedback);
    // (the interlock is taken first, so no row applies to a GPU that has it)
    CHECK(Choose(Caps(true, true, true, Nvidia)) == BlendPath::PixelInterlock);
    for (const BlendOverride& row : BlendOverrides())
    {
        CHECK(row.from != row.to);
        CHECK(row.why != nullptr && std::strlen(row.why) > 20);
        CHECK(row.vendor != 0);
    }

    // A forced path is taken when the GPU can do it, and the GPU's better paths are not looked at
    const BlendCaps all = Caps(true, true, true);
    CHECK(Choose(all, "interlock") == BlendPath::PixelInterlock);
    CHECK(Choose(all, "attachment") == BlendPath::RasterizationOrder);
    CHECK(Choose(all, "feedback") == BlendPath::Feedback);
    CHECK(Choose(all, "copy") == BlendPath::CopyOfTarget);
    // A forced path the GPU can't do: none, with the reason (never another path in its place)
    {
        std::vector<std::string> log;
        CHECK(Choose(Caps(false, true, true), "interlock", nullptr, &log) == BlendPath::None);
        CHECK(Mentions(log, "can't do that path"));
        CHECK(Choose(Caps(true, false, true), "attachment") == BlendPath::None);
        CHECK(Choose(Caps(true, true, false), "feedback") == BlendPath::None);
    }
    // A word that is no path: none, and it says so
    {
        std::vector<std::string> log;
        CHECK(Choose(all, "fastest", nullptr, &log) == BlendPath::None);
        CHECK(Mentions(log, "is not interlock"));
    }
    // An empty value is no value
    CHECK(Choose(all, "") == BlendPath::PixelInterlock);
    // "barriers": the paths ordered by barriers, feedback unless the table says the copy, the copy where there is no feedback
    CHECK(Choose(all, "barriers") == BlendPath::Feedback);
    CHECK(Choose(Caps(true, true, true, Nvidia), "barriers") == BlendPath::CopyOfTarget);
    CHECK(Choose(Caps(true, true, false), "barriers") == BlendPath::None);

    // Capabilities taken out of the list
    CHECK(Choose(all, nullptr, "interlock") == BlendPath::RasterizationOrder);
    CHECK(Choose(all, nullptr, "interlock,attachment") == BlendPath::Feedback);
    CHECK(Choose(all, nullptr, "attachment,interlock") == BlendPath::Feedback);
    CHECK(Choose(all, nullptr, "stores") == BlendPath::RasterizationOrder);
    CHECK(Choose(all, nullptr, "interlock,attachment,stores") == BlendPath::None);
    CHECK(Choose(all, nullptr, "interlockish") == BlendPath::PixelInterlock);
    // (hidden and forced together: the forced path of the list that is left)
    CHECK(Choose(all, "interlock", "interlock") == BlendPath::None);
    CHECK(Choose(all, "feedback", "interlock") == BlendPath::Feedback);
    {
        std::vector<std::string> log;
        Choose(all, nullptr, "interlock", &log);
        CHECK(Mentions(log, "PS2_VULKAN_HIDE"));
    }

    // Names
    for (const BlendPath path : {BlendPath::PixelInterlock, BlendPath::RasterizationOrder, BlendPath::Feedback, BlendPath::CopyOfTarget})
    {
        CHECK(std::strlen(BlendPathName(path)) > 4);
        CHECK(Choose(all, BlendPathWord(path)) == path);
    }

    if (g_failures != 0)
    {
        std::fprintf(stderr, "vulkan_blend_test: %d failed\n", g_failures);
        return 1;
    }
    std::printf("vulkan_blend_test: passed\n");
    return 0;
}
