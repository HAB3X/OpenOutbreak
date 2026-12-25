// The Vulkan instance and device the renderer and the window's presenter share (vulkangpu.h, docs/vulkan.md). Start-up as step V1
// wrote it (the loader, the instance, the choice of a GPU, the device), now with the window's surface and swapchain, the timeline
// semaphores and the lock of the one queue. Everything here is written from the Vulkan specification and headers.
#include "vulkangpu.h"

#include "gpudevice.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace NativeGraphics
{
namespace
{
constexpr const char* ValidationLayer = "VK_LAYER_KHRONOS_validation";
// Both target formats are drawn into, sampled, written by compute shaders and copied (vulkandevice.cpp makes the targets)
constexpr VkFormat TargetFormat = VK_FORMAT_R8G8B8A8_UNORM;
constexpr VkFormat DepthFormat = VK_FORMAT_R32_UINT;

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

std::string& SettingsFolder()
{
    static std::string folder;
    return folder;
}

std::string LostFileIn(const std::string& folder) { return folder.empty() ? std::string() : folder + "/vulkan_lost.txt"; }

bool ValidationWanted()
{
    const char* value = std::getenv("PS2_VULKAN_VALIDATION");
    return value != nullptr && std::strcmp(value, "1") == 0;
}
}

u32 VulkanGpu::ValidationMessages() { return g_validationMessages.load(); }

void VulkanGpu::SetSettingsFolder(const std::string& folder) { SettingsFolder() = folder; }

bool VulkanGpu::LostLastTime(const std::string& folder, std::string* what)
{
    std::ifstream in(LostFileIn(folder));
    if (!in)
    {
        return false;
    }
    if (what != nullptr)
    {
        std::getline(in, *what);
    }
    return true;
}

void VulkanGpu::ForgetLost(const std::string& folder)
{
    std::error_code ec;
    std::filesystem::remove(LostFileIn(folder), ec);
}

void VulkanGpu::MarkLost(const char* where)
{
    if (lost.exchange(true))
    {
        return;
    }
    std::fprintf(stderr,
                 "graphics: Vulkan: the graphics card stopped answering (%s): Vulkan draws no more in this run and the picture stays as it "
                 "was; the next start draws with OpenGL until Vulkan is chosen again in the Display tab (or named with --gs vulkan)\n",
                 where);
    const std::string note = LostFileIn(SettingsFolder());
    if (!note.empty())
    {
        std::error_code ec;
        std::filesystem::create_directories(SettingsFolder(), ec);
        std::ofstream out(note);
        out << "the graphics card stopped answering Vulkan (" << where << ")\n"
            << "The next start draws with OpenGL. Choosing Vulkan again in the Display tab takes this note away.\n";
    }
}

// The pipeline cache's file starts with the Vulkan header (VkPipelineCacheHeaderVersionOne: 16 bytes and the cache UUID); the driver
// also checks it, but a file for another GPU is not even offered to it
namespace
{
struct CacheHeader
{
    u32 size;
    u32 version;
    u32 vendor;
    u32 device;
    u8 uuid[16];
};
constexpr size_t MaxCacheFile = 256u << 20;
// The least a cache has: the version, vendor and device ids. The cache UUID after them is compared as far as the data has it (the
// software driver on Linux writes a short one)
constexpr size_t MinCacheHeader = 16;
}

// The cache, made empty or from the file, for this device (after vkCreateDevice)
void VulkanGpu::MakePipelineCache()
{
    VkPhysicalDeviceProperties properties{};
    fn.vkGetPhysicalDeviceProperties(physical, &properties);
    vendorForCache_ = properties.vendorID;
    deviceForCache_ = properties.deviceID;
    std::memcpy(cacheUuid_, properties.pipelineCacheUUID, sizeof(cacheUuid_));
    const char* env = std::getenv("PS2_VULKAN_CACHE");
    cacheFile_ = env != nullptr && env[0] != '\0' ? std::string(env)
                 : SettingsFolder().empty()        ? std::string()
                                                   : SettingsFolder() + "/vulkan_pipelines.cache";

    std::vector<char> data;
    if (!cacheFile_.empty())
    {
        std::ifstream in(cacheFile_, std::ios::binary | std::ios::ate);
        if (in)
        {
            const std::streamoff size = in.tellg();
            if (size >= static_cast<std::streamoff>(MinCacheHeader) && static_cast<size_t>(size) <= MaxCacheFile)
            {
                data.resize(static_cast<size_t>(size));
                in.seekg(0);
                in.read(data.data(), size);
                CacheHeader header{};
                std::memcpy(&header, data.data(), std::min(data.size(), sizeof(header)));
                if (!in || header.version != VK_PIPELINE_CACHE_HEADER_VERSION_ONE || header.vendor != vendorForCache_ ||
                    header.device != deviceForCache_ || std::memcmp(header.uuid, cacheUuid_, std::min<size_t>(sizeof(cacheUuid_), data.size() - MinCacheHeader)) != 0)
                {
                    std::fprintf(stderr, "graphics: Vulkan: the pipeline cache file %s is for another GPU or driver: not used\n",
                                 cacheFile_.c_str());
                    data.clear();
                }
            }
            else
            {
                std::fprintf(stderr, "graphics: Vulkan: the pipeline cache file %s is too short or too big: not used\n", cacheFile_.c_str());
            }
        }
    }
    VkPipelineCacheCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    info.initialDataSize = data.size();
    info.pInitialData = data.empty() ? nullptr : data.data();
    if (fn.vkCreatePipelineCache(device, &info, nullptr, &pipelineCache) != VK_SUCCESS)
    {
        // (the driver refused the data: an empty cache)
        info.initialDataSize = 0;
        info.pInitialData = nullptr;
        data.clear();
        if (fn.vkCreatePipelineCache(device, &info, nullptr, &pipelineCache) != VK_SUCCESS)
        {
            pipelineCache = VK_NULL_HANDLE;
            std::fprintf(stderr, "graphics: Vulkan: no pipeline cache could be made: pipelines are made from nothing each start\n");
            return;
        }
    }
    pipelineCacheLoaded = data.size();
    cacheSaved_ = data.size();
    std::fprintf(stderr, "graphics: Vulkan: pipeline cache: %s\n",
                 cacheFile_.empty() ? "no file (kept in memory only)"
                 : data.empty()     ? ("no usable file yet at " + cacheFile_).c_str()
                                    : ("read " + std::to_string(data.size()) + " bytes from " + cacheFile_).c_str());
}

bool VulkanGpu::SavePipelineCache()
{
    std::lock_guard<std::mutex> lock(cacheLock_);
    if (pipelineCache == VK_NULL_HANDLE || cacheFile_.empty())
    {
        return false;
    }
    size_t size = 0;
    if (fn.vkGetPipelineCacheData(device, pipelineCache, &size, nullptr) != VK_SUCCESS || size < MinCacheHeader || size > MaxCacheFile)
    {
        return false;
    }
    if (size == cacheSaved_)
    {
        // (a cache that gained a pipeline is bigger)
        return false;
    }
    std::vector<char> data(size);
    if (fn.vkGetPipelineCacheData(device, pipelineCache, &size, data.data()) != VK_SUCCESS)
    {
        return false;
    }
    std::error_code ec;
    const std::filesystem::path path(cacheFile_);
    if (path.has_parent_path())
    {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    // Written beside the file and moved over it, so a stop in the middle leaves the old file whole
    const std::string temporary = cacheFile_ + ".new";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out.write(data.data(), static_cast<std::streamsize>(size));
        if (!out)
        {
            std::fprintf(stderr, "graphics: Vulkan: the pipeline cache couldn't be written to %s\n", temporary.c_str());
            return false;
        }
    }
    std::filesystem::rename(temporary, path, ec);
    if (ec)
    {
        std::fprintf(stderr, "graphics: Vulkan: the pipeline cache file couldn't be replaced: %s\n", ec.message().c_str());
        return false;
    }
    cacheSaved_ = size;
    std::fprintf(stderr, "graphics: Vulkan: pipeline cache: wrote %zu bytes to %s\n", size, cacheFile_.c_str());
    return true;
}

bool VulkanGpu::Check(VkResult result, const char* what)
{
    if (result != VK_SUCCESS)
    {
        std::fprintf(stderr, "graphics: Vulkan: %s failed (VkResult %d)\n", what, static_cast<int>(result));
        return false;
    }
    return true;
}

bool VulkanGpu::LoadLibrary()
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
        // $PS2_VULKAN_LIBRARY names the loader to open instead (for a machine whose loader has another name or place, and for the
        // test of a machine with none)
        const char* chosen = std::getenv("PS2_VULKAN_LIBRARY");
        for (const char* name : names)
        {
            if (chosen != nullptr && chosen[0] != '\0')
            {
                name = chosen;
            }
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

    fn.vkGetInstanceProcAddr = get;
#define X(name) fn.name = reinterpret_cast<PFN_##name>(get(VK_NULL_HANDLE, #name));
    PS2_VK_GLOBAL_FUNCTIONS(X)
#undef X
    // vkEnumerateInstanceVersion is there from Vulkan 1.1's loader; without it the loader is 1.0 (and too old)
    if (fn.vkEnumerateInstanceVersion == nullptr || fn.vkCreateInstance == nullptr ||
        fn.vkEnumerateInstanceExtensionProperties == nullptr || fn.vkEnumerateInstanceLayerProperties == nullptr)
    {
        skipReason_ = "the Vulkan loader is older than 1.1";
        return false;
    }
    return true;
}

bool VulkanGpu::MakeInstance(SDL_Window* window)
{
    u32 version = 0;
    if (!Check(fn.vkEnumerateInstanceVersion(&version), "vkEnumerateInstanceVersion"))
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
    validation = ValidationWanted();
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

    if (validation)
    {
        // Asked for, so missing is a failure and not a quiet run without it: the tests' "clean" counts for something
        u32 count = 0;
        std::vector<VkLayerProperties> available;
        if (fn.vkEnumerateInstanceLayerProperties(&count, nullptr) == VK_SUCCESS)
        {
            available.resize(count);
            fn.vkEnumerateInstanceLayerProperties(&count, available.data());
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
                if (fn.vkEnumerateInstanceExtensionProperties(layerName, &count, nullptr) == VK_SUCCESS)
                {
                    list.resize(count);
                    fn.vkEnumerateInstanceExtensionProperties(layerName, &count, list.data());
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

    // A window's surface needs the window system's instance extensions (SDL knows which, once its video driver's Vulkan is loaded)
    if (window != nullptr)
    {
        u32 needed = 0;
        const char* const* names = SDL_Vulkan_GetInstanceExtensions(&needed);
        if (names == nullptr)
        {
            skipReason_ = std::string("SDL's video driver has no Vulkan surface (") + SDL_GetError() + ")";
            return false;
        }
        u32 count = 0;
        std::vector<VkExtensionProperties> offered;
        if (fn.vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr) == VK_SUCCESS)
        {
            offered.resize(count);
            fn.vkEnumerateInstanceExtensionProperties(nullptr, &count, offered.data());
        }
        for (u32 i = 0; i < needed; i++)
        {
            const bool there = std::any_of(offered.begin(), offered.end(),
                                           [&](const VkExtensionProperties& e) { return std::strcmp(e.extensionName, names[i]) == 0; });
            if (!there)
            {
                skipReason_ = std::string("the Vulkan loader has no ") + names[i] + ", which this window system's surface needs";
                return false;
            }
            extensions.push_back(names[i]);
        }
    }

    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "OpenOutbreak";
    app.pEngineName = "ps2-native-runtime";
    app.apiVersion = VK_API_VERSION_1_3;

    VkInstanceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    info.pNext = validation ? &messenger : nullptr;
    info.pApplicationInfo = &app;
    info.enabledLayerCount = static_cast<u32>(layers.size());
    info.ppEnabledLayerNames = layers.data();
    info.enabledExtensionCount = static_cast<u32>(extensions.size());
    info.ppEnabledExtensionNames = extensions.data();
    const VkResult made = fn.vkCreateInstance(&info, nullptr, &instance);
    if (made == VK_ERROR_INCOMPATIBLE_DRIVER)
    {
        skipReason_ = "no Vulkan driver (VK_ERROR_INCOMPATIBLE_DRIVER)";
        return false;
    }
    if (!Check(made, "vkCreateInstance"))
    {
        return false;
    }

#define X(name) fn.name = reinterpret_cast<PFN_##name>(fn.vkGetInstanceProcAddr(instance, #name));
    PS2_VK_INSTANCE_FUNCTIONS(X)
    if (validation)
    {
        PS2_VK_DEBUG_FUNCTIONS(X)
    }
    if (window != nullptr)
    {
        PS2_VK_SURFACE_FUNCTIONS(X)
    }
#undef X
    if (window != nullptr && !SDL_Vulkan_CreateSurface(window, instance, nullptr, &surface))
    {
        skipReason_ = std::string("no Vulkan surface for the window (") + SDL_GetError() + ")";
        return false;
    }
    if (validation)
    {
        messenger.pNext = nullptr;
        if (!Check(fn.vkCreateDebugUtilsMessengerEXT(instance, &messenger, nullptr, &messenger_), "vkCreateDebugUtilsMessengerEXT"))
        {
            return false;
        }
        std::fprintf(stderr, "graphics: Vulkan: validation layer and synchronisation validation on\n");
    }
    return true;
}

bool VulkanGpu::ChoosePhysicalDevice(bool renderer)
{
    u32 count = 0;
    if (!Check(fn.vkEnumeratePhysicalDevices(instance, &count, nullptr), "vkEnumeratePhysicalDevices"))
    {
        return false;
    }
    std::vector<VkPhysicalDevice> devices(count);
    if (count != 0 && !Check(fn.vkEnumeratePhysicalDevices(instance, &count, devices.data()), "vkEnumeratePhysicalDevices"))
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
        fn.vkGetPhysicalDeviceProperties(devices[i], &properties);
        const char* why = nullptr;

        VkPhysicalDeviceVulkan13Features features13{};
        features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        // Timeline semaphores order the renderer's copy and the presenter's drawing of it (vulkangpu.h)
        VkPhysicalDeviceVulkan12Features features12{};
        features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        features12.pNext = &features13;
        VkPhysicalDeviceFeatures2 features{};
        features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        if (properties.apiVersion >= VK_API_VERSION_1_3)
        {
            features.pNext = &features12;
            fn.vkGetPhysicalDeviceFeatures2(devices[i], &features);
        }
        // The draw writes the targets from the fragment shader (storage images) with no render pass attachments (dynamic
        // rendering); without them the device still does everything else, but ReadsDestination() says no
        const bool drawFeatures = features13.dynamicRendering == VK_TRUE && features.features.fragmentStoresAndAtomics == VK_TRUE;

        u32 families = 0;
        fn.vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &families, nullptr);
        std::vector<VkQueueFamilyProperties> family(families);
        fn.vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &families, family.data());
        // The graphics queue family (with a window, one that can present to its surface: drawing and showing are one queue)
        u32 graphics = families;
        bool anyGraphics = false;
        for (u32 f = 0; f < families; f++)
        {
            if ((family[f].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0)
            {
                continue;
            }
            anyGraphics = true;
            VkBool32 canPresent = VK_FALSE;
            if (surface != VK_NULL_HANDLE &&
                (fn.vkGetPhysicalDeviceSurfaceSupportKHR(devices[i], f, surface, &canPresent) != VK_SUCCESS || canPresent != VK_TRUE))
            {
                continue;
            }
            graphics = f;
            break;
        }
        // The swapchain extension (a window needs it)
        bool swapchainExtension = surface == VK_NULL_HANDLE;
        if (surface != VK_NULL_HANDLE)
        {
            u32 extensionCount = 0;
            fn.vkEnumerateDeviceExtensionProperties(devices[i], nullptr, &extensionCount, nullptr);
            std::vector<VkExtensionProperties> offered(extensionCount);
            fn.vkEnumerateDeviceExtensionProperties(devices[i], nullptr, &extensionCount, offered.data());
            for (const auto& extension : offered)
            {
                swapchainExtension = swapchainExtension || std::strcmp(extension.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0;
            }
        }
        const u32 queueTimestampBits = graphics < families ? family[graphics].timestampValidBits : 0;

        // Both target formats are drawn into, sampled, written by compute shaders and copied
        constexpr VkFormatFeatureFlags needed = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
                                                VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT | VK_FORMAT_FEATURE_TRANSFER_SRC_BIT |
                                                VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
        bool formatsOk = true;
        for (const VkFormat wanted : {TargetFormat, DepthFormat})
        {
            VkFormatProperties format{};
            fn.vkGetPhysicalDeviceFormatProperties(devices[i], wanted, &format);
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
        else if (features12.timelineSemaphore != VK_TRUE)
        {
            why = "no timeline semaphores";
        }
        else if (graphics == families)
        {
            why = anyGraphics ? "no graphics queue that can present to the window" : "no graphics queue";
        }
        else if (!swapchainExtension)
        {
            why = "no swapchain extension";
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
            physical = devices[i];
            queueFamily = graphics;
            deviceName = properties.deviceName;
            vendorId = properties.vendorID;
            // A target is drawn into with no attachments, so the framebuffer's limits apply too
            maxImageSize = std::min({properties.limits.maxImageDimension2D, properties.limits.maxFramebufferWidth,
                                      properties.limits.maxFramebufferHeight});
            fragmentStores = drawFeatures;
            timestampBits = queueTimestampBits;
            maxPushConstants = properties.limits.maxPushConstantsSize;
            timestampPeriod = properties.limits.timestampPeriod;
            maxStorageRange = properties.limits.maxStorageBufferRange;
            // Staged data goes at offsets the device accepts for a uniform and a storage buffer
            stagingAlignment = std::max<VkDeviceSize>({256, limits.minUniformBufferOffsetAlignment, limits.minStorageBufferOffsetAlignment});
        }
    }

    if (physical == VK_NULL_HANDLE)
    {
        skipReason_ = "no Vulkan device can do it (needs Vulkan 1.3 with synchronization2 and a graphics queue)";
        return false;
    }
    fn.vkGetPhysicalDeviceMemoryProperties(physical, &memory);
    std::fprintf(stderr, "graphics: Vulkan: using %s\n", deviceName.c_str());
    return true;
}

// Which blending paths the GPU offers and the one taken (vulkanblend.h; PS2_VULKAN_BLEND forces one and PS2_VULKAN_HIDE takes
// capabilities out of the list, for the tests and the testers). Every step is logged
void VulkanGpu::QueryBlending(const std::vector<std::string>& extensions)
{
    const bool interlockExtension = Has(extensions, VK_EXT_FRAGMENT_SHADER_INTERLOCK_EXTENSION_NAME);
    const bool orderExtension = Has(extensions, VK_EXT_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_EXTENSION_NAME) ||
                                Has(extensions, VK_ARM_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_EXTENSION_NAME);
    const bool localReadExtension = Has(extensions, VK_KHR_DYNAMIC_RENDERING_LOCAL_READ_EXTENSION_NAME);

    VkPhysicalDeviceFragmentShaderInterlockFeaturesEXT interlock{};
    interlock.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT;
    VkPhysicalDeviceRasterizationOrderAttachmentAccessFeaturesEXT order{};
    order.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_FEATURES_EXT;
    VkPhysicalDeviceDynamicRenderingLocalReadFeatures localRead{};
    localRead.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_LOCAL_READ_FEATURES;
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
    if (localReadExtension)
    {
        localRead.pNext = chain;
        chain = &localRead;
    }
    VkPhysicalDeviceFeatures2 features{};
    features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    features.pNext = chain;
    fn.vkGetPhysicalDeviceFeatures2(physical, &features);

    pixelInterlock = interlockExtension && interlock.fragmentShaderPixelInterlock == VK_TRUE;
    rasterizationOrder = orderExtension && order.rasterizationOrderColorAttachmentAccess == VK_TRUE;
    this->localRead = localReadExtension && localRead.dynamicRenderingLocalRead == VK_TRUE;
    dualSource = features.features.dualSrcBlend == VK_TRUE;

    BlendCaps caps;
    caps.interlock = pixelInterlock;
    caps.attachment = rasterizationOrder && this->localRead;
    caps.stores = fragmentStores;
    caps.vendor = vendorId;
#ifdef _WIN32
    caps.windows = true;
#endif
    std::fprintf(stderr,
                 "graphics: Vulkan: blending: pixel interlock %s, rasterization order attachment access %s, local read of attachments %s, "
                 "fragment shader stores %s, dual-source %s\n",
                 pixelInterlock ? "yes" : "no", rasterizationOrder ? "yes" : "no", this->localRead ? "yes" : "no",
                 fragmentStores ? "yes" : "no", dualSource ? "yes" : "no");
    std::vector<std::string> reasons;
    blendPath = ChooseBlendPath(caps, std::getenv("PS2_VULKAN_BLEND"), std::getenv("PS2_VULKAN_HIDE"), BlendOverrides(), &reasons);
    for (const std::string& line : reasons)
    {
        std::fprintf(stderr, "graphics: Vulkan: blending: %s\n", line.c_str());
    }
    if (blendPath == BlendPath::None)
    {
        blendReason = reasons.empty() ? "the GPU has no way to read the pixel it draws" : reasons.back();
    }
    std::fprintf(stderr, "graphics: Vulkan: blending: the path is %s\n", BlendPathName(blendPath));
}

bool VulkanGpu::MakeLogicalDevice(bool renderer)
{
    u32 count = 0;
    fn.vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> list(count);
    fn.vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, list.data());
    std::vector<std::string> extensions;
    for (const auto& extension : list)
    {
        extensions.push_back(extension.extensionName);
    }
    QueryBlending(extensions);
    drawReady = blendPath != BlendPath::None;
    if (renderer && !drawReady)
    {
        skipReason_ = blendReason;
        std::fprintf(stderr, "graphics: Vulkan: %s: not used for drawing\n", skipReason_.c_str());
        return false;
    }
    // What the path turns on in the device: the interlock feature, or the attachment access and the local read, and the stores
    const bool useInterlock = blendPath == BlendPath::PixelInterlock;
    const bool useAttachment = blendPath == BlendPath::RasterizationOrder;
    const bool useStores = blendPath == BlendPath::PixelInterlock || blendPath == BlendPath::Feedback || blendPath == BlendPath::CopyOfTarget;

    const f32 priority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo{};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = queueFamily;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;

    VkPhysicalDeviceFragmentShaderInterlockFeaturesEXT interlock{};
    interlock.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT;
    interlock.fragmentShaderPixelInterlock = VK_TRUE;
    VkPhysicalDeviceRasterizationOrderAttachmentAccessFeaturesEXT order{};
    order.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_FEATURES_EXT;
    order.rasterizationOrderColorAttachmentAccess = VK_TRUE;
    VkPhysicalDeviceDynamicRenderingLocalReadFeatures localReadFeature{};
    localReadFeature.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_LOCAL_READ_FEATURES;
    localReadFeature.dynamicRenderingLocalRead = VK_TRUE;
    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.synchronization2 = VK_TRUE;
    features13.dynamicRendering = VK_TRUE;
    // Only the structures of what the path uses go in the chain
    void* chain = nullptr;
    if (useInterlock)
    {
        interlock.pNext = chain;
        chain = &interlock;
    }
    if (useAttachment)
    {
        order.pNext = chain;
        chain = &order;
        localReadFeature.pNext = chain;
        chain = &localReadFeature;
    }
    features13.pNext = chain;
    VkPhysicalDeviceVulkan12Features features12{};
    features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    features12.timelineSemaphore = VK_TRUE;
    features12.pNext = &features13;
    VkPhysicalDeviceFeatures2 features2{};
    features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    features2.features.fragmentStoresAndAtomics = useStores ? VK_TRUE : VK_FALSE;
    features2.pNext = &features12;
    std::vector<const char*> enabledExtensions;
    if (useInterlock)
    {
        enabledExtensions.push_back(VK_EXT_FRAGMENT_SHADER_INTERLOCK_EXTENSION_NAME);
    }
    if (useAttachment)
    {
        enabledExtensions.push_back(Has(extensions, VK_EXT_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_EXTENSION_NAME)
                                        ? VK_EXT_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_EXTENSION_NAME
                                        : VK_ARM_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_EXTENSION_NAME);
        enabledExtensions.push_back(VK_KHR_DYNAMIC_RENDERING_LOCAL_READ_EXTENSION_NAME);
    }
    if (surface != VK_NULL_HANDLE)
    {
        enabledExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }
    VkDeviceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    info.pNext = &features2;
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queueInfo;
    info.enabledExtensionCount = static_cast<u32>(enabledExtensions.size());
    info.ppEnabledExtensionNames = enabledExtensions.data();
    if (!Check(fn.vkCreateDevice(physical, &info, nullptr, &device), "vkCreateDevice"))
    {
        return false;
    }

    bool loaded = true;
#define X(name)                                                                              \
    fn.name = reinterpret_cast<PFN_##name>(fn.vkGetDeviceProcAddr(device, #name));           \
    if (fn.name == nullptr)                                                                  \
    {                                                                                        \
        std::fprintf(stderr, "graphics: Vulkan: the driver has no %s\n", #name);             \
        loaded = false;                                                                      \
    }
    PS2_VK_DEVICE_FUNCTIONS(X)
    if (surface != VK_NULL_HANDLE)
    {
        PS2_VK_SWAPCHAIN_FUNCTIONS(X)
    }
#undef X
    if (!loaded)
    {
        return false;
    }
    swapchain = surface != VK_NULL_HANDLE;
    fn.vkGetDeviceQueue(device, queueFamily, 0, &queue);

    VkSemaphoreTypeCreateInfo timeline{};
    timeline.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
    timeline.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
    VkSemaphoreCreateInfo semaphore{};
    semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    semaphore.pNext = &timeline;
    if (!Check(fn.vkCreateSemaphore(device, &semaphore, nullptr, &presented), "vkCreateSemaphore"))
    {
        return false;
    }
    barriers_ = std::make_unique<Vk::BarrierTracker>(fn.vkCmdPipelineBarrier2);
    MakePipelineCache();
    return true;
}

// ---- Making it, and letting it go

std::shared_ptr<VulkanGpu> VulkanGpu::Make(bool renderer, SDL_Window* window, std::string* skipReason)
{
    std::shared_ptr<VulkanGpu> gpu(new VulkanGpu);
    gpu->validation = ValidationWanted();
    const bool ok = gpu->LoadLibrary() && gpu->MakeInstance(window) && gpu->ChoosePhysicalDevice(renderer) && gpu->MakeLogicalDevice(renderer);
    if (!ok)
    {
        if (skipReason != nullptr)
        {
            *skipReason = gpu->skipReason_;
        }
        return nullptr;
    }
    return gpu;
}

std::shared_ptr<VulkanGpu> VulkanGpu::Shared(SDL_Window* window, std::string* skipReason)
{
    static std::mutex lock;
    static std::weak_ptr<VulkanGpu> alive;
    std::lock_guard<std::mutex> guard(lock);
    if (std::shared_ptr<VulkanGpu> gpu = alive.lock())
    {
        return gpu;
    }
    std::shared_ptr<VulkanGpu> gpu = Make(true, window, skipReason);
    alive = gpu;
    return gpu;
}

void VulkanGpu::DestroySurface()
{
    if (surface != VK_NULL_HANDLE)
    {
        SDL_Vulkan_DestroySurface(instance, surface, nullptr);
        surface = VK_NULL_HANDLE;
    }
}

VulkanGpu::~VulkanGpu()
{
    if (device != VK_NULL_HANDLE)
    {
        fn.vkDeviceWaitIdle(device);
        SavePipelineCache();
        if (pipelineCache != VK_NULL_HANDLE)
        {
            fn.vkDestroyPipelineCache(device, pipelineCache, nullptr);
        }
        if (presented != VK_NULL_HANDLE)
        {
            fn.vkDestroySemaphore(device, presented, nullptr);
        }
        fn.vkDestroyDevice(device, nullptr);
    }
    DestroySurface();
    if (messenger_ != VK_NULL_HANDLE)
    {
        fn.vkDestroyDebugUtilsMessengerEXT(instance, messenger_, nullptr);
    }
    if (instance != VK_NULL_HANDLE)
    {
        fn.vkDestroyInstance(instance, nullptr);
    }
    if (sdlLibrary_)
    {
        SDL_Vulkan_UnloadLibrary();
    }
    if (library_ != nullptr)
    {
        SDL_UnloadObject(static_cast<SDL_SharedObject*>(library_));
    }
}
}
