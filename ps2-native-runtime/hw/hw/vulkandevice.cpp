// The hardware renderer's Vulkan device, steps V2 and V3 (vulkandevice.h, docs/vulkan.md): start-up, the command buffer ring,
// device memory, targets and the V1 reads. Everything here is written from the Vulkan specification and headers.
#include "vulkandevice.h"

#include "vulkanshaders.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace NativeGraphics
{
namespace
{
constexpr const char* ValidationLayer = "VK_LAYER_KHRONOS_validation";
constexpr VkFormat TargetFormat = VK_FORMAT_R8G8B8A8_UNORM;
// A depth target holds the GS's depth value itself (up to 32 bits), as Metal's does
constexpr VkFormat DepthFormat = VK_FORMAT_R32_UINT;
// What a target is used for: drawn into (V3), sampled, written and read by the conversions' shaders, copied and read back
constexpr VkImageUsageFlags TargetUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                                          VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                                          VK_IMAGE_USAGE_TRANSFER_DST_BIT;
// The device memory blocks the allocator cuts up
constexpr VkDeviceSize MemoryBlockSize = 32ull * 1024 * 1024;
// The staging buffer's first size
constexpr VkDeviceSize FirstStagingSize = 2ull * 1024 * 1024;
// A command buffer is sent to the GPU when this much has been recorded into it (operations: barriers and dispatches) or staged
constexpr u32 MaxOperations = 128;
constexpr VkDeviceSize MaxStagedBytes = 32ull * 1024 * 1024;

std::atomic<u32> g_validationMessages{0};

// The layer's own messages (types VALIDATION and PERFORMANCE) are counted, and the test fails on any. GENERAL ones come from the
// loader and the drivers (this VM's Imagination ICD can't find a device and says so on every start): they are printed, and
// not counted, because they say nothing about this code's use of Vulkan
VKAPI_ATTR VkBool32 VKAPI_CALL ValidationMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT type,
                                                 const VkDebugUtilsMessengerCallbackDataEXT* data, void*)
{
    if ((severity & (VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)) != 0)
    {
        const bool counted =
            (type & (VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT)) != 0;
        if (counted)
        {
            g_validationMessages++;
        }
        std::fprintf(stderr, "graphics: Vulkan %s %s%s: [%s] %s\n", counted ? "validation" : "loader or driver",
                     (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0 ? "error" : "warning",
                     counted ? "" : " (not counted)", data->pMessageIdName != nullptr ? data->pMessageIdName : "",
                     data->pMessage != nullptr ? data->pMessage : "");
    }
    return VK_FALSE;
}

const char* DeviceTypeName(VkPhysicalDeviceType type)
{
    switch (type)
    {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return "discrete GPU";
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return "integrated GPU";
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return "virtual GPU";
    case VK_PHYSICAL_DEVICE_TYPE_CPU: return "software (CPU)";
    default: return "other";
    }
}

// Discrete first, then integrated, virtual, software (llvmpipe: accepted when it is all there is)
int DeviceRank(VkPhysicalDeviceType type)
{
    switch (type)
    {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 4;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 3;
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return 2;
    case VK_PHYSICAL_DEVICE_TYPE_CPU: return 1;
    default: return 0;
    }
}

bool Has(const std::vector<std::string>& names, const char* name)
{
    return std::find(names.begin(), names.end(), name) != names.end();
}

bool ValidationWanted()
{
    const char* value = std::getenv("PS2_VULKAN_VALIDATION");
    return value != nullptr && std::strcmp(value, "1") == 0;
}
}

const char* VulkanDevice::BlendPathName(BlendPath path)
{
    switch (path)
    {
    case BlendPath::PixelInterlock: return "fragment shader pixel interlock";
    case BlendPath::RasterizationOrder: return "rasterization order attachment access";
    default: return "a copy of the target";
    }
}

u32 VulkanDevice::ValidationMessages() { return g_validationMessages.load(); }

VulkanDevice::~VulkanDevice() { Destroy(); }

bool VulkanDevice::Check(VkResult result, const char* what)
{
    if (result != VK_SUCCESS)
    {
        std::fprintf(stderr, "graphics: Vulkan: %s failed (VkResult %d)\n", what, static_cast<int>(result));
        return false;
    }
    return true;
}

// ---- Start-up

bool VulkanDevice::LoadLibrary()
{
    PFN_vkGetInstanceProcAddr get = nullptr;
    // SDL's own load when its video is up (the window's surface in step V4 is made with the same library); else the loader
    // is opened by name, which needs no video (the tests, the probe before a window)
    if (SDL_WasInit(SDL_INIT_VIDEO) != 0)
    {
        if (SDL_Vulkan_LoadLibrary(nullptr))
        {
            sdlLibrary_ = true;
            get = reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
        }
        else
        {
            std::fprintf(stderr, "graphics: Vulkan: SDL's video driver has no Vulkan (%s): opening the loader by name\n",
                         SDL_GetError());
        }
    }
    if (get == nullptr)
    {
#if defined(_WIN32)
        const char* names[] = {"vulkan-1.dll"};
#elif defined(__APPLE__)
        const char* names[] = {"libvulkan.1.dylib", "libvulkan.dylib", "libMoltenVK.dylib"};
#else
        const char* names[] = {"libvulkan.so.1", "libvulkan.so"};
#endif
        for (const char* name : names)
        {
            SDL_SharedObject* library = SDL_LoadObject(name);
            if (library == nullptr)
            {
                continue;
            }
            get = reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_LoadFunction(library, "vkGetInstanceProcAddr"));
            if (get != nullptr)
            {
                library_ = library;
                break;
            }
            SDL_UnloadObject(library);
        }
    }
    if (get == nullptr)
    {
        skipReason_ = "no Vulkan loader (libvulkan) on this machine";
        return false;
    }

    fn_.vkGetInstanceProcAddr = get;
#define X(name) fn_.name = reinterpret_cast<PFN_##name>(get(VK_NULL_HANDLE, #name));
    PS2_VK_GLOBAL_FUNCTIONS(X)
#undef X
    // vkEnumerateInstanceVersion is there from Vulkan 1.1's loader; without it the loader is 1.0 (and too old)
    if (fn_.vkEnumerateInstanceVersion == nullptr || fn_.vkCreateInstance == nullptr ||
        fn_.vkEnumerateInstanceExtensionProperties == nullptr || fn_.vkEnumerateInstanceLayerProperties == nullptr)
    {
        skipReason_ = "the Vulkan loader is older than 1.1";
        return false;
    }
    return true;
}

bool VulkanDevice::MakeInstance()
{
    u32 version = 0;
    if (!Check(fn_.vkEnumerateInstanceVersion(&version), "vkEnumerateInstanceVersion"))
    {
        return false;
    }
    if (version < VK_API_VERSION_1_3)
    {
        skipReason_ = "the Vulkan loader is older than 1.3";
        return false;
    }

    std::vector<const char*> layers;
    std::vector<const char*> extensions;
    validation_ = ValidationWanted();
    VkValidationFeatureEnableEXT enables[] = {VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT};
    VkValidationFeaturesEXT features{};
    features.sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT;
    features.enabledValidationFeatureCount = 1;
    features.pEnabledValidationFeatures = enables;
    VkDebugUtilsMessengerCreateInfoEXT messenger{};
    messenger.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    messenger.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    messenger.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    messenger.pfnUserCallback = ValidationMessage;

    if (validation_)
    {
        // Asked for, so missing is a failure and not a quiet run without it: the tests' "clean" counts for something
        u32 count = 0;
        std::vector<VkLayerProperties> available;
        if (fn_.vkEnumerateInstanceLayerProperties(&count, nullptr) == VK_SUCCESS)
        {
            available.resize(count);
            fn_.vkEnumerateInstanceLayerProperties(&count, available.data());
        }
        std::vector<std::string> layerNames;
        for (const auto& layer : available)
        {
            layerNames.push_back(layer.layerName);
        }
        // VK_EXT_debug_utils is the loader's own; VK_EXT_validation_features is the validation layer's, listed only when that
        // layer is asked for it by name
        std::vector<std::string> extensionNames;
        if (Has(layerNames, ValidationLayer))
        {
            for (const char* layerName : {static_cast<const char*>(nullptr), ValidationLayer})
            {
                count = 0;
                std::vector<VkExtensionProperties> list;
                if (fn_.vkEnumerateInstanceExtensionProperties(layerName, &count, nullptr) == VK_SUCCESS)
                {
                    list.resize(count);
                    fn_.vkEnumerateInstanceExtensionProperties(layerName, &count, list.data());
                }
                for (const auto& extension : list)
                {
                    extensionNames.push_back(extension.extensionName);
                }
            }
        }
        if (!Has(layerNames, ValidationLayer) || !Has(extensionNames, VK_EXT_DEBUG_UTILS_EXTENSION_NAME) ||
            !Has(extensionNames, VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME))
        {
            std::fprintf(stderr,
                         "graphics: Vulkan: PS2_VULKAN_VALIDATION=1 but %s (with %s and %s) isn't installed: not starting\n",
                         ValidationLayer, VK_EXT_DEBUG_UTILS_EXTENSION_NAME, VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);
            return false;
        }
        layers.push_back(ValidationLayer);
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        extensions.push_back(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);
        // The messenger and the features are in the instance's own create info too, so what the layer says while the instance
        // is made and let go of is heard
        messenger.pNext = &features;
    }

    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "OpenOutbreak";
    app.pEngineName = "ps2-native-runtime";
    app.apiVersion = VK_API_VERSION_1_3;

    VkInstanceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    info.pNext = validation_ ? &messenger : nullptr;
    info.pApplicationInfo = &app;
    info.enabledLayerCount = static_cast<u32>(layers.size());
    info.ppEnabledLayerNames = layers.data();
    info.enabledExtensionCount = static_cast<u32>(extensions.size());
    info.ppEnabledExtensionNames = extensions.data();
    const VkResult made = fn_.vkCreateInstance(&info, nullptr, &instance_);
    if (made == VK_ERROR_INCOMPATIBLE_DRIVER)
    {
        skipReason_ = "no Vulkan driver (VK_ERROR_INCOMPATIBLE_DRIVER)";
        return false;
    }
    if (!Check(made, "vkCreateInstance"))
    {
        return false;
    }

#define X(name) fn_.name = reinterpret_cast<PFN_##name>(fn_.vkGetInstanceProcAddr(instance_, #name));
    PS2_VK_INSTANCE_FUNCTIONS(X)
    if (validation_)
    {
        PS2_VK_DEBUG_FUNCTIONS(X)
    }
#undef X
    if (validation_)
    {
        messenger.pNext = nullptr;
        if (!Check(fn_.vkCreateDebugUtilsMessengerEXT(instance_, &messenger, nullptr, &messenger_), "vkCreateDebugUtilsMessengerEXT"))
        {
            return false;
        }
        std::fprintf(stderr, "graphics: Vulkan: validation layer and synchronisation validation on\n");
    }
    return true;
}

bool VulkanDevice::ChoosePhysicalDevice()
{
    u32 count = 0;
    if (!Check(fn_.vkEnumeratePhysicalDevices(instance_, &count, nullptr), "vkEnumeratePhysicalDevices"))
    {
        return false;
    }
    std::vector<VkPhysicalDevice> devices(count);
    if (count != 0 && !Check(fn_.vkEnumeratePhysicalDevices(instance_, &count, devices.data()), "vkEnumeratePhysicalDevices"))
    {
        return false;
    }
    if (count == 0)
    {
        skipReason_ = "Vulkan has no device here";
        return false;
    }

    int bestRank = -1;
    for (u32 i = 0; i < count; i++)
    {
        VkPhysicalDeviceProperties properties{};
        fn_.vkGetPhysicalDeviceProperties(devices[i], &properties);
        const char* why = nullptr;

        VkPhysicalDeviceVulkan13Features features13{};
        features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        VkPhysicalDeviceFeatures2 features{};
        features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        if (properties.apiVersion >= VK_API_VERSION_1_3)
        {
            features.pNext = &features13;
            fn_.vkGetPhysicalDeviceFeatures2(devices[i], &features);
        }
        // The draw writes the targets from the fragment shader (storage images) with no render pass attachments (dynamic
        // rendering); without them the device still does everything else, but ReadsDestination() says no
        const bool drawFeatures = features13.dynamicRendering == VK_TRUE && features.features.fragmentStoresAndAtomics == VK_TRUE;

        u32 families = 0;
        fn_.vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &families, nullptr);
        std::vector<VkQueueFamilyProperties> family(families);
        fn_.vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &families, family.data());
        u32 graphics = families;
        for (u32 f = 0; f < families; f++)
        {
            if ((family[f].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0)
            {
                graphics = f;
                break;
            }
        }
        const u32 timestampBits = graphics < families ? family[graphics].timestampValidBits : 0;

        // Both target formats are drawn into, sampled, written by compute shaders and copied
        constexpr VkFormatFeatureFlags needed = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
                                                VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT | VK_FORMAT_FEATURE_TRANSFER_SRC_BIT |
                                                VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
        bool formatsOk = true;
        for (const VkFormat wanted : {TargetFormat, DepthFormat})
        {
            VkFormatProperties format{};
            fn_.vkGetPhysicalDeviceFormatProperties(devices[i], wanted, &format);
            formatsOk = formatsOk && (format.optimalTilingFeatures & needed) == needed;
        }
        // The compute shaders work in groups of 256, and GS memory's copy is one 4 MB storage buffer
        const VkPhysicalDeviceLimits& limits = properties.limits;
        const bool computeOk = limits.maxComputeWorkGroupInvocations >= 256 && limits.maxComputeWorkGroupSize[0] >= 256 &&
                               limits.maxStorageBufferRange >= Gs::LocalMemoryBytes && limits.maxUniformBufferRange >= 256 &&
                               limits.maxComputeWorkGroupCount[0] >= 4096;

        if (properties.apiVersion < VK_API_VERSION_1_3)
        {
            why = "Vulkan older than 1.3";
        }
        else if (features13.synchronization2 != VK_TRUE)
        {
            why = "no synchronization2";
        }
        else if (graphics == families)
        {
            why = "no graphics queue";
        }
        else if (!formatsOk)
        {
            why = "RGBA8 and R32 uint targets not supported";
        }
        else if (!computeOk)
        {
            why = "compute limits too small";
        }

        std::fprintf(stderr, "graphics: Vulkan: device %u: %s (%s, Vulkan %u.%u.%u): %s\n", i, properties.deviceName,
                     DeviceTypeName(properties.deviceType), VK_API_VERSION_MAJOR(properties.apiVersion),
                     VK_API_VERSION_MINOR(properties.apiVersion), VK_API_VERSION_PATCH(properties.apiVersion),
                     why != nullptr ? why : "usable");
        if (why == nullptr && DeviceRank(properties.deviceType) > bestRank)
        {
            bestRank = DeviceRank(properties.deviceType);
            physical_ = devices[i];
            queueFamily_ = graphics;
            deviceName_ = properties.deviceName;
            // A target is drawn into with no attachments, so the framebuffer's limits apply too
            maxImageSize_ = std::min({properties.limits.maxImageDimension2D, properties.limits.maxFramebufferWidth,
                                      properties.limits.maxFramebufferHeight});
            fragmentStores_ = drawFeatures;
            timestampBits_ = timestampBits;
            timestampPeriod_ = properties.limits.timestampPeriod;
            // Staged data goes at offsets the device accepts for a uniform and a storage buffer
            stagingAlignment_ = std::max<VkDeviceSize>({256, limits.minUniformBufferOffsetAlignment, limits.minStorageBufferOffsetAlignment});
        }
    }

    if (physical_ == VK_NULL_HANDLE)
    {
        skipReason_ = "no Vulkan device can do it (needs Vulkan 1.3 with synchronization2 and a graphics queue)";
        return false;
    }
    fn_.vkGetPhysicalDeviceMemoryProperties(physical_, &memory_);
    std::fprintf(stderr, "graphics: Vulkan: using %s\n", deviceName_.c_str());
    return true;
}

// Which of the blending paths the device could take (docs/vulkan.md); the pixel interlock's is the one turned on, in
// MakeLogicalDevice
void VulkanDevice::QueryBlending(const std::vector<std::string>& extensions)
{
    const bool interlockExtension = Has(extensions, VK_EXT_FRAGMENT_SHADER_INTERLOCK_EXTENSION_NAME);
    const bool orderExtension = Has(extensions, VK_EXT_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_EXTENSION_NAME) ||
                                Has(extensions, VK_ARM_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_EXTENSION_NAME);

    VkPhysicalDeviceFragmentShaderInterlockFeaturesEXT interlock{};
    interlock.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT;
    VkPhysicalDeviceRasterizationOrderAttachmentAccessFeaturesEXT order{};
    order.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_FEATURES_EXT;
    // Only the structures of extensions the device lists go in the chain
    void* chain = nullptr;
    if (interlockExtension)
    {
        interlock.pNext = chain;
        chain = &interlock;
    }
    if (orderExtension)
    {
        order.pNext = chain;
        chain = &order;
    }
    VkPhysicalDeviceFeatures2 features{};
    features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    features.pNext = chain;
    fn_.vkGetPhysicalDeviceFeatures2(physical_, &features);

    pixelInterlock_ = interlockExtension && interlock.fragmentShaderPixelInterlock == VK_TRUE;
    rasterizationOrder_ = orderExtension && order.rasterizationOrderColorAttachmentAccess == VK_TRUE;
    dualSource_ = features.features.dualSrcBlend == VK_TRUE;
    blendPath_ = pixelInterlock_ ? BlendPath::PixelInterlock
                                 : rasterizationOrder_ ? BlendPath::RasterizationOrder : BlendPath::CopyOfTarget;
    std::fprintf(stderr,
                 "graphics: Vulkan: blending: pixel interlock %s, rasterization order attachment access %s, dual-source %s: "
                 "the path is %s\n",
                 pixelInterlock_ ? "yes" : "no", rasterizationOrder_ ? "yes" : "no", dualSource_ ? "yes" : "no",
                 BlendPathName(blendPath_));
}

bool VulkanDevice::MakeLogicalDevice()
{
    u32 count = 0;
    fn_.vkEnumerateDeviceExtensionProperties(physical_, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> list(count);
    fn_.vkEnumerateDeviceExtensionProperties(physical_, nullptr, &count, list.data());
    std::vector<std::string> extensions;
    for (const auto& extension : list)
    {
        extensions.push_back(extension.extensionName);
    }
    QueryBlending(extensions);
    // The draw goes through the pixel interlock: the one blending path built (the others are step V5)
    drawReady_ = pixelInterlock_ && fragmentStores_;
    if (renderer_ && !drawReady_)
    {
        skipReason_ = !pixelInterlock_ ? "the GPU has no fragment shader pixel interlock, the one blending path built (the fallback paths are step V5)"
                                       : "the GPU can't write its targets from a fragment shader";
        std::fprintf(stderr, "graphics: Vulkan: %s: not used for drawing\n", skipReason_.c_str());
        return false;
    }

    const f32 priority = 1.0f;
    VkDeviceQueueCreateInfo queue{};
    queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue.queueFamilyIndex = queueFamily_;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;

    VkPhysicalDeviceFragmentShaderInterlockFeaturesEXT interlock{};
    interlock.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT;
    interlock.fragmentShaderPixelInterlock = VK_TRUE;
    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.synchronization2 = VK_TRUE;
    features13.dynamicRendering = drawReady_ ? VK_TRUE : VK_FALSE;
    features13.pNext = drawReady_ ? static_cast<void*>(&interlock) : nullptr;
    VkPhysicalDeviceFeatures2 features2{};
    features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    features2.features.fragmentStoresAndAtomics = drawReady_ ? VK_TRUE : VK_FALSE;
    features2.pNext = &features13;
    const char* enabledExtensions[] = {VK_EXT_FRAGMENT_SHADER_INTERLOCK_EXTENSION_NAME};
    VkDeviceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    info.pNext = &features2;
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queue;
    info.enabledExtensionCount = drawReady_ ? 1 : 0;
    info.ppEnabledExtensionNames = enabledExtensions;
    if (!Check(fn_.vkCreateDevice(physical_, &info, nullptr, &device_), "vkCreateDevice"))
    {
        return false;
    }

    const bool loaded = [&] {
#define X(name)                                                                              \
    fn_.name = reinterpret_cast<PFN_##name>(fn_.vkGetDeviceProcAddr(device_, #name));        \
    if (fn_.name == nullptr)                                                                 \
    {                                                                                        \
        std::fprintf(stderr, "graphics: Vulkan: the driver has no %s\n", #name);             \
        return false;                                                                        \
    }
        PS2_VK_DEVICE_FUNCTIONS(X)
#undef X
        return true;
    }();
    if (!loaded)
    {
        return false;
    }
    fn_.vkGetDeviceQueue(device_, queueFamily_, 0, &queue_);
    return true;
}

bool VulkanDevice::MakeCommands()
{
    VkCommandPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool.queueFamilyIndex = queueFamily_;
    if (!Check(fn_.vkCreateCommandPool(device_, &pool, nullptr, &pool_), "vkCreateCommandPool"))
    {
        return false;
    }
    for (Slot& slot : slots_)
    {
        VkCommandBufferAllocateInfo allocate{};
        allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocate.commandPool = pool_;
        allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocate.commandBufferCount = 1;
        VkFenceCreateInfo fence{};
        fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        if (!Check(fn_.vkAllocateCommandBuffers(device_, &allocate, &slot.commands), "vkAllocateCommandBuffers") ||
            !Check(fn_.vkCreateFence(device_, &fence, nullptr, &slot.fence), "vkCreateFence"))
        {
            return false;
        }
        if (timestampBits_ != 0 && timestampPeriod_ > 0.0f)
        {
            VkQueryPoolCreateInfo query{};
            query.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
            query.queryType = VK_QUERY_TYPE_TIMESTAMP;
            query.queryCount = 2;
            if (!Check(fn_.vkCreateQueryPool(device_, &query, nullptr, &slot.timestamps), "vkCreateQueryPool"))
            {
                return false;
            }
        }
    }
    barriers_ = std::make_unique<Vk::BarrierTracker>(fn_.vkCmdPipelineBarrier2);

    Vk::MemoryBackend backend;
    backend.allocate = [this](u32 type, VkDeviceSize size, VkDeviceMemory* memory) {
        VkMemoryAllocateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        info.allocationSize = size;
        info.memoryTypeIndex = type;
        return Check(fn_.vkAllocateMemory(device_, &info, nullptr, memory), "vkAllocateMemory");
    };
    backend.release = [this](VkDeviceMemory memory) { fn_.vkFreeMemory(device_, memory, nullptr); };
    backend.map = [this](VkDeviceMemory memory, void** mapped) {
        return Check(fn_.vkMapMemory(device_, memory, 0, VK_WHOLE_SIZE, 0, mapped), "vkMapMemory");
    };
    allocator_ = std::make_unique<Vk::DeviceAllocator>(memory_, std::move(backend), MemoryBlockSize);
    return true;
}

// A compute kernel from the embedded shader of the name: its descriptors are the bindings in order (set 0, binding 0, 1, ...)
bool VulkanDevice::MakeKernel(KernelId id, const char* shader, std::initializer_list<VkDescriptorType> bindings)
{
    const Vk::ShaderBlob* blob = nullptr;
    for (size_t i = 0; i < Vk::ShaderBlobCount; i++)
    {
        if (std::strcmp(Vk::ShaderBlobs[i].name, shader) == 0)
        {
            blob = &Vk::ShaderBlobs[i];
        }
    }
    if (blob == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: the shader %s isn't in this build\n", shader);
        return false;
    }

    std::vector<VkDescriptorSetLayoutBinding> layoutBindings;
    for (const VkDescriptorType type : bindings)
    {
        VkDescriptorSetLayoutBinding binding{};
        binding.binding = static_cast<u32>(layoutBindings.size());
        binding.descriptorType = type;
        binding.descriptorCount = 1;
        binding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        layoutBindings.push_back(binding);
    }
    Kernel& kernel = kernels_[id];
    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<u32>(layoutBindings.size());
    layoutInfo.pBindings = layoutBindings.data();
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = blob->count * sizeof(u32);
    moduleInfo.pCode = blob->words;

    VkShaderModule module = VK_NULL_HANDLE;
    bool ok = Check(fn_.vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &kernel.layout), "vkCreateDescriptorSetLayout");
    if (ok)
    {
        pipelineLayoutInfo.pSetLayouts = &kernel.layout;
        ok = Check(fn_.vkCreatePipelineLayout(device_, &pipelineLayoutInfo, nullptr, &kernel.pipelineLayout), "vkCreatePipelineLayout") &&
             Check(fn_.vkCreateShaderModule(device_, &moduleInfo, nullptr, &module), "vkCreateShaderModule");
    }
    if (ok)
    {
        VkComputePipelineCreateInfo pipeline{};
        pipeline.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        pipeline.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        pipeline.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        pipeline.stage.module = module;
        pipeline.stage.pName = "main";
        pipeline.layout = kernel.pipelineLayout;
        ok = Check(fn_.vkCreateComputePipelines(device_, VK_NULL_HANDLE, 1, &pipeline, nullptr, &kernel.pipeline), shader);
    }
    if (module != VK_NULL_HANDLE)
    {
        fn_.vkDestroyShaderModule(device_, module, nullptr);
    }
    return ok;
}

bool VulkanDevice::MakeKernels()
{
    constexpr VkDescriptorType Storage = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    constexpr VkDescriptorType Uniform = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    constexpr VkDescriptorType Sampled = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    constexpr VkDescriptorType StorageImage = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    return MakeKernel(KernelMemoryFromTarget32, "memory_from_target_0", {Storage, Uniform, Storage, Sampled}) &&
           MakeKernel(KernelMemoryFromTarget16, "memory_from_target_1", {Storage, Uniform, Storage, Sampled}) &&
           MakeKernel(KernelMemoryFromTargetDepth, "memory_from_target_2", {Storage, Uniform, Storage, Sampled}) &&
           MakeKernel(KernelTargetFromMemory32, "target_from_memory_0", {Storage, Uniform, Storage, StorageImage}) &&
           MakeKernel(KernelTargetFromMemory16, "target_from_memory_1", {Storage, Uniform, Storage, StorageImage}) &&
           MakeKernel(KernelTargetFromMemoryDepth, "target_from_memory_2", {Storage, Uniform, Storage, StorageImage}) &&
           MakeKernel(KernelMergeWrites, "merge_writes", {Storage, Uniform, Storage, Storage}) &&
           MakeKernel(KernelDecodeLevel, "decode_level", {Storage, Uniform, Storage, Storage, StorageImage}) &&
           MakeKernel(KernelUpscale, "upscale", {Uniform, Sampled, StorageImage}) &&
           MakeKernel(KernelMipDown, "mip_down", {Sampled, StorageImage}) &&
           MakeKernel(KernelMergeCircuits, "merge_circuits", {Sampled, Sampled, StorageImage, Uniform});
}

bool VulkanDevice::Init()
{
    if (device_ != VK_NULL_HANDLE)
    {
        return true;
    }
    if (!LoadLibrary() || !MakeInstance() || !ChoosePhysicalDevice() || !MakeLogicalDevice() || !MakeCommands() || !MakeKernels() ||
        !MakeDraw())
    {
        const std::string why = skipReason_;
        Destroy();
        skipReason_ = why;
        std::fprintf(stderr, "graphics: Vulkan: not available%s%s\n", why.empty() ? "" : ": ", why.c_str());
        return false;
    }
    return true;
}

void VulkanDevice::Destroy()
{
    if (device_ != VK_NULL_HANDLE)
    {
        // Everything given to the GPU done, then everything let go of destroyed and everything left held
        fn_.vkDeviceWaitIdle(device_);
        recording_ = -1;
        for (Slot& slot : slots_)
        {
            slot.inFlight = false;
        }
        completed_ = serial_;
        Collect();
        // (what waited for the commands that were being recorded when the device went)
        for (Retired& retired : retired_)
        {
            retired.release();
        }
        retired_.clear();
        copies_.clear();
        DestroyDraw();
        while (!images_.empty())
        {
            FreeImage(images_.begin()->first);
        }
        FreeMemoryObjects();
        FreeBuffer(readback_, false, true);
        for (Slot& slot : slots_)
        {
            FreeBuffer(slot.staging, false, true);
            for (const VkDescriptorPool pool : slot.pools)
            {
                fn_.vkDestroyDescriptorPool(device_, pool, nullptr);
            }
            if (slot.fence != VK_NULL_HANDLE)
            {
                fn_.vkDestroyFence(device_, slot.fence, nullptr);
            }
            if (slot.timestamps != VK_NULL_HANDLE)
            {
                fn_.vkDestroyQueryPool(device_, slot.timestamps, nullptr);
            }
        }
        for (Kernel& kernel : kernels_)
        {
            if (kernel.pipeline != VK_NULL_HANDLE)
            {
                fn_.vkDestroyPipeline(device_, kernel.pipeline, nullptr);
            }
            if (kernel.pipelineLayout != VK_NULL_HANDLE)
            {
                fn_.vkDestroyPipelineLayout(device_, kernel.pipelineLayout, nullptr);
            }
            if (kernel.layout != VK_NULL_HANDLE)
            {
                fn_.vkDestroyDescriptorSetLayout(device_, kernel.layout, nullptr);
            }
            kernel = Kernel{};
        }
        if (pool_ != VK_NULL_HANDLE)
        {
            fn_.vkDestroyCommandPool(device_, pool_, nullptr);
        }
        // The memory blocks go with the device that made them
        allocator_.reset();
        fn_.vkDestroyDevice(device_, nullptr);
    }
    if (messenger_ != VK_NULL_HANDLE)
    {
        fn_.vkDestroyDebugUtilsMessengerEXT(instance_, messenger_, nullptr);
    }
    if (instance_ != VK_NULL_HANDLE)
    {
        fn_.vkDestroyInstance(instance_, nullptr);
    }
    if (sdlLibrary_)
    {
        SDL_Vulkan_UnloadLibrary();
    }
    if (library_ != nullptr)
    {
        SDL_UnloadObject(static_cast<SDL_SharedObject*>(library_));
    }
    barriers_.reset();
    allocator_.reset();
    device_ = VK_NULL_HANDLE;
    pool_ = VK_NULL_HANDLE;
    messenger_ = VK_NULL_HANDLE;
    instance_ = VK_NULL_HANDLE;
    physical_ = VK_NULL_HANDLE;
    sdlLibrary_ = false;
    library_ = nullptr;
}

// ---- The ring of command buffers

u32 VulkanDevice::InFlight() const
{
    u32 count = 0;
    for (const Slot& slot : slots_)
    {
        count += slot.inFlight ? 1 : 0;
    }
    return count;
}

// What a destroy must wait for: the commands being recorded (they will be submission serial_ + 1) or, with none open, everything
// submitted so far
u64 VulkanDevice::RetireSerial() const { return recording_ >= 0 ? serial_ + 1 : serial_; }

void VulkanDevice::Retire(std::function<void()> release)
{
    if (RetireSerial() <= completed_)
    {
        release();
        return;
    }
    retired_.push_back({RetireSerial(), std::move(release)});
}

// Look at the fences without waiting: a slot whose fence has signalled is free again, and the submissions every earlier one of
// which has finished let go of what was waiting for them
void VulkanDevice::Collect()
{
    u64 done = serial_;
    for (Slot& slot : slots_)
    {
        if (slot.inFlight && fn_.vkGetFenceStatus(device_, slot.fence) == VK_SUCCESS)
        {
            ReadTimestamps(slot);
            Check(fn_.vkResetFences(device_, 1, &slot.fence), "vkResetFences");
            slot.inFlight = false;
        }
        if (slot.inFlight)
        {
            done = std::min(done, slot.serial - 1);
        }
    }
    completed_ = std::max(completed_, done);

    size_t kept = 0;
    for (size_t i = 0; i < retired_.size(); i++)
    {
        if (retired_[i].serial <= completed_)
        {
            retired_[i].release();
        }
        else
        {
            retired_[kept++] = std::move(retired_[i]);
        }
    }
    retired_.resize(kept);
}

// The two timestamps a slot's buffer wrote, as busy time (its fence has passed)
void VulkanDevice::ReadTimestamps(Slot& slot)
{
    if (!slot.timed)
    {
        return;
    }
    slot.timed = false;
    u64 ticks[2] = {};
    if (fn_.vkGetQueryPoolResults(device_, slot.timestamps, 0, 2, sizeof(ticks), ticks, sizeof(u64), VK_QUERY_RESULT_64_BIT) == VK_SUCCESS)
    {
        // (only the valid bits count: a counter narrower than 64 bits wraps)
        const u64 mask = timestampBits_ >= 64 ? ~0ull : ((1ull << timestampBits_) - 1);
        const u64 busy = ((ticks[1] - ticks[0]) & mask);
        busyNanoseconds_ += static_cast<u64>(static_cast<double>(busy) * static_cast<double>(timestampPeriod_));
    }
}

double VulkanDevice::GpuSeconds() const
{
    if (timestampBits_ == 0 || timestampPeriod_ <= 0.0f)
    {
        return -1.0;
    }
    return static_cast<double>(busyNanoseconds_.load()) * 1e-9;
}

bool VulkanDevice::WaitSlot(Slot& slot)
{
    const bool ok = Check(fn_.vkWaitForFences(device_, 1, &slot.fence, VK_TRUE, UINT64_MAX), "vkWaitForFences") &&
                    Check(fn_.vkResetFences(device_, 1, &slot.fence), "vkResetFences");
    if (ok)
    {
        ReadTimestamps(slot);
    }
    slot.inFlight = false;
    Collect();
    return ok;
}

// The open command buffer, opening the next of the ring when there is none (waiting for its fence first if the GPU still has it)
VkCommandBuffer VulkanDevice::Commands()
{
    if (recording_ >= 0)
    {
        return slots_[recording_].commands;
    }

    Collect();
    Slot& slot = slots_[next_];
    if (slot.inFlight && !WaitSlot(slot))
    {
        return VK_NULL_HANDLE;
    }
    // Its descriptor sets and staging are free again
    for (const VkDescriptorPool pool : slot.pools)
    {
        fn_.vkResetDescriptorPool(device_, pool, 0);
    }
    slot.pool = 0;
    slot.setsInPool = 0;
    slot.stagingUsed = 0;
    slot.operations = 0;

    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (!Check(fn_.vkResetCommandBuffer(slot.commands, 0), "vkResetCommandBuffer") ||
        !Check(fn_.vkBeginCommandBuffer(slot.commands, &begin), "vkBeginCommandBuffer"))
    {
        return VK_NULL_HANDLE;
    }
    if (slot.timestamps != VK_NULL_HANDLE)
    {
        // The buffer's busy time: a timestamp as it starts and one as it ends (GpuSeconds)
        fn_.vkCmdResetQueryPool(slot.commands, slot.timestamps, 0, 2);
        fn_.vkCmdWriteTimestamp2(slot.commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, slot.timestamps, 0);
    }
    recording_ = static_cast<int>(next_);
    next_ = (next_ + 1) % RingSize;
    return slot.commands;
}

// Send the open command buffer to the GPU (no wait)
bool VulkanDevice::Submit()
{
    if (recording_ < 0)
    {
        return true;
    }

    Slot& slot = slots_[recording_];
    recording_ = -1;
    if (slot.timestamps != VK_NULL_HANDLE)
    {
        fn_.vkCmdWriteTimestamp2(slot.commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, slot.timestamps, 1);
        slot.timed = true;
    }
    if (!Check(fn_.vkEndCommandBuffer(slot.commands), "vkEndCommandBuffer"))
    {
        return false;
    }
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &slot.commands;
    if (!Check(fn_.vkQueueSubmit(queue_, 1, &submit, slot.fence), "vkQueueSubmit"))
    {
        return false;
    }
    slot.inFlight = true;
    slot.serial = ++serial_;
    return true;
}

// The open command buffer sent if it is full (called when a public method's work is done, never in the middle of one: the
// staging it uses belongs to its slot)
void VulkanDevice::SubmitIfFull()
{
    if (recording_ >= 0 && (slots_[recording_].operations >= MaxOperations || slots_[recording_].stagingUsed >= MaxStagedBytes))
    {
        Submit();
    }
}

// Everything given to the GPU done
bool VulkanDevice::WaitIdle()
{
    bool ok = Submit();
    for (Slot& slot : slots_)
    {
        if (slot.inFlight)
        {
            ok = WaitSlot(slot) && ok;
        }
    }
    Collect();
    return ok;
}

void VulkanDevice::Finish()
{
    if (device_ != VK_NULL_HANDLE)
    {
        WaitIdle();
    }
}

// ---- Memory and objects

bool VulkanDevice::MakeBuffer(VkDeviceSize size, VkBufferUsageFlags usage, Vk::MemoryUse use, bool tracked, Buffer& buffer)
{
    buffer = Buffer{};
    VkBufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size = size;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (!Check(fn_.vkCreateBuffer(device_, &info, nullptr, &buffer.buffer), "vkCreateBuffer"))
    {
        return false;
    }
    VkMemoryRequirements need{};
    fn_.vkGetBufferMemoryRequirements(device_, buffer.buffer, &need);
    if (!allocator_->Allocate(need, use, false, &buffer.memory) ||
        !Check(fn_.vkBindBufferMemory(device_, buffer.buffer, buffer.memory.memory, buffer.memory.offset), "vkBindBufferMemory"))
    {
        if (buffer.memory.memory != VK_NULL_HANDLE)
        {
            allocator_->Free(buffer.memory);
        }
        fn_.vkDestroyBuffer(device_, buffer.buffer, nullptr);
        buffer = Buffer{};
        return false;
    }
    buffer.size = size;
    buffer.mapped = static_cast<u8*>(buffer.memory.mapped);
    if (tracked)
    {
        barriers_->AddBuffer(buffer.buffer);
    }
    return true;
}

// Let go of a buffer: destroyed now (nothing can be using it) or once the GPU is done with the commands recorded so far
void VulkanDevice::FreeBuffer(Buffer& buffer, bool tracked, bool now)
{
    if (buffer.buffer == VK_NULL_HANDLE)
    {
        return;
    }
    if (tracked)
    {
        barriers_->ForgetBuffer(buffer.buffer);
    }
    const Buffer gone = buffer;
    buffer = Buffer{};
    auto release = [this, gone] {
        fn_.vkDestroyBuffer(device_, gone.buffer, nullptr);
        allocator_->Free(gone.memory);
    };
    if (now)
    {
        release();
    }
    else
    {
        Retire(release);
    }
}

bool VulkanDevice::MakeImageObject(u32 width, u32 height, u32 levels, VkFormat format, VkImageUsageFlags usage, bool storageViews,
                                   bool depth, TextureId* id)
{
    *id = 0;
    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = {width, height, 1};
    info.mipLevels = levels;
    info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    Image image;
    image.format = format;
    image.width = width;
    image.height = height;
    image.levels = levels;
    image.depth = depth;
    auto undo = [&] {
        for (const VkImageView view : image.levelViews)
        {
            fn_.vkDestroyImageView(device_, view, nullptr);
        }
        if (image.view != VK_NULL_HANDLE)
        {
            fn_.vkDestroyImageView(device_, image.view, nullptr);
        }
        if (image.memory.memory != VK_NULL_HANDLE)
        {
            allocator_->Free(image.memory);
        }
        if (image.image != VK_NULL_HANDLE)
        {
            fn_.vkDestroyImage(device_, image.image, nullptr);
        }
        return false;
    };
    if (!Check(fn_.vkCreateImage(device_, &info, nullptr, &image.image), "vkCreateImage"))
    {
        return false;
    }
    VkMemoryRequirements need{};
    fn_.vkGetImageMemoryRequirements(device_, image.image, &need);
    if (!allocator_->Allocate(need, Vk::MemoryUse::Device, true, &image.memory) ||
        !Check(fn_.vkBindImageMemory(device_, image.image, image.memory.memory, image.memory.offset), "vkBindImageMemory"))
    {
        return undo();
    }

    VkImageViewCreateInfo view{};
    view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view.image = image.image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = format;
    view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, levels, 0, 1};
    if (!Check(fn_.vkCreateImageView(device_, &view, nullptr, &image.view), "vkCreateImageView"))
    {
        return undo();
    }
    for (u32 level = 0; storageViews && level < levels; level++)
    {
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, level, 1, 0, 1};
        VkImageView levelView = VK_NULL_HANDLE;
        if (!Check(fn_.vkCreateImageView(device_, &view, nullptr, &levelView), "vkCreateImageView"))
        {
            return undo();
        }
        image.levelViews.push_back(levelView);
    }

    barriers_->Add(image.image, VK_IMAGE_ASPECT_COLOR_BIT);
    *id = nextImage_++;
    images_[*id] = std::move(image);
    return true;
}

VulkanDevice::Image* VulkanDevice::ImageOf(TextureId id)
{
    auto found = images_.find(id);
    return found == images_.end() ? nullptr : &found->second;
}

const VulkanDevice::Image* VulkanDevice::ImageOf(TextureId id) const
{
    auto found = images_.find(id);
    return found == images_.end() ? nullptr : &found->second;
}

u32 VulkanDevice::TextureLevels(TextureId texture) const
{
    const Image* image = ImageOf(texture);
    return image != nullptr ? image->levels : 0;
}

// Let go of an image: gone from the device's list and the tracker now, destroyed once the GPU is done with the commands that may
// use it
void VulkanDevice::FreeImage(TextureId id)
{
    auto found = images_.find(id);
    if (found == images_.end())
    {
        return;
    }
    const Image gone = std::move(found->second);
    images_.erase(found);
    barriers_->Forget(gone.image);
    Retire([this, gone] {
        for (const VkImageView view : gone.levelViews)
        {
            fn_.vkDestroyImageView(device_, view, nullptr);
        }
        fn_.vkDestroyImageView(device_, gone.view, nullptr);
        fn_.vkDestroyImage(device_, gone.image, nullptr);
        allocator_->Free(gone.memory);
    });
}

bool VulkanDevice::UseImage(const Image& image, VkImageLayout layout, VkPipelineStageFlags2 stages, VkAccessFlags2 access)
{
    if (Commands() == VK_NULL_HANDLE)
    {
        return false;
    }
    slots_[recording_].operations++;
    return barriers_->Use(slots_[recording_].commands, image.image, {layout, stages, access});
}

bool VulkanDevice::UseBuffer(const Buffer& buffer, VkPipelineStageFlags2 stages, VkAccessFlags2 access)
{
    if (Commands() == VK_NULL_HANDLE)
    {
        return false;
    }
    slots_[recording_].operations++;
    return barriers_->UseBuffer(slots_[recording_].commands, buffer.buffer, stages, access);
}

// Room for bytes in the open slot's staging buffer (a bigger one is made when it is full: the old one is let go of once the
// commands that use it are done)
bool VulkanDevice::StageSpace(size_t bytes, u8** where, Staged* staged)
{
    if (Commands() == VK_NULL_HANDLE)
    {
        return false;
    }
    Slot& slot = slots_[recording_];
    const VkDeviceSize align = stagingAlignment_;
    VkDeviceSize start = (slot.stagingUsed + align - 1) & ~(align - 1);
    if (slot.staging.buffer == VK_NULL_HANDLE || start + bytes > slot.staging.size)
    {
        VkDeviceSize size = std::max<VkDeviceSize>(FirstStagingSize, slot.staging.size * 2);
        while (size < bytes)
        {
            size *= 2;
        }
        Buffer fresh;
        if (!MakeBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                        Vk::MemoryUse::Upload, false, fresh))
        {
            return false;
        }
        FreeBuffer(slot.staging, false, false);
        slot.staging = fresh;
        start = 0;
    }
    slot.stagingUsed = start + bytes;
    *where = slot.staging.mapped + start;
    staged->buffer = slot.staging.buffer;
    staged->offset = start;
    return true;
}

bool VulkanDevice::Stage(const void* data, size_t bytes, Staged* staged)
{
    u8* where = nullptr;
    if (!StageSpace(bytes, &where, staged))
    {
        return false;
    }
    std::memcpy(where, data, bytes);
    return true;
}

// The readback buffer at least this big (made when nothing is using it: the GPU is waited for)
bool VulkanDevice::EnsureReadback(VkDeviceSize bytes)
{
    if (readback_.size >= bytes)
    {
        return true;
    }
    if (!WaitIdle())
    {
        return false;
    }
    FreeBuffer(readback_, false, true);
    VkDeviceSize size = 1 << 20;
    while (size < bytes)
    {
        size *= 2;
    }
    return MakeBuffer(size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, Vk::MemoryUse::Readback, false, readback_);
}

VulkanDevice::Bind VulkanDevice::BufferBind(VkDescriptorType type, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize range)
{
    Bind bind;
    bind.type = type;
    bind.buffer = buffer;
    bind.offset = offset;
    bind.range = range;
    return bind;
}

VulkanDevice::Bind VulkanDevice::ImageBind(VkDescriptorType type, VkImageView view, VkImageLayout layout)
{
    Bind bind;
    bind.type = type;
    bind.view = view;
    bind.layout = layout;
    return bind;
}

bool VulkanDevice::StageUniform(const void* data, size_t bytes, Bind* bind)
{
    Staged staged;
    if (!Stage(data, bytes, &staged))
    {
        return false;
    }
    *bind = BufferBind(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, staged.buffer, staged.offset, bytes);
    return true;
}

// A descriptor set of a layout from the open slot's pools. A pool holds poolSets_ sets; when it is full the next of the slot's pools
// is used (made when the slot has no more), so a command buffer with any number of draws and dispatches finds its sets. The slot's
// pools are reset together when its command buffer is opened again
bool VulkanDevice::AllocateSet(VkDescriptorSetLayout layout, VkDescriptorSet* set)
{
    Slot& slot = slots_[recording_];
    if (slot.pools.empty() || slot.setsInPool >= poolSets_)
    {
        if (!slot.pools.empty())
        {
            slot.pool++;
        }
        if (slot.pool >= slot.pools.size())
        {
            // Room for every set to be the biggest: a draw's (a uniform, a storage buffer, two sampled images, a sampler and two
            // storage images) or a kernel's (up to four storage buffers)
            const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, poolSets_ * 4},
                                                  {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, poolSets_},
                                                  {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, poolSets_ * 2},
                                                  {VK_DESCRIPTOR_TYPE_SAMPLER, poolSets_},
                                                  {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, poolSets_ * 2}};
            VkDescriptorPoolCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            info.maxSets = poolSets_;
            info.poolSizeCount = 5;
            info.pPoolSizes = sizes;
            VkDescriptorPool pool = VK_NULL_HANDLE;
            if (!Check(fn_.vkCreateDescriptorPool(device_, &info, nullptr, &pool), "vkCreateDescriptorPool"))
            {
                return false;
            }
            slot.pools.push_back(pool);
        }
        slot.setsInPool = 0;
    }

    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool = slot.pools[slot.pool];
    allocate.descriptorSetCount = 1;
    allocate.pSetLayouts = &layout;
    if (!Check(fn_.vkAllocateDescriptorSets(device_, &allocate, set), "vkAllocateDescriptorSets"))
    {
        return false;
    }
    slot.setsInPool++;
    return true;
}

u32 VulkanDevice::DescriptorPools() const
{
    u32 count = 0;
    for (const Slot& slot : slots_)
    {
        count += static_cast<u32>(slot.pools.size());
    }
    return count;
}

// One dispatch of a kernel: a descriptor set made for the binds (in the kernel's binding order) from the open slot's pools, bound,
// and the groups run
bool VulkanDevice::Dispatch(KernelId id, const Bind* binds, u32 count, u32 groupsX, u32 groupsY)
{
    if (Commands() == VK_NULL_HANDLE)
    {
        return false;
    }
    Slot& slot = slots_[recording_];
    const Kernel& kernel = kernels_[id];
    VkDescriptorSet set = VK_NULL_HANDLE;
    if (!AllocateSet(kernel.layout, &set))
    {
        return false;
    }

    VkWriteDescriptorSet writes[8] = {};
    VkDescriptorBufferInfo buffers[8] = {};
    VkDescriptorImageInfo images[8] = {};
    for (u32 i = 0; i < count; i++)
    {
        buffers[i] = {binds[i].buffer, binds[i].offset, binds[i].range};
        images[i] = {VK_NULL_HANDLE, binds[i].view, binds[i].layout};
        writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].dstSet = set;
        writes[i].dstBinding = i;
        writes[i].descriptorCount = 1;
        writes[i].descriptorType = binds[i].type;
        writes[i].pBufferInfo = &buffers[i];
        writes[i].pImageInfo = &images[i];
    }
    fn_.vkUpdateDescriptorSets(device_, count, writes, 0, nullptr);

    fn_.vkCmdBindPipeline(slot.commands, VK_PIPELINE_BIND_POINT_COMPUTE, kernel.pipeline);
    fn_.vkCmdBindDescriptorSets(slot.commands, VK_PIPELINE_BIND_POINT_COMPUTE, kernel.pipelineLayout, 0, 1, &set, 0, nullptr);
    fn_.vkCmdDispatch(slot.commands, groupsX, groupsY, 1);
    return true;
}

void VulkanDevice::NotBuilt(const char* what, const char* step)
{
    notBuilt_++;
    std::fprintf(stderr, "graphics: Vulkan: %s isn't built yet (step %s of docs/research/vulkan-renderer-plan.md)\n", what, step);
}

// A call given what it can't use (a draw with no target, a picture of a target the device doesn't have): logged, counted, and
// nothing done
void VulkanDevice::Refused(const char* what)
{
    refused_++;
    std::fprintf(stderr, "graphics: Vulkan: %s: refused\n", what);
}

// ---- Targets

bool VulkanDevice::MakeTarget(Target& t)
{
    t.texture = 0;
    const u32 width = t.width * t.scale;
    const u32 height = t.height * t.scale;
    if (width == 0 || height == 0 || width > maxImageSize_ || height > maxImageSize_)
    {
        return false;
    }
    // Colour as RGBA8 (16 bit frames as their 5 bits shifted up, the alpha bit as 0x80), depth as the GS's own value in R32 uint:
    // both as the Metal device keeps them, so the conversions to and from GS memory are the same arithmetic
    return MakeImageObject(width, height, 1, t.depth ? DepthFormat : TargetFormat, TargetUsage, true, t.depth, &t.texture);
}

void VulkanDevice::FreeTarget(Target& t)
{
    FreeImage(t.texture);
    t.texture = 0;
}

// A copy of a target as it is now, in a texture of its size and kind that the next copy of one that size writes over
TextureId VulkanDevice::CopyTarget(Target& t)
{
    OperationScope scope(*this);
    Image* source = ImageOf(t.texture);
    if (source == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: a copy of a target the device doesn't have\n");
        return 0;
    }

    const auto key = std::make_tuple(source->width, source->height, source->depth);
    TextureId& copy = copies_[key];
    if (copy == 0 && !MakeImageObject(source->width, source->height, 1, source->format,
                                      VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                      false, source->depth, &copy))
    {
        copies_.erase(key);
        return 0;
    }
    const Image* target = ImageOf(copy);
    if (!UseImage(*source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT) ||
        !UseImage(*target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT))
    {
        return 0;
    }
    VkImageCopy region{};
    region.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.extent = {source->width, source->height, 1};
    fn_.vkCmdCopyImage(slots_[recording_].commands, source->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target->image,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    stats_.copies++;
    return copy;
}

void VulkanDevice::DropCopies()
{
    for (const auto& copy : copies_)
    {
        FreeImage(copy.second);
    }
    copies_.clear();
}

// V1's own: a colour target cleared (recorded, not waited for)
bool VulkanDevice::ClearColour(Target& t, const f32 rgba[4])
{
    OperationScope scope(*this);
    Image* image = ImageOf(t.texture);
    if (image == nullptr || image->depth)
    {
        std::fprintf(stderr, "graphics: Vulkan: a clear of a colour target the device doesn't have\n");
        return false;
    }
    // vkCmdClearColorImage writes in the clear stage as a transfer write (synchronization2's stage for the clear commands)
    if (!UseImage(*image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT))
    {
        return false;
    }
    VkClearColorValue colour;
    std::memcpy(colour.float32, rgba, sizeof(colour.float32));
    const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    fn_.vkCmdClearColorImage(slots_[recording_].commands, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &colour, 1, &range);
    return true;
}

// A rectangle of an image read back (4 bytes a pixel), the GPU waited for
bool VulkanDevice::ReadRegion(Image& image, u32 level, u32 x, u32 y, u32 width, u32 height, u32* pixels)
{
    const u32 levelWidth = std::max(image.width >> level, 1u);
    const u32 levelHeight = std::max(image.height >> level, 1u);
    if (level >= image.levels || width == 0 || height == 0 || x + width > levelWidth || y + height > levelHeight)
    {
        std::fprintf(stderr, "graphics: Vulkan: a read of %ux%u at %u,%u is outside level %u (%ux%u)\n", width, height, x, y, level,
                     levelWidth, levelHeight);
        return false;
    }

    const VkDeviceSize bytes = static_cast<VkDeviceSize>(width) * height * 4;
    if (!EnsureReadback(bytes) ||
        !UseImage(image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT))
    {
        return false;
    }
    VkBufferImageCopy copy{};
    copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1};
    copy.imageOffset = {static_cast<s32>(x), static_cast<s32>(y), 0};
    copy.imageExtent = {width, height, 1};
    fn_.vkCmdCopyImageToBuffer(slots_[recording_].commands, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback_.buffer, 1, &copy);
    barriers_->BufferToHost(slots_[recording_].commands, readback_.buffer);
    if (!WaitIdle())
    {
        return false;
    }
    std::memcpy(pixels, readback_.mapped, static_cast<size_t>(bytes));
    return true;
}

bool VulkanDevice::ReadTargetPixel(Target& t, u32 x, u32 y, u32* value)
{
    Image* image = ImageOf(t.texture);
    if (image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: a read of a target the device doesn't have\n");
        return false;
    }
    // (colour with R in the lowest byte, as OpenGL's and Metal's reads are; depth as the GS's value)
    return ReadRegion(*image, 0, x * t.scale, y * t.scale, 1, 1, value);
}

void VulkanDevice::ReadTargetScaled(Target& t, std::vector<u32>& pixels)
{
    pixels.clear();
    Image* image = ImageOf(t.texture);
    if (image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: a read of a target the device doesn't have\n");
        return;
    }
    pixels.resize(static_cast<size_t>(image->width) * image->height);
    if (!ReadRegion(*image, 0, 0, 0, image->width, image->height, pixels.data()))
    {
        pixels.clear();
    }
}

// V2's own: a level of a texture (or of a copy of a target) read back as RGBA bytes (a depth copy's words), the GPU waited for
bool VulkanDevice::ReadTexture(TextureId texture, u32 level, std::vector<u32>& pixels)
{
    pixels.clear();
    Image* image = ImageOf(texture);
    if (image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: a read of a texture the device doesn't have\n");
        return false;
    }
    const u32 width = std::max(image->width >> level, 1u);
    const u32 height = std::max(image->height >> level, 1u);
    pixels.resize(static_cast<size_t>(width) * height);
    if (!ReadRegion(*image, level, 0, 0, width, height, pixels.data()))
    {
        pixels.clear();
        return false;
    }
    return true;
}

// ---- Not built yet (the window's: step V4) and calls that are refused

bool VulkanDevice::CopyPicture(const Picture&, u32, void*, ShownTexture*)
{
    NotBuilt("CopyPicture", "V4");
    return false;
}

// ---- The factory and the probe

std::unique_ptr<GpuDevice> MakeVulkanDevice(HardwareStats& stats, const Gs::Gs&) { return std::make_unique<VulkanDevice>(stats, true); }

bool VulkanProbe(std::string* summary)
{
    HardwareStats stats{};
    VulkanDevice device(stats, true);
    const bool ok = device.Init();
    if (summary != nullptr)
    {
        *summary = ok ? device.DeviceName() + ", blending by " + VulkanDevice::BlendPathName(device.Blending())
                      : device.SkipReason().empty() ? "it didn't start (see the lines above)" : device.SkipReason();
    }
    return ok;
}
}
