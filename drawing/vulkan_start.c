#include "../platform/library.h"
#include "../platform/port.h"
#include "../platform/settings.h"
#include "../platform/window.h"
#include "vulkan.h"

#include <stdlib.h>
#include <string.h>

VulkanCard vulkan;
const VkFormat VULKAN_DEPTH_FORMAT = VK_FORMAT_D32_SFLOAT;       // every desktop driver has it
#define X(name) PFN_##name name;
VULKAN_CALLS(X)
#undef X

static PFN_vkGetInstanceProcAddr find;
static VkInstance instance;
static uint32_t asked_for;               // the newest Vulkan that the program may use

void vulkan_check(VkResult result, const char *what) {
    if (result != VK_SUCCESS)
        stop_program("Vulkan could not %s (its error %d)", what, result);
}

#define FIND_INSTANCE(name) name = (PFN_##name)find(instance, #name);
#define FIND_DEVICE(name)                                                                                                        \
    name = (PFN_##name)vkGetDeviceProcAddr(vulkan.device, #name);                                                                \
    if (!name)                                                                                                                   \
        stop_program("this computer's Vulkan has no %s", #name);

static bool make_instance(bool with_window) {
    static const char *const files[] = {
#ifdef _WIN32
        "vulkan-1.dll",
#else
        "libvulkan.so.1",
#endif
        NULL,
    };
    void *library = library_open(files);
    find = library ? (PFN_vkGetInstanceProcAddr)library_find(library, "vkGetInstanceProcAddr") : NULL;
    if (!find) {
        log_line("graphics: this computer has no Vulkan");
        return false;
    }
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)find(NULL, "vkCreateInstance");
    // A Vulkan of the first kind has no way to ask for its version, and does not start for a program that wants a newer one.
    asked_for = find(NULL, "vkEnumerateInstanceVersion") && !settings.older_graphics ? VK_API_VERSION_1_3 : VK_API_VERSION_1_0;
    VkApplicationInfo program = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "OpenOutbreak",
                                 .apiVersion = asked_for};
    VkInstanceCreateInfo wanted = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &program};
    if (with_window)
        wanted.ppEnabledExtensionNames = window_vulkan_extensions(&wanted.enabledExtensionCount);
    VkResult result = create(&wanted, NULL, &instance);
    if (result != VK_SUCCESS) {
        log_line("graphics: Vulkan does not start (its error %d)", result);
        return false;
    }
    VULKAN_INSTANCE_CALLS(FIND_INSTANCE)
    VULKAN_INSTANCE_NEWER_CALLS(FIND_INSTANCE)
    VULKAN_INSTANCE_WINDOW_CALLS(FIND_INSTANCE)
    return true;
}

// The first kind of work queue that can both draw and, with a window, show; -1 for none.
static int64_t queue_family(VkPhysicalDevice card) {
    VkQueueFamilyProperties families[32];
    uint32_t count = COUNT(families);
    vkGetPhysicalDeviceQueueFamilyProperties(card, &count, families);
    for (uint32_t i = 0; i < count; i++) {
        VkBool32 shows = VK_TRUE;
        if (vulkan.surface)
            vulkan_check(vkGetPhysicalDeviceSurfaceSupportKHR(card, i, vulkan.surface, &shows), "ask a card about the window");
        if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT && shows)
            return i;
    }
    return -1;
}

// The Vulkan that can be used with a card: the older of what the program asked for and what the card's driver has.
static uint32_t version_with(const VkPhysicalDeviceProperties *what) { return what->apiVersion < asked_for ? what->apiVersion : asked_for; }

static bool has_extension(VkPhysicalDevice card, const char *name) {
    uint32_t count = 0;
    vulkan_check(vkEnumerateDeviceExtensionProperties(card, NULL, &count, NULL), "count a card's extensions");
    VkExtensionProperties *all = calloc(count + 1, sizeof *all);
    if (!all)
        stop_program("no memory for the list of a card's extensions");
    VkResult result = vkEnumerateDeviceExtensionProperties(card, NULL, &count, all);
    bool found = false;
    for (uint32_t i = 0; i < count && result == VK_SUCCESS; i++)
        found |= strcmp(all[i].extensionName, name) == 0;
    free(all);
    return found;
}

// Whether the card can be drawn on as Vulkan 1.3 does it. If not, vulkan_older.c does.
static bool is_new(VkPhysicalDevice card, const VkPhysicalDeviceProperties *what) {
    VkPhysicalDeviceVulkan13Features has = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    VkPhysicalDeviceFeatures2 features = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &has};
    if (version_with(what) < VK_API_VERSION_1_3)
        return false;
    vkGetPhysicalDeviceFeatures2(card, &features);
    return has.dynamicRendering && has.synchronization2;
}

// What every card must have, new or old. Null, or what is missing.
static const char *missing(VkPhysicalDevice card, const VkPhysicalDeviceProperties *what) {
    VkFormatProperties depth;
    vkGetPhysicalDeviceFormatProperties(card, VULKAN_DEPTH_FORMAT, &depth);
    if (!(depth.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))
        return "depth in 32 bits";
    // It allows a viewport that counts upwards, which begin_target of vulkan.c uses. Vulkan 1.1 has it built in.
    if (version_with(what) < VK_API_VERSION_1_1 && !has_extension(card, VK_KHR_MAINTENANCE1_EXTENSION_NAME))
        return VK_KHR_MAINTENANCE1_EXTENSION_NAME;
    if (queue_family(card) < 0)
        return vulkan.surface ? "a way to draw in this window" : "a way to draw";
    if (vulkan.surface && !has_extension(card, VK_KHR_SWAPCHAIN_EXTENSION_NAME))
        return VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    if (vulkan.surface && !vulkan_window_takes(card))
        return "the window's colour format";
    return NULL;
}

// Which of two cards is the better one: a card of its own before one inside the processor, and that before a driver that only imitates one.
// Of the same kind the newer Vulkan counts, then the larger memory.
static uint64_t worth(VkPhysicalDevice card, const VkPhysicalDeviceProperties *what) {
    static const uint8_t kinds[] = {[VK_PHYSICAL_DEVICE_TYPE_CPU] = 0, [VK_PHYSICAL_DEVICE_TYPE_OTHER] = 1, [VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU] = 2,
                                    [VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU] = 3, [VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU] = 4};
    enum { KIND_AT = 60, NEW_AT = 59 };          // no card has 2^59 bytes
    VkPhysicalDeviceMemoryProperties memory;
    uint64_t own = 0;
    vkGetPhysicalDeviceMemoryProperties(card, &memory);
    for (uint32_t i = 0; i < memory.memoryHeapCount; i++)
        if (memory.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT && memory.memoryHeaps[i].size > own)
            own = memory.memoryHeaps[i].size;
    return (uint64_t)(what->deviceType < COUNT(kinds) ? kinds[what->deviceType] : 0) << KIND_AT | (uint64_t)is_new(card, what) << NEW_AT | own;
}

static bool open_card(VkPhysicalDevice card, const VkPhysicalDeviceProperties *what) {
    const char *extensions[2];
    uint32_t extension_count = 0;
    const float first = 1;
    vulkan.card = card;
    vulkan.older = !is_new(card, what);
    vulkan.queue_family = (uint32_t)queue_family(card);
    VkDeviceQueueCreateInfo queue = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = vulkan.queue_family,
                                     .queueCount = 1, .pQueuePriorities = &first};
    VkPhysicalDeviceVulkan13Features wanted = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
                                               .dynamicRendering = VK_TRUE, .synchronization2 = VK_TRUE};
    VkPhysicalDeviceFeatures has;
    vkGetPhysicalDeviceFeatures(card, &has);
    const VkPhysicalDeviceFeatures used = {.sampleRateShading = has.sampleRateShading, .samplerAnisotropy = has.samplerAnisotropy};
    vulkan.sample_shading = used.sampleRateShading;
    vulkan.most_looks = used.samplerAnisotropy ? what->limits.maxSamplerAnisotropy : 1;
    if (vulkan.surface)
        extensions[extension_count++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    if (version_with(what) < VK_API_VERSION_1_1)
        extensions[extension_count++] = VK_KHR_MAINTENANCE1_EXTENSION_NAME;
    VkDeviceCreateInfo opened = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = vulkan.older ? NULL : &wanted, .pEnabledFeatures = &used,
                                   .queueCreateInfoCount = 1, .pQueueCreateInfos = &queue, .enabledExtensionCount = extension_count,
                                   .ppEnabledExtensionNames = extensions};
    VkResult result = vkCreateDevice(card, &opened, NULL, &vulkan.device);
    if (result != VK_SUCCESS) {
        log_line("graphics: %s does not open (its error %d)", what->deviceName, result);
        return false;
    }
    VULKAN_DEVICE_CALLS(FIND_DEVICE)
    if (vulkan.older) {
        VULKAN_DEVICE_OLDER_CALLS(FIND_DEVICE)
        vulkan_older_start();
    } else {
        VULKAN_DEVICE_NEWER_CALLS(FIND_DEVICE)
    }
    if (vulkan.surface) {
        VULKAN_DEVICE_WINDOW_CALLS(FIND_DEVICE)
    }
    vkGetDeviceQueue(vulkan.device, vulkan.queue_family, 0, &vulkan.queue);
    vkGetPhysicalDeviceMemoryProperties(card, &vulkan.memory);
    log_line("graphics: Vulkan %u.%u on %s%s", VK_API_VERSION_MAJOR(what->apiVersion), VK_API_VERSION_MINOR(what->apiVersion), what->deviceName,
             vulkan.older ? ", with the calls of 1.0" : "");
    return true;
}

// Opens the best card that can do it. When one does not open, the next one is tried.
static bool choose_card(void) {
    enum { MOST_CARDS = 16 };
    VkPhysicalDevice cards[MOST_CARDS];
    uint32_t count = MOST_CARDS;
    uint64_t worths[MOST_CARDS] = {0};           // 0: not this one. A card that can be used has some memory, so it has more
    VkPhysicalDeviceProperties what[MOST_CARDS];
    VkResult result = vkEnumeratePhysicalDevices(instance, &count, cards);
    if (result != VK_SUCCESS && result != VK_INCOMPLETE)
        count = 0;
    for (uint32_t i = 0; i < count; i++) {
        vkGetPhysicalDeviceProperties(cards[i], &what[i]);
        const char *lacks = missing(cards[i], &what[i]);
        if (lacks)
            log_line("graphics: %s cannot be used, it has not got %s", what[i].deviceName, lacks);
        else
            worths[i] = worth(cards[i], &what[i]);
    }
    for (;;) {
        uint32_t best = 0;
        for (uint32_t i = 1; i < count; i++)
            if (worths[i] > worths[best])
                best = i;
        if (!count || !worths[best])
            break;
        if (open_card(cards[best], &what[best]))
            return true;
        worths[best] = 0;
    }
    log_line("graphics: none of this computer's %u graphics cards can be used", count);
    return false;
}

bool vulkan_start(bool with_window) {
    if (!make_instance(with_window))
        return false;
    if (with_window && !window_vulkan_surface(instance, &vulkan.surface)) {
        log_line("graphics: the window has no place for Vulkan to draw");
        return false;
    }
    return choose_card();
}
