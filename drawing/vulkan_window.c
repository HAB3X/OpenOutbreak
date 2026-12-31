#include "../platform/port.h"
#include "../platform/window.h"
#include "vulkan.h"

enum { MOST_PICTURES = 8 };
const VkFormat VULKAN_WINDOW_FORMAT = VK_FORMAT_B8G8R8A8_UNORM;       // every desktop driver has it

static VkSwapchainKHR chain;
static WindowPicture pictures[MOST_PICTURES];
static uint32_t picture_count;
static VkExtent2D size;
static bool out_of_date = true;
static VSync vsync = VSYNC_ON;

bool vulkan_window_takes(VkPhysicalDevice card) {
    VkSurfaceFormatKHR formats[64];
    uint32_t count = COUNT(formats);
    VkResult result = vkGetPhysicalDeviceSurfaceFormatsKHR(card, vulkan.surface, &count, formats);
    if (result != VK_INCOMPLETE)
        vulkan_check(result, "list the window's colour formats");
    for (uint32_t i = 0; i < count; i++)
        if (formats[i].format == VULKAN_WINDOW_FORMAT && formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            return true;
    return false;
}

static void forget_pictures(void) {
    vulkan_check(vkDeviceWaitIdle(vulkan.device), "finish drawing");
    for (uint32_t i = 0; i < picture_count; i++) {
        vkDestroyImageView(vulkan.device, pictures[i].view, NULL);
        vkDestroySemaphore(vulkan.device, pictures[i].drawn, NULL);
    }
    picture_count = 0;
}

static void take_pictures(void) {
    VkImage images[MOST_PICTURES];
    uint32_t count = MOST_PICTURES;
    vulkan_check(vkGetSwapchainImagesKHR(vulkan.device, chain, &count, images), "list the window's pictures");
    for (uint32_t i = 0; i < count; i++) {
        pictures[i] = (WindowPicture){.image = images[i], .number = i};
        VkImageViewCreateInfo view = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = images[i],
                                      .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = VULKAN_WINDOW_FORMAT,
                                      .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        vulkan_check(vkCreateImageView(vulkan.device, &view, NULL, &pictures[i].view), "open a picture of the window");
        VkSemaphoreCreateInfo semaphore = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        vulkan_check(vkCreateSemaphore(vulkan.device, &semaphore, NULL, &pictures[i].drawn), "make a semaphore");
    }
    picture_count = count;
}

void vulkan_window_set_vsync(VSync way, bool late) {
    (void)late;                              // Vulkan's own way for VSYNC_ADAPTIVE sees that itself
    out_of_date |= way != vsync;
    vsync = way;
}

// The first way the card has of those that do what is asked for. FIFO waits for the refresh, and every card has it.
static VkPresentModeKHR way_to_show(void) {
    static const VkPresentModeKHR wanted[][2] = {[VSYNC_OFF] = {VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR},
                                                 [VSYNC_ON] = {VK_PRESENT_MODE_FIFO_KHR, VK_PRESENT_MODE_FIFO_KHR},
                                                 [VSYNC_ADAPTIVE] = {VK_PRESENT_MODE_FIFO_RELAXED_KHR, VK_PRESENT_MODE_FIFO_KHR}};
    VkPresentModeKHR modes[16];
    uint32_t count = COUNT(modes);
    VkResult result = vkGetPhysicalDeviceSurfacePresentModesKHR(vulkan.card, vulkan.surface, &count, modes);
    if (result != VK_INCOMPLETE)
        vulkan_check(result, "ask how the window can show pictures");
    for (int i = 0; i < 2; i++)
        for (uint32_t k = 0; k < count; k++)
            if (modes[k] == wanted[vsync][i])
                return modes[k];
    log_line("this graphics card always waits for the screen's refresh: vsync stays on");
    return VK_PRESENT_MODE_FIFO_KHR;
}

// New pictures for the window's present size. False when it has none, as when it is minimised.
static bool make_chain(void) {
    VkSurfaceCapabilitiesKHR can;
    vulkan_check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vulkan.card, vulkan.surface, &can), "ask about the window");
    size = can.currentExtent;
    if (size.width == UINT32_MAX) {          // the system lets the pictures decide
        int32_t width, height;
        window_size(&width, &height);
        size = (VkExtent2D){(uint32_t)width, (uint32_t)height};
    }
    if (size.width == 0 || size.height == 0)
        return false;
    uint32_t count = can.minImageCount + 1;
    if (can.maxImageCount && count > can.maxImageCount)
        count = can.maxImageCount;
    VkSwapchainCreateInfoKHR settings = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR, .surface = vulkan.surface, .minImageCount = count,
        .imageFormat = VULKAN_WINDOW_FORMAT, .imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, .imageExtent = size,
        .imageArrayLayers = 1, .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, .preTransform = can.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, .presentMode = way_to_show(), .clipped = VK_TRUE,
        .oldSwapchain = chain,
    };
    VkSwapchainKHR old = chain;
    forget_pictures();
    vulkan_check(vkCreateSwapchainKHR(vulkan.device, &settings, NULL, &chain), "make the window's pictures");
    if (old)
        vkDestroySwapchainKHR(vulkan.device, old, NULL);
    take_pictures();
    out_of_date = false;
    return true;
}

bool vulkan_window_next(VkSemaphore ready, WindowPicture *picture, int32_t *width, int32_t *height) {
    window_size(width, height);
    if (size.width != (uint32_t)*width || size.height != (uint32_t)*height)
        out_of_date = true;
    uint32_t number = 0;
    VkResult result = VK_ERROR_OUT_OF_DATE_KHR;
    for (int tries = 0; result == VK_ERROR_OUT_OF_DATE_KHR; tries++) {
        if (tries == 3 || (out_of_date && !make_chain()))
            return false;           // the window is changing under us; the next refresh tries again
        result = vkAcquireNextImageKHR(vulkan.device, chain, UINT64_MAX, ready, VK_NULL_HANDLE, &number);
        out_of_date = result != VK_SUCCESS;
    }
    if (result != VK_SUBOPTIMAL_KHR)
        vulkan_check(result, "get the window's next picture");
    *picture = pictures[number];
    *width = (int32_t)size.width;
    *height = (int32_t)size.height;
    return true;
}

void vulkan_window_show(const WindowPicture *picture) {
    VkPresentInfoKHR present = {.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .waitSemaphoreCount = 1, .pWaitSemaphores = &picture->drawn,
                                .swapchainCount = 1, .pSwapchains = &chain, .pImageIndices = &picture->number};
    VkResult result = vkQueuePresentKHR(vulkan.queue, &present);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
        out_of_date = true;
    else
        vulkan_check(result, "show a picture");
}
