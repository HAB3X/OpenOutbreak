// What the four files of the Vulkan version share: vulkan_start.c finds the card, vulkan_window.c has the window's pictures, vulkan.c draws,
// and vulkan_older.c does for it what a Vulkan older than 1.3 has not got.
#pragma once

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <stdbool.h>
#include <stdint.h>

#include "picture_settings.h"

// Vulkan's functions are looked for when the program runs, so it also starts on a computer without Vulkan and can say so.
#define VULKAN_INSTANCE_CALLS(X)                                                                                                 \
    X(vkDestroyInstance) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceFeatures)           \
    X(vkGetPhysicalDeviceFormatProperties) X(vkEnumerateDeviceExtensionProperties)                                               \
    X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkGetPhysicalDeviceMemoryProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr)
#define VULKAN_INSTANCE_NEWER_CALLS(X) X(vkGetPhysicalDeviceFeatures2)      // Vulkan 1.1; null before it
#define VULKAN_INSTANCE_WINDOW_CALLS(X)                                                                                          \
    X(vkGetPhysicalDeviceSurfaceSupportKHR) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) X(vkGetPhysicalDeviceSurfaceFormatsKHR)  \
    X(vkGetPhysicalDeviceSurfacePresentModesKHR)
#define VULKAN_DEVICE_CALLS(X)                                                                                                   \
    X(vkGetDeviceQueue) X(vkDeviceWaitIdle) X(vkCreateCommandPool) X(vkResetCommandPool)                       \
    X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCreateFence) X(vkResetFences)                  \
    X(vkWaitForFences) X(vkGetFenceStatus) X(vkCreateSemaphore) X(vkDestroySemaphore) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory)             \
    X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) X(vkBindBufferMemory) X(vkCreateImage)                 \
    X(vkDestroyImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCreateImageView) X(vkDestroyImageView)            \
    X(vkCreateSampler) X(vkCreateDescriptorSetLayout) X(vkCreateDescriptorPool) X(vkAllocateDescriptorSets)                      \
    X(vkFreeDescriptorSets) X(vkUpdateDescriptorSets) X(vkCreatePipelineLayout) X(vkCreateShaderModule)                          \
    X(vkCreateGraphicsPipelines) X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer)                    \
    X(vkCmdSetViewport) X(vkCmdSetScissor) X(vkCmdBindPipeline)                      \
    X(vkCmdBindVertexBuffers) X(vkCmdBindDescriptorSets) X(vkCmdDraw) X(vkCmdBindIndexBuffer) X(vkCmdDrawIndexed)
// Vulkan 1.3 has the first four, every Vulkan the others. A card is drawn on with one of the two sets.
#define VULKAN_DEVICE_NEWER_CALLS(X) X(vkQueueSubmit2) X(vkCmdPipelineBarrier2) X(vkCmdBeginRendering) X(vkCmdEndRendering)
#define VULKAN_DEVICE_OLDER_CALLS(X)                                                                                             \
    X(vkQueueSubmit) X(vkCmdPipelineBarrier) X(vkCreateRenderPass) X(vkCreateFramebuffer) X(vkDestroyFramebuffer)                \
    X(vkCmdBeginRenderPass) X(vkCmdEndRenderPass)
#define VULKAN_DEVICE_WINDOW_CALLS(X)                                                                                            \
    X(vkCreateSwapchainKHR) X(vkDestroySwapchainKHR) X(vkGetSwapchainImagesKHR) X(vkAcquireNextImageKHR) X(vkQueuePresentKHR)

#define VULKAN_CALLS(X)                                                                                                          \
    VULKAN_INSTANCE_CALLS(X) VULKAN_INSTANCE_NEWER_CALLS(X) VULKAN_INSTANCE_WINDOW_CALLS(X) VULKAN_DEVICE_CALLS(X)               \
    VULKAN_DEVICE_NEWER_CALLS(X) VULKAN_DEVICE_OLDER_CALLS(X) VULKAN_DEVICE_WINDOW_CALLS(X)

#define X(name) extern PFN_##name name;
VULKAN_CALLS(X)
#undef X

typedef struct VulkanCard {
    VkPhysicalDevice card;
    VkDevice device;
    VkQueue queue;
    uint32_t queue_family;
    VkSurfaceKHR surface;            // the window's; null without one
    VkPhysicalDeviceMemoryProperties memory;
    bool older;                      // drawn on with the calls of Vulkan 1.0 (vulkan_older.c)
    bool sample_shading;             // the card can give each sample of a dot a colour of its own
    float most_looks;                // at a texture that is seen from the side; 1 when the card cannot do more
} VulkanCard;
extern VulkanCard vulkan;

// Stops the program, with what was being done, when a call went wrong.
void vulkan_check(VkResult result, const char *what);
extern const VkFormat VULKAN_DEPTH_FORMAT;
// False, with the reason in the log, when no card here can do it.
bool vulkan_start(bool with_window);

// vulkan_window.c: the pictures the window shows in turn
extern const VkFormat VULKAN_WINDOW_FORMAT;
bool vulkan_window_takes(VkPhysicalDevice card);       // whether this card can show pictures of that format in the window
typedef struct WindowPicture {
    VkImage image;
    VkImageView view;
    VkSemaphore drawn;               // given when the picture may be shown
    uint32_t number;
} WindowPicture;
void vulkan_window_set_vsync(VSync way, bool late);
// The next picture to draw into; `ready` is given when the screen has let go of it. False when the window has no size now.
bool vulkan_window_next(VkSemaphore ready, WindowPicture *picture, int32_t *width, int32_t *height);
void vulkan_window_show(const WindowPicture *picture);

// vulkan_older.c. From vulkan_older_start on, the calls of 1.3 for barriers, for sending a batch and for ending a picture go to those of 1.0.
void vulkan_older_start(void);
typedef struct VulkanFrame VulkanFrame;      // what 1.0 needs for each time a picture is drawn into; kept until the card has finished
void vulkan_older_begin(VkCommandBuffer commands, const VkRenderingInfo *info, VkFormat format, VkSampleCountFlagBits samples, VulkanFrame **frames);
void vulkan_older_let_go(VulkanFrame **frames);
// What a pipeline is told of the pictures it draws into, in place of VkPipelineRenderingCreateInfo.
VkRenderPass vulkan_older_pass(VkFormat format, VkSampleCountFlagBits samples, bool with_depth);
