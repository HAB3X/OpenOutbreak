#pragma once

// Device memory for the Vulkan device: a few large blocks cut into pieces, instead of one vkAllocateMemory per image and buffer
// (drivers allow only a few thousand allocations, and a game makes thousands of textures). No allocator library: this is the
// two small pieces the renderer needs (docs/vulkan.md).
//
// RangeAllocator cuts one block into aligned pieces and takes the pieces back; it knows nothing of Vulkan, so a test can run it
// alone. DeviceAllocator keeps blocks of device memory by memory type, and by whether the piece is for an image (optimal
// tiling) or a buffer: the two never share a block, which is how the device's buffer-image granularity is met without
// looking at it.

#include "common.h"

#include <vulkan/vulkan.h>

#include <functional>
#include <map>
#include <memory>
#include <vector>

namespace NativeGraphics::Vk
{
class RangeAllocator
{
public:
    explicit RangeAllocator(u64 size) { free_[0] = size; freeBytes_ = size; size_ = size; }

    // A piece of the size at an offset that is a multiple of the alignment (a power of two): the smallest free gap it fits, the
    // lowest offset of those
    bool Allocate(u64 size, u64 alignment, u64* offset);
    // Give a piece back (the same offset and size Allocate gave); false for a piece that isn't allocated (nothing changes)
    bool Free(u64 offset, u64 size);

    u64 Size() const { return size_; }
    u64 FreeBytes() const { return freeBytes_; }
    bool Empty() const { return freeBytes_ == size_; }
    // The gaps (a block with one gap is whole, none is full)
    size_t Gaps() const { return free_.size(); }

private:
    std::map<u64, u64> free_;
    u64 freeBytes_ = 0;
    u64 size_ = 0;
};

// What a piece of memory is for
enum class MemoryUse : u32
{
    // The GPU's own (images, buffers the shaders use)
    Device,
    // The CPU writes it, the GPU reads (staging): host visible, coherent, mapped for good
    Upload,
    // The GPU writes it, the CPU reads: host visible, coherent, mapped for good
    Readback,
};

struct MemoryPiece
{
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkDeviceSize offset = 0;
    VkDeviceSize size = 0;
    // The piece's own address when the memory is mapped (Upload, Readback)
    void* mapped = nullptr;
    // Which block it came from (private: Free uses it)
    u32 pool = 0;
    u32 block = 0;
    bool dedicated = false;
};

// What the allocator asks of the device (the device's own Vulkan calls; a test can give it fakes)
struct MemoryBackend
{
    std::function<bool(u32 memoryType, VkDeviceSize size, VkDeviceMemory* memory)> allocate;
    std::function<void(VkDeviceMemory memory)> release;
    std::function<bool(VkDeviceMemory memory, void** mapped)> map;
};

class DeviceAllocator
{
public:
    // blockSize: the size of each block; a request over a quarter of it gets its own memory object
    DeviceAllocator(const VkPhysicalDeviceMemoryProperties& properties, MemoryBackend backend, VkDeviceSize blockSize);
    ~DeviceAllocator();

    // optimal: the piece is for an image of optimal tiling. False when no memory type fits or the device is out of memory
    bool Allocate(const VkMemoryRequirements& need, MemoryUse use, bool optimal, MemoryPiece* piece);
    void Free(const MemoryPiece& piece);

    // What it holds now: memory objects (vkAllocateMemory calls not yet released), pieces, and bytes in pieces
    u32 MemoryObjects() const { return memoryObjects_; }
    u32 Pieces() const { return pieces_; }
    u64 BytesInUse() const { return bytesInUse_; }
    // The most memory objects it has had at once, and all it has asked the device for
    u32 PeakMemoryObjects() const { return peakObjects_; }
    u32 TotalAllocations() const { return totalAllocations_; }

private:
    struct Block
    {
        VkDeviceMemory memory = VK_NULL_HANDLE;
        void* mapped = nullptr;
        bool dedicated = false;
        std::unique_ptr<RangeAllocator> ranges;
    };

    struct Pool
    {
        u32 memoryType = 0;
        bool optimal = false;
        bool mapped = false;
        std::vector<Block> blocks;
    };

    static bool FindType(const VkPhysicalDeviceMemoryProperties& properties, u32 allowed, MemoryUse use, u32* type);
    bool NewMemory(Pool& pool, VkDeviceSize size, Block* block);
    void ReleaseMemory(Block& block);

    VkPhysicalDeviceMemoryProperties properties_;
    MemoryBackend backend_;
    VkDeviceSize blockSize_;
    std::vector<Pool> pools_;
    u32 memoryObjects_ = 0;
    u32 peakObjects_ = 0;
    u32 totalAllocations_ = 0;
    u32 pieces_ = 0;
    u64 bytesInUse_ = 0;
};
}
