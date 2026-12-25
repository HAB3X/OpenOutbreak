// The choice of the Vulkan device's blending path (vulkanblend.h): what the GPU offers in, one path out, with the reasons.
#include "vulkanblend.h"

#include <cstring>

namespace NativeGraphics
{
namespace
{
constexpr u32 VendorNvidia = 0x10DE;
constexpr u32 VendorIntel = 0x8086;

// Whether the comma list names the word
bool Lists(const char* list, const char* word)
{
    if (list == nullptr)
    {
        return false;
    }
    const size_t length = std::strlen(word);
    for (const char* at = list; *at != '\0';)
    {
        const char* end = std::strchr(at, ',');
        const size_t size = end != nullptr ? static_cast<size_t>(end - at) : std::strlen(at);
        if (size == length && std::strncmp(at, word, length) == 0)
        {
            return true;
        }
        if (end == nullptr)
        {
            break;
        }
        at = end + 1;
    }
    return false;
}

bool CanTake(const BlendCaps& caps, BlendPath path)
{
    switch (path)
    {
    case BlendPath::PixelInterlock: return caps.interlock && caps.stores;
    case BlendPath::RasterizationOrder: return caps.attachment;
    case BlendPath::Feedback:
    case BlendPath::CopyOfTarget: return caps.stores;
    default: return false;
    }
}
}

const std::vector<BlendOverride>& BlendOverrides()
{
    // Both rows come from what other projects reported about these drivers, and neither is checked on this project's own
    // hardware (the only GPU here is Mesa's software driver): the research notes say sampling a target that is also written
    // gives wrong values on NVIDIA's driver, and breaks the depth on Intel's Windows driver. Both of those are the way a
    // feedback loop reads (a sampler on an attachment); this device's Feedback path reads a storage image, which the reports don't
    // mention, so the rows are the careful choice: where the table says so, the copy path (which never reads an image it writes in
    // the same draw) stands in for the feedback path. They matter only when the interlock and the attachment paths are missing,
    // or when a tester forces feedback; step V6 confirms or removes them
    static const std::vector<BlendOverride> table = {
        {VendorNvidia, false, BlendPath::Feedback, BlendPath::CopyOfTarget,
         "NVIDIA's driver is reported to return wrong values when a draw reads an image it is writing (unchecked here)"},
        {VendorIntel, true, BlendPath::Feedback, BlendPath::CopyOfTarget,
         "Intel's Windows driver is reported to break the depth when a draw reads an image it is writing (unchecked here)"},
    };
    return table;
}

const char* BlendPathName(BlendPath path)
{
    switch (path)
    {
    case BlendPath::PixelInterlock: return "fragment shader pixel interlock";
    case BlendPath::RasterizationOrder: return "rasterization order attachment access";
    case BlendPath::Feedback: return "feedback (storage images and a barrier between draws that touch the same pixels)";
    case BlendPath::CopyOfTarget: return "a copy of the target";
    default: return "none";
    }
}

const char* BlendPathWord(BlendPath path)
{
    switch (path)
    {
    case BlendPath::PixelInterlock: return "interlock";
    case BlendPath::RasterizationOrder: return "attachment";
    case BlendPath::Feedback: return "feedback";
    case BlendPath::CopyOfTarget: return "copy";
    default: return "none";
    }
}

BlendPath ChooseBlendPath(BlendCaps caps, const char* forced, const char* hidden, const std::vector<BlendOverride>& table,
                          std::vector<std::string>* log)
{
    auto say = [&](const std::string& line) {
        if (log != nullptr)
        {
            log->push_back(line);
        }
    };

    if (Lists(hidden, "interlock") && caps.interlock)
    {
        caps.interlock = false;
        say("PS2_VULKAN_HIDE: the pixel interlock is taken out of the GPU's list");
    }
    if (Lists(hidden, "attachment") && caps.attachment)
    {
        caps.attachment = false;
        say("PS2_VULKAN_HIDE: rasterization order attachment access is taken out of the GPU's list");
    }
    if (Lists(hidden, "stores") && caps.stores)
    {
        caps.stores = false;
        say("PS2_VULKAN_HIDE: fragment shader stores are taken out of the GPU's list");
    }

    if (forced != nullptr && forced[0] != '\0')
    {
        const bool barriers = std::strcmp(forced, "barriers") == 0;
        BlendPath wanted = BlendPath::None;
        if (barriers)
        {
            // The paths that order overlap with barriers: feedback, as the table allows, else the copy
            wanted = BlendPath::Feedback;
            say("PS2_VULKAN_BLEND=barriers: the paths that order overlap with barriers");
        }
        for (const BlendPath path : {BlendPath::PixelInterlock, BlendPath::RasterizationOrder, BlendPath::Feedback, BlendPath::CopyOfTarget})
        {
            if (std::strcmp(forced, BlendPathWord(path)) == 0)
            {
                wanted = path;
            }
        }
        if (wanted == BlendPath::None)
        {
            say(std::string("PS2_VULKAN_BLEND=") + forced + " is not interlock, attachment, feedback, copy or barriers");
            return BlendPath::None;
        }
        if (barriers)
        {
            for (const BlendOverride& row : table)
            {
                if (row.vendor == caps.vendor && (!row.windowsOnly || caps.windows) && row.from == wanted && CanTake(caps, row.to))
                {
                    say(std::string("override table: ") + row.why);
                    wanted = row.to;
                    break;
                }
            }
            if (!CanTake(caps, wanted) && CanTake(caps, BlendPath::CopyOfTarget))
            {
                wanted = BlendPath::CopyOfTarget;
            }
        }
        if (!CanTake(caps, wanted))
        {
            say(std::string("PS2_VULKAN_BLEND=") + forced + ": the GPU can't do that path");
            return BlendPath::None;
        }
        say(std::string("PS2_VULKAN_BLEND=") + forced + ": the path is " + BlendPathName(wanted));
        return wanted;
    }

    // The ladder, best first
    BlendPath path = BlendPath::None;
    if (CanTake(caps, BlendPath::PixelInterlock))
    {
        path = BlendPath::PixelInterlock;
    }
    else if (CanTake(caps, BlendPath::RasterizationOrder))
    {
        path = BlendPath::RasterizationOrder;
    }
    else if (CanTake(caps, BlendPath::Feedback))
    {
        path = BlendPath::Feedback;
    }
    if (path == BlendPath::None)
    {
        say("the GPU can't write its targets from a fragment shader and has no attachment path");
        return path;
    }
    for (const BlendOverride& row : table)
    {
        if (row.vendor == caps.vendor && (!row.windowsOnly || caps.windows) && row.from == path && CanTake(caps, row.to))
        {
            say(std::string("override table: ") + row.why);
            path = row.to;
            break;
        }
    }
    return path;
}
}
