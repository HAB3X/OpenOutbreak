// The hardware renderer's Vulkan device, step V1 (vulkandevice.h, docs/vulkan.md). Everything here is written from the Vulkan
// specification and headers.
#include "vulkandevice.h"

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
        // Asked for, so missing is a failure and not a quiet run without it: the tests' "clean" means something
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

        VkFormatProperties format{};
        fn_.vkGetPhysicalDeviceFormatProperties(devices[i], TargetFormat, &format);
        constexpr VkFormatFeatureFlags needed = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
                                                VK_FORMAT_FEATURE_TRANSFER_SRC_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;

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
        else if ((format.optimalTilingFeatures & needed) != needed)
        {
            why = "RGBA8 targets not supported";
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
            maxImageSize_ = properties.limits.maxImageDimension2D;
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

// Which of the blending paths the device could take (docs/vulkan.md); none of their extensions is turned on yet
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
                 "the path would be %s\n",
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

    const f32 priority = 1.0f;
    VkDeviceQueueCreateInfo queue{};
    queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue.queueFamilyIndex = queueFamily_;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;

    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.synchronization2 = VK_TRUE;
    VkDeviceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    info.pNext = &features13;
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queue;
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
    VkCommandBufferAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocate.commandPool = pool_;
    allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocate.commandBufferCount = 1;
    if (!Check(fn_.vkAllocateCommandBuffers(device_, &allocate, &commands_), "vkAllocateCommandBuffers"))
    {
        return false;
    }
    VkFenceCreateInfo fence{};
    fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    if (!Check(fn_.vkCreateFence(device_, &fence, nullptr, &fence_), "vkCreateFence"))
    {
        return false;
    }
    barriers_ = std::make_unique<Vk::BarrierTracker>(fn_.vkCmdPipelineBarrier2);
    return true;
}

bool VulkanDevice::Init()
{
    if (device_ != VK_NULL_HANDLE)
    {
        return true;
    }
    if (!LoadLibrary() || !MakeInstance() || !ChoosePhysicalDevice() || !MakeLogicalDevice() || !MakeCommands())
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
        fn_.vkDeviceWaitIdle(device_);
        while (!images_.empty())
        {
            FreeImage(images_.begin()->first);
        }
        if (fence_ != VK_NULL_HANDLE)
        {
            fn_.vkDestroyFence(device_, fence_, nullptr);
        }
        if (pool_ != VK_NULL_HANDLE)
        {
            fn_.vkDestroyCommandPool(device_, pool_, nullptr);
        }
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
    device_ = VK_NULL_HANDLE;
    fence_ = VK_NULL_HANDLE;
    pool_ = VK_NULL_HANDLE;
    messenger_ = VK_NULL_HANDLE;
    instance_ = VK_NULL_HANDLE;
    physical_ = VK_NULL_HANDLE;
    sdlLibrary_ = false;
    library_ = nullptr;
}

// ---- Memory, commands

bool VulkanDevice::AllocateMemory(const VkMemoryRequirements& need, VkMemoryPropertyFlags wanted, VkMemoryPropertyFlags required,
                                  VkDeviceMemory* memory)
{
    // A type with all the flags wanted if there is one, else one with what is required
    u32 chosen = memory_.memoryTypeCount;
    for (u32 pass = 0; pass < 2 && chosen == memory_.memoryTypeCount; pass++)
    {
        const VkMemoryPropertyFlags flags = pass == 0 ? (wanted | required) : required;
        for (u32 i = 0; i < memory_.memoryTypeCount; i++)
        {
            if ((need.memoryTypeBits & (1u << i)) != 0 && (memory_.memoryTypes[i].propertyFlags & flags) == flags)
            {
                chosen = i;
                break;
            }
        }
    }
    if (chosen == memory_.memoryTypeCount)
    {
        std::fprintf(stderr, "graphics: Vulkan: no memory type for %llu bytes\n", static_cast<unsigned long long>(need.size));
        return false;
    }

    VkMemoryAllocateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    info.allocationSize = need.size;
    info.memoryTypeIndex = chosen;
    return Check(fn_.vkAllocateMemory(device_, &info, nullptr, memory), "vkAllocateMemory");
}

bool VulkanDevice::MakeStaging(VkDeviceSize bytes, Staging& staging)
{
    VkBufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size = bytes;
    info.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (!Check(fn_.vkCreateBuffer(device_, &info, nullptr, &staging.buffer), "vkCreateBuffer"))
    {
        return false;
    }
    VkMemoryRequirements need{};
    fn_.vkGetBufferMemoryRequirements(device_, staging.buffer, &need);
    if (!AllocateMemory(need, 0, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &staging.memory) ||
        !Check(fn_.vkBindBufferMemory(device_, staging.buffer, staging.memory, 0), "vkBindBufferMemory") ||
        !Check(fn_.vkMapMemory(device_, staging.memory, 0, VK_WHOLE_SIZE, 0, &staging.mapped), "vkMapMemory"))
    {
        FreeStaging(staging);
        return false;
    }
    return true;
}

void VulkanDevice::FreeStaging(Staging& staging)
{
    if (staging.mapped != nullptr)
    {
        fn_.vkUnmapMemory(device_, staging.memory);
    }
    if (staging.buffer != VK_NULL_HANDLE)
    {
        fn_.vkDestroyBuffer(device_, staging.buffer, nullptr);
    }
    if (staging.memory != VK_NULL_HANDLE)
    {
        fn_.vkFreeMemory(device_, staging.memory, nullptr);
    }
    staging = Staging{};
}

bool VulkanDevice::BeginCommands()
{
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    return Check(fn_.vkResetCommandBuffer(commands_, 0), "vkResetCommandBuffer") &&
           Check(fn_.vkBeginCommandBuffer(commands_, &begin), "vkBeginCommandBuffer");
}

// V1 waits for every submission (nothing is in flight to track); the later steps' frames in flight replace this
bool VulkanDevice::SubmitAndWait()
{
    if (!Check(fn_.vkEndCommandBuffer(commands_), "vkEndCommandBuffer"))
    {
        return false;
    }
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commands_;
    return Check(fn_.vkQueueSubmit(queue_, 1, &submit, fence_), "vkQueueSubmit") &&
           Check(fn_.vkWaitForFences(device_, 1, &fence_, VK_TRUE, UINT64_MAX), "vkWaitForFences") &&
           Check(fn_.vkResetFences(device_, 1, &fence_), "vkResetFences");
}

VulkanDevice::Image* VulkanDevice::ImageOf(TextureId id)
{
    auto found = images_.find(id);
    return found == images_.end() ? nullptr : &found->second;
}

void VulkanDevice::FreeImage(TextureId id)
{
    auto found = images_.find(id);
    if (found == images_.end())
    {
        return;
    }
    // Nothing is in flight (SubmitAndWait), so the image is free to destroy
    barriers_->Forget(found->second.image);
    fn_.vkDestroyImage(device_, found->second.image, nullptr);
    fn_.vkFreeMemory(device_, found->second.memory, nullptr);
    images_.erase(found);
}

void VulkanDevice::NotBuilt(const char* what, const char* step)
{
    notBuilt_++;
    std::fprintf(stderr, "graphics: Vulkan: %s isn't built yet (step %s of docs/research/vulkan-renderer-plan.md)\n", what, step);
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
    if (t.depth)
    {
        NotBuilt("a depth target", "V3");
        return false;
    }

    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = TargetFormat;
    info.extent = {width, height, 1};
    info.mipLevels = 1;
    info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                 VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    Image image;
    image.width = width;
    image.height = height;
    if (!Check(fn_.vkCreateImage(device_, &info, nullptr, &image.image), "vkCreateImage"))
    {
        return false;
    }
    VkMemoryRequirements need{};
    fn_.vkGetImageMemoryRequirements(device_, image.image, &need);
    if (!AllocateMemory(need, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, &image.memory) ||
        !Check(fn_.vkBindImageMemory(device_, image.image, image.memory, 0), "vkBindImageMemory"))
    {
        fn_.vkDestroyImage(device_, image.image, nullptr);
        if (image.memory != VK_NULL_HANDLE)
        {
            fn_.vkFreeMemory(device_, image.memory, nullptr);
        }
        return false;
    }

    barriers_->Add(image.image, VK_IMAGE_ASPECT_COLOR_BIT);
    const TextureId id = nextImage_++;
    images_[id] = image;
    t.texture = id;
    return true;
}

void VulkanDevice::FreeTarget(Target& t)
{
    FreeImage(t.texture);
    t.texture = 0;
}

bool VulkanDevice::ClearColour(Target& t, const f32 rgba[4])
{
    Image* image = ImageOf(t.texture);
    if (image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: a clear of a target the device doesn't have\n");
        return false;
    }
    if (!BeginCommands())
    {
        return false;
    }
    // vkCmdClearColorImage writes in the clear stage as a transfer write (synchronization2's stage for the clear commands)
    if (!barriers_->Use(commands_, image->image,
                        {VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT}))
    {
        return false;
    }
    VkClearColorValue colour;
    std::memcpy(colour.float32, rgba, sizeof(colour.float32));
    const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    fn_.vkCmdClearColorImage(commands_, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &colour, 1, &range);
    return SubmitAndWait();
}

bool VulkanDevice::ReadRegion(Image& image, u32 x, u32 y, u32 width, u32 height, u32* pixels)
{
    if (width == 0 || height == 0 || x + width > image.width || y + height > image.height)
    {
        std::fprintf(stderr, "graphics: Vulkan: a read of %ux%u at %u,%u is outside the %ux%u target\n", width, height, x, y,
                     image.width, image.height);
        return false;
    }

    Staging staging;
    const VkDeviceSize bytes = static_cast<VkDeviceSize>(width) * height * 4;
    if (!MakeStaging(bytes, staging))
    {
        return false;
    }
    bool ok = BeginCommands();
    if (ok)
    {
        ok = barriers_->Use(commands_, image.image,
                            {VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT});
    }
    if (ok)
    {
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageOffset = {static_cast<s32>(x), static_cast<s32>(y), 0};
        copy.imageExtent = {width, height, 1};
        fn_.vkCmdCopyImageToBuffer(commands_, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, staging.buffer, 1, &copy);
        barriers_->BufferToHost(commands_, staging.buffer);
        ok = SubmitAndWait();
    }
    if (ok)
    {
        std::memcpy(pixels, staging.mapped, static_cast<size_t>(bytes));
    }
    FreeStaging(staging);
    return ok;
}

bool VulkanDevice::ReadTargetPixel(Target& t, u32 x, u32 y, u32* value)
{
    Image* image = ImageOf(t.texture);
    if (image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: a read of a target the device doesn't have\n");
        return false;
    }
    // (R in the lowest byte, as OpenGL's and Metal's reads are)
    return ReadRegion(*image, x * t.scale, y * t.scale, 1, 1, value);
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
    if (!ReadRegion(*image, 0, 0, image->width, image->height, pixels.data()))
    {
        pixels.clear();
    }
}

void VulkanDevice::Finish()
{
    if (device_ != VK_NULL_HANDLE)
    {
        Check(fn_.vkQueueWaitIdle(queue_), "vkQueueWaitIdle");
    }
}

// ---- Not built yet (each says so)

void VulkanDevice::ClearDepth(Target&) { NotBuilt("ClearDepth", "V3"); }

TextureId VulkanDevice::CopyTarget(Target&)
{
    NotBuilt("CopyTarget", "V3");
    return 0;
}

void VulkanDevice::InitMemory(const LayoutTables&) { NotBuilt("InitMemory", "V2"); }
void VulkanDevice::UploadMemory(const Gs::PageSet&, const u8*) { NotBuilt("UploadMemory", "V2"); }
void VulkanDevice::ReadMemory(const Gs::PageSet&, u8*) { NotBuilt("ReadMemory", "V2"); }
void VulkanDevice::MemoryFromTarget(Target&, const Gs::PageSet&) { NotBuilt("MemoryFromTarget", "V2"); }
void VulkanDevice::TargetFromMemory(Target&, const Gs::PageSet&, const Rect&) { NotBuilt("TargetFromMemory", "V2"); }
void VulkanDevice::MergeWrites(const Gs::PageSet&, const u8*, const std::vector<MergeGroup>&) { NotBuilt("MergeWrites", "V2"); }

TextureId VulkanDevice::MakeTexture(const u32*, const u32*, u32)
{
    NotBuilt("MakeTexture", "V2");
    return 0;
}

void VulkanDevice::UploadTexture(TextureId, u32, const Rect&, const u32*, u32) { NotBuilt("UploadTexture", "V2"); }

TextureId VulkanDevice::MakeImage(u32, u32, const u32*)
{
    NotBuilt("MakeImage", "V2");
    return 0;
}

void VulkanDevice::FreeTexture(TextureId texture)
{
    // Texture 0 is no texture; a texture of this device's is only ever a target's, which FreeTarget lets go of
    if (texture != 0)
    {
        NotBuilt("FreeTexture", "V2");
    }
}

void VulkanDevice::DecodeLevels(TextureId, const DecodeJob&) { NotBuilt("DecodeLevels", "V2"); }

TextureId VulkanDevice::MakeUpscaled(TextureId, u32, u32, u32)
{
    NotBuilt("MakeUpscaled", "V2");
    return 0;
}

void VulkanDevice::DrawBatch(const BatchKey&, const std::vector<HwVertex>&, const std::vector<BatchShape>&)
{
    NotBuilt("DrawBatch", "V3");
}

TextureId VulkanDevice::MergeCircuits(const CircuitPicture*, u32, u32, f32, bool, u32)
{
    NotBuilt("MergeCircuits", "V4");
    return 0;
}

void VulkanDevice::ReadPicture(const Picture&, std::vector<u32>& pixels)
{
    pixels.clear();
    NotBuilt("ReadPicture", "V4");
}

bool VulkanDevice::CopyPicture(const Picture&, u32, void*, ShownTexture*)
{
    NotBuilt("CopyPicture", "V4");
    return false;
}

// ---- The factory and the probe

std::unique_ptr<GpuDevice> MakeVulkanDevice(HardwareStats& stats, const Gs::Gs&) { return std::make_unique<VulkanDevice>(stats); }

bool VulkanProbe(std::string* summary)
{
    HardwareStats stats{};
    VulkanDevice device(stats);
    const bool ok = device.Init();
    if (summary != nullptr)
    {
        *summary = ok ? device.DeviceName() + ", blending by " + VulkanDevice::BlendPathName(device.Blending())
                      : device.SkipReason().empty() ? "it didn't start (see the lines above)" : device.SkipReason();
    }
    return ok;
}
}
