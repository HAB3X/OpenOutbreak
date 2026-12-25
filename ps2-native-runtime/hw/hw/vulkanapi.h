#pragma once

// The Vulkan entry points the renderer uses, loaded at run time (nothing links the Vulkan loader: the games start the same
// where there's no Vulkan, and a Windows or Mac build needs no Vulkan SDK). The names are the Vulkan headers' own.

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

namespace NativeGraphics::Vk
{
#define PS2_VK_GLOBAL_FUNCTIONS(X)        \
    X(vkEnumerateInstanceVersion)         \
    X(vkEnumerateInstanceExtensionProperties) \
    X(vkEnumerateInstanceLayerProperties) \
    X(vkCreateInstance)

#define PS2_VK_INSTANCE_FUNCTIONS(X)      \
    X(vkDestroyInstance)                  \
    X(vkEnumeratePhysicalDevices)         \
    X(vkGetPhysicalDeviceProperties)      \
    X(vkGetPhysicalDeviceFeatures2)       \
    X(vkGetPhysicalDeviceFormatProperties) \
    X(vkGetPhysicalDeviceQueueFamilyProperties) \
    X(vkGetPhysicalDeviceMemoryProperties) \
    X(vkEnumerateDeviceExtensionProperties) \
    X(vkCreateDevice)                     \
    X(vkGetDeviceProcAddr)

// Only with the validation layer (VK_EXT_debug_utils)
#define PS2_VK_DEBUG_FUNCTIONS(X)         \
    X(vkCreateDebugUtilsMessengerEXT)     \
    X(vkDestroyDebugUtilsMessengerEXT)

// Only with a window's surface (VK_KHR_surface, the window system's extension)
#define PS2_VK_SURFACE_FUNCTIONS(X)       \
    X(vkGetPhysicalDeviceSurfaceSupportKHR) \
    X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) \
    X(vkGetPhysicalDeviceSurfaceFormatsKHR) \
    X(vkGetPhysicalDeviceSurfacePresentModesKHR)

// Only on a device made with VK_KHR_swapchain
#define PS2_VK_SWAPCHAIN_FUNCTIONS(X)     \
    X(vkCreateSwapchainKHR)               \
    X(vkDestroySwapchainKHR)              \
    X(vkGetSwapchainImagesKHR)            \
    X(vkAcquireNextImageKHR)              \
    X(vkQueuePresentKHR)

#define PS2_VK_DEVICE_FUNCTIONS(X)        \
    X(vkDestroyDevice)                    \
    X(vkGetDeviceQueue)                   \
    X(vkQueueSubmit)                      \
    X(vkQueueSubmit2)                     \
    X(vkCreateSemaphore)                  \
    X(vkDestroySemaphore)                 \
    X(vkWaitSemaphores)                   \
    X(vkCmdPushConstants)                 \
    X(vkCmdBindVertexBuffers)             \
    X(vkQueueWaitIdle)                    \
    X(vkDeviceWaitIdle)                   \
    X(vkCreateCommandPool)                \
    X(vkDestroyCommandPool)               \
    X(vkAllocateCommandBuffers)           \
    X(vkResetCommandBuffer)               \
    X(vkFreeCommandBuffers)               \
    X(vkBeginCommandBuffer)               \
    X(vkEndCommandBuffer)                 \
    X(vkCreateFence)                      \
    X(vkDestroyFence)                     \
    X(vkWaitForFences)                    \
    X(vkResetFences)                      \
    X(vkGetFenceStatus)                   \
    X(vkCreateImage)                      \
    X(vkDestroyImage)                     \
    X(vkGetImageMemoryRequirements)       \
    X(vkBindImageMemory)                  \
    X(vkCreateImageView)                  \
    X(vkDestroyImageView)                 \
    X(vkCreateBuffer)                     \
    X(vkDestroyBuffer)                    \
    X(vkGetBufferMemoryRequirements)      \
    X(vkBindBufferMemory)                 \
    X(vkAllocateMemory)                   \
    X(vkFreeMemory)                       \
    X(vkMapMemory)                        \
    X(vkUnmapMemory)                      \
    X(vkCreateShaderModule)               \
    X(vkDestroyShaderModule)              \
    X(vkCreateDescriptorSetLayout)        \
    X(vkDestroyDescriptorSetLayout)       \
    X(vkCreatePipelineLayout)             \
    X(vkDestroyPipelineLayout)            \
    X(vkCreateComputePipelines)           \
    X(vkCreateGraphicsPipelines)          \
    X(vkCreatePipelineCache)              \
    X(vkDestroyPipelineCache)             \
    X(vkGetPipelineCacheData)             \
    X(vkCreateSampler)                    \
    X(vkDestroySampler)                   \
    X(vkCreateQueryPool)                  \
    X(vkDestroyQueryPool)                 \
    X(vkGetQueryPoolResults)              \
    X(vkCmdResetQueryPool)                \
    X(vkCmdWriteTimestamp2)               \
    X(vkCmdBeginRendering)                \
    X(vkCmdEndRendering)                  \
    X(vkCmdSetViewport)                   \
    X(vkCmdSetScissor)                    \
    X(vkCmdDraw)                          \
    X(vkDestroyPipeline)                  \
    X(vkCreateDescriptorPool)             \
    X(vkDestroyDescriptorPool)            \
    X(vkResetDescriptorPool)              \
    X(vkAllocateDescriptorSets)           \
    X(vkUpdateDescriptorSets)             \
    X(vkCmdClearColorImage)               \
    X(vkCmdCopyImageToBuffer)             \
    X(vkCmdCopyBufferToImage)             \
    X(vkCmdCopyImage)                     \
    X(vkCmdCopyBuffer)                    \
    X(vkCmdFillBuffer)                    \
    X(vkCmdBindPipeline)                  \
    X(vkCmdBindDescriptorSets)            \
    X(vkCmdDispatch)                      \
    X(vkCmdPipelineBarrier2)

struct Functions
{
    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = nullptr;
#define X(name) PFN_##name name = nullptr;
    PS2_VK_GLOBAL_FUNCTIONS(X)
    PS2_VK_INSTANCE_FUNCTIONS(X)
    PS2_VK_DEBUG_FUNCTIONS(X)
    PS2_VK_SURFACE_FUNCTIONS(X)
    PS2_VK_DEVICE_FUNCTIONS(X)
    PS2_VK_SWAPCHAIN_FUNCTIONS(X)
#undef X
};
}
