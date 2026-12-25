// Vulkan's presenter where the Vulkan renderer isn't built (PS2_VULKAN off): none, so OpenGL's (or Metal's) draws the window
#include "presenter.h"

namespace Ps2
{
std::unique_ptr<Presenter> MakeVulkanPresenter() { return nullptr; }
}
