// Vulkan's device in a build without it (PS2_VULKAN off, the default): none, so the hardware renderer draws through OpenGL
#include "gpudevice.h"

namespace NativeGraphics
{
std::unique_ptr<GpuDevice> MakeVulkanDevice(HardwareStats&, const Gs::Gs&) { return nullptr; }

bool VulkanBuilt() { return false; }
void VulkanSetSettingsFolder(const std::string&) {}
bool VulkanLostLastTime(const std::string&, std::string*) { return false; }
void VulkanForgetLost(const std::string&) {}

bool VulkanProbe(std::string* summary)
{
    if (summary != nullptr)
    {
        *summary = "this build has no Vulkan (PS2_VULKAN is off)";
    }
    return false;
}
}
