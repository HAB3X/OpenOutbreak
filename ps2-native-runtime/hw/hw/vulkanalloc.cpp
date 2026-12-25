#include "vulkanalloc.h"

#include <algorithm>
#include <cstdio>

namespace NativeGraphics::Vk
{
bool RangeAllocator::Allocate(u64 size, u64 alignment, u64* offset)
{
    if (size == 0 || alignment == 0 || (alignment & (alignment - 1)) != 0)
    {
        return false;
    }

    auto best = free_.end();
    u64 bestStart = 0;
    for (auto gap = free_.begin(); gap != free_.end(); ++gap)
    {
        const u64 start = (gap->first + alignment - 1) & ~(alignment - 1);
        if (start + size > gap->first + gap->second)
        {
            continue;
        }
        // The tightest gap, and of equal ones the lowest
        if (best == free_.end() || gap->second < best->second)
        {
            best = gap;
            bestStart = start;
        }
    }
    if (best == free_.end())
    {
        return false;
    }

    // The gap is split: what is before the piece (the alignment's gap) and what is after it stay free
    const u64 gapStart = best->first;
    const u64 gapEnd = best->first + best->second;
    free_.erase(best);
    if (bestStart > gapStart)
    {
        free_[gapStart] = bestStart - gapStart;
    }
    if (bestStart + size < gapEnd)
    {
        free_[bestStart + size] = gapEnd - (bestStart + size);
    }
    freeBytes_ -= size;
    *offset = bestStart;
    return true;
}

bool RangeAllocator::Free(u64 offset, u64 size)
{
    if (size == 0 || offset + size > size_)
    {
        return false;
    }

    // A piece that overlaps a free gap was never allocated (or is freed twice)
    auto next = free_.lower_bound(offset);
    if (next != free_.end() && next->first < offset + size)
    {
        return false;
    }
    if (next != free_.begin())
    {
        auto before = std::prev(next);
        if (before->first + before->second > offset)
        {
            return false;
        }
    }

    u64 start = offset;
    u64 length = size;
    // Joined to the gaps either side
    if (next != free_.end() && next->first == offset + size)
    {
        length += next->second;
        next = free_.erase(next);
    }
    if (next != free_.begin())
    {
        auto before = std::prev(next);
        if (before->first + before->second == offset)
        {
            start = before->first;
            length += before->second;
            free_.erase(before);
        }
    }
    free_[start] = length;
    freeBytes_ += size;
    return true;
}

DeviceAllocator::DeviceAllocator(const VkPhysicalDeviceMemoryProperties& properties, MemoryBackend backend, VkDeviceSize blockSize)
    : properties_(properties), backend_(std::move(backend)), blockSize_(blockSize)
{
}

DeviceAllocator::~DeviceAllocator()
{
    for (Pool& pool : pools_)
    {
        for (Block& block : pool.blocks)
        {
            if (block.memory != VK_NULL_HANDLE)
            {
                ReleaseMemory(block);
            }
        }
    }
}

// The first memory type the resource allows with what the use needs: a device piece in device local memory if there is a type
// for it, else any; the host's pieces in host visible, coherent memory (cached for a readback when there is such a type)
bool DeviceAllocator::FindType(const VkPhysicalDeviceMemoryProperties& properties, u32 allowed, MemoryUse use, u32* type)
{
    constexpr VkMemoryPropertyFlags HostAccess = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    VkMemoryPropertyFlags wanted[2] = {0, 0};
    VkMemoryPropertyFlags required = 0;
    switch (use)
    {
    case MemoryUse::Device:
        wanted[0] = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        break;
    case MemoryUse::Upload:
        required = HostAccess;
        wanted[0] = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        break;
    case MemoryUse::Readback:
        required = HostAccess;
        wanted[0] = VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
        break;
    }

    // With all the wanted flags first, then with only what is required
    for (u32 pass = 0; pass < 2; pass++)
    {
        const VkMemoryPropertyFlags flags = required | (pass == 0 ? wanted[0] : 0);
        for (u32 i = 0; i < properties.memoryTypeCount; i++)
        {
            if ((allowed & (1u << i)) != 0 && (properties.memoryTypes[i].propertyFlags & flags) == flags)
            {
                *type = i;
                return true;
            }
        }
    }
    return false;
}

bool DeviceAllocator::NewMemory(Pool& pool, VkDeviceSize size, Block* block)
{
    VkDeviceMemory memory = VK_NULL_HANDLE;
    totalAllocations_++;
    if (!backend_.allocate(pool.memoryType, size, &memory))
    {
        return false;
    }
    void* mapped = nullptr;
    if (pool.mapped && !backend_.map(memory, &mapped))
    {
        backend_.release(memory);
        return false;
    }
    memoryObjects_++;
    peakObjects_ = std::max(peakObjects_, memoryObjects_);
    block->memory = memory;
    block->mapped = mapped;
    block->ranges = std::make_unique<RangeAllocator>(size);
    return true;
}

void DeviceAllocator::ReleaseMemory(Block& block)
{
    // (unmapping goes with the memory being freed)
    backend_.release(block.memory);
    block.memory = VK_NULL_HANDLE;
    block.mapped = nullptr;
    block.dedicated = false;
    block.ranges.reset();
    memoryObjects_--;
}

bool DeviceAllocator::Allocate(const VkMemoryRequirements& need, MemoryUse use, bool optimal, MemoryPiece* piece)
{
    u32 type = 0;
    if (need.size == 0 || !FindType(properties_, need.memoryTypeBits, use, &type))
    {
        std::fprintf(stderr, "graphics: Vulkan: no memory type for %llu bytes\n", static_cast<unsigned long long>(need.size));
        return false;
    }

    const bool mapped = use != MemoryUse::Device;
    // Images and buffers apart (the granularity); the host's memory is all buffers
    const bool images = optimal && !mapped;
    u32 poolIndex = static_cast<u32>(pools_.size());
    for (u32 i = 0; i < pools_.size(); i++)
    {
        if (pools_[i].memoryType == type && pools_[i].optimal == images && pools_[i].mapped == mapped)
        {
            poolIndex = i;
            break;
        }
    }
    if (poolIndex == pools_.size())
    {
        Pool pool;
        pool.memoryType = type;
        pool.optimal = images;
        pool.mapped = mapped;
        pools_.push_back(std::move(pool));
    }
    Pool& pool = pools_[poolIndex];

    *piece = MemoryPiece{};
    piece->pool = poolIndex;
    piece->size = need.size;

    // A big piece has a memory object of its own (it would only waste a block's room)
    if (need.size > blockSize_ / 4)
    {
        Block block;
        if (!NewMemory(pool, need.size, &block))
        {
            std::fprintf(stderr, "graphics: Vulkan: out of device memory for %llu bytes\n", static_cast<unsigned long long>(need.size));
            return false;
        }
        // The block's range is the piece whole; the block is kept in the pool as long as the piece is
        u64 offset = 0;
        block.ranges->Allocate(need.size, 1, &offset);
        block.dedicated = true;
        pool.blocks.push_back(std::move(block));
        piece->block = static_cast<u32>(pool.blocks.size() - 1);
        piece->dedicated = true;
        piece->memory = pool.blocks.back().memory;
        piece->offset = 0;
        piece->mapped = pool.blocks.back().mapped;
        pieces_++;
        bytesInUse_ += need.size;
        return true;
    }

    const u64 alignment = std::max<u64>(need.alignment, 1);
    for (u32 b = 0; b < pool.blocks.size(); b++)
    {
        Block& block = pool.blocks[b];
        u64 offset = 0;
        // (a dedicated block is one piece whole)
        if (block.memory != VK_NULL_HANDLE && !block.dedicated && block.ranges->Allocate(need.size, alignment, &offset))
        {
            piece->block = b;
            piece->memory = block.memory;
            piece->offset = offset;
            piece->mapped = block.mapped != nullptr ? static_cast<u8*>(block.mapped) + offset : nullptr;
            pieces_++;
            bytesInUse_ += need.size;
            return true;
        }
    }

    // A new block (or a slot of a block that was let go of)
    Block block;
    if (!NewMemory(pool, blockSize_, &block))
    {
        std::fprintf(stderr, "graphics: Vulkan: out of device memory for a %llu byte block\n", static_cast<unsigned long long>(blockSize_));
        return false;
    }
    u64 offset = 0;
    block.ranges->Allocate(need.size, alignment, &offset);
    u32 index = static_cast<u32>(pool.blocks.size());
    for (u32 b = 0; b < pool.blocks.size(); b++)
    {
        if (pool.blocks[b].memory == VK_NULL_HANDLE)
        {
            index = b;
            break;
        }
    }
    if (index == pool.blocks.size())
    {
        pool.blocks.push_back(std::move(block));
    }
    else
    {
        pool.blocks[index] = std::move(block);
    }
    Block& made = pool.blocks[index];
    piece->block = index;
    piece->memory = made.memory;
    piece->offset = offset;
    piece->mapped = made.mapped != nullptr ? static_cast<u8*>(made.mapped) + offset : nullptr;
    pieces_++;
    bytesInUse_ += need.size;
    return true;
}

void DeviceAllocator::Free(const MemoryPiece& piece)
{
    if (piece.memory == VK_NULL_HANDLE || piece.pool >= pools_.size() || piece.block >= pools_[piece.pool].blocks.size())
    {
        return;
    }

    Pool& pool = pools_[piece.pool];
    Block& block = pool.blocks[piece.block];
    if (block.memory != piece.memory || !block.ranges->Free(piece.offset, piece.size))
    {
        std::fprintf(stderr, "graphics: Vulkan: a piece of memory given back that isn't allocated\n");
        return;
    }
    pieces_--;
    bytesInUse_ -= piece.size;

    // A block with nothing in it is let go of, unless it is the pool's last one with room (the next piece needs no new memory
    // object). A dedicated block always
    if (block.ranges->Empty())
    {
        u32 withMemory = 0;
        for (const Block& other : pool.blocks)
        {
            withMemory += other.memory != VK_NULL_HANDLE && !other.dedicated ? 1 : 0;
        }
        if (piece.dedicated || withMemory > 1)
        {
            ReleaseMemory(block);
        }
    }
}
}
