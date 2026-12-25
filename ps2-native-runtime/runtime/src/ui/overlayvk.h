// The overlay's Vulkan device (overlaydevice.h): its list of draws recorded into the window presenter's command buffer, inside the
// dynamic rendering instance that draws the picture (presentvk.cpp). The shaders are the OpenGL program's in GLSL 450
// (hw/hw/shaders/vulkan/overlay.vert and .frag). Main thread only.
#pragma once

#include "overlaydevice.h"

#include "../../../hw/hw/vulkanresources.h"

namespace Ps2::Ui
{
class VulkanOverlayDevice : public OverlayDevice
{
public:
    // Null when its shaders or layouts can't be made (logged)
    static std::unique_ptr<VulkanOverlayDevice> Make(std::shared_ptr<NativeGraphics::VulkanGpu> gpu, NativeGraphics::Vk::Resources* resources);
    ~VulkanOverlayDevice() override;

    // Draws now recorded into these commands (a dynamic rendering instance for a target of this format is open), the vertexes in
    // the buffers of frame `frame` (of the frames in flight: the presenter has waited for that frame's last use)
    void Begin(VkCommandBuffer commands, VkFormat format, u32 frame);
    void End() { commands_ = VK_NULL_HANDLE; }

    OverlayTexture MakeTexture(s32 width, s32 height, bool oneChannel, const void* texels) override;
    void Draw(const OverlayDrawList& list) override;

    static constexpr u32 FramesInFlight = 2;

private:
    VulkanOverlayDevice() = default;
    bool Init(std::shared_ptr<NativeGraphics::VulkanGpu> gpu, NativeGraphics::Vk::Resources* resources);
    VkPipeline PipelineFor(VkFormat format);
    VkDescriptorSet SetFor(const NativeGraphics::Vk::ImageObject& image);

    struct Texture
    {
        NativeGraphics::Vk::ImageObject image;
        VkDescriptorSet set = VK_NULL_HANDLE;
    };

    std::shared_ptr<NativeGraphics::VulkanGpu> gpu_;
    NativeGraphics::Vk::Resources* resources_ = nullptr;
    VkDescriptorSetLayout setLayout_ = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkShaderModule vertex_ = VK_NULL_HANDLE;
    VkShaderModule fragment_ = VK_NULL_HANDLE;
    VkSampler sampler_ = VK_NULL_HANDLE;
    std::vector<std::pair<VkFormat, VkPipeline>> pipelines_;
    std::vector<VkDescriptorPool> pools_;
    u32 setsInPool_ = 0;
    // Textures by their number less one; a white one stands in for a draw with none (the shader doesn't sample it)
    std::vector<Texture> textures_;
    Texture blank_;
    NativeGraphics::Vk::BufferObject vertexes_[FramesInFlight];

    VkCommandBuffer commands_ = VK_NULL_HANDLE;
    VkFormat format_ = VK_FORMAT_UNDEFINED;
    u32 frame_ = 0;
};
}
