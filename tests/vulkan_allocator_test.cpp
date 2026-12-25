// The Vulkan device's memory sub-allocator (ps2-native-runtime/hw/hw/vulkanalloc.h) with no GPU: the range allocator against a
// model that marks every byte, and the device memory allocator against a fake that counts what it is asked for.
#include "hw/vulkanalloc.h"
#include "vulkan_test_support.h"

#include <cstring>
#include <map>
#include <vector>

namespace
{
using namespace NativeGraphics::Vk;
using VkTest::Random;

// A model of one block: every byte is free or taken, to check the allocator's answers against
struct Model
{
    explicit Model(u64 size) : taken(size, 0) {}
    bool Free(u64 offset, u64 size) const
    {
        for (u64 i = offset; i < offset + size; i++)
        {
            if (taken[i] != 0)
            {
                return false;
            }
        }
        return true;
    }
    void Set(u64 offset, u64 size, u8 value) { std::memset(&taken[offset], value, size); }
    std::vector<u8> taken;
};

void TestRanges()
{
    // A whole block, one piece at a time
    RangeAllocator block(1024);
    CHECK(block.Empty() && block.Gaps() == 1 && block.FreeBytes() == 1024);
    u64 a = 99;
    u64 b = 99;
    u64 c = 99;
    CHECK(block.Allocate(100, 1, &a) && a == 0);
    CHECK(block.Allocate(100, 64, &b) && b == 128);
    CHECK(block.Allocate(24, 1, &c) && c == 100);
    CHECK(block.FreeBytes() == 1024 - 224);
    // Alignment must be a power of two, and a piece has a size
    u64 junk = 0;
    CHECK(!block.Allocate(8, 3, &junk));
    CHECK(!block.Allocate(0, 1, &junk));
    CHECK(!block.Allocate(8, 0, &junk));
    // Too big
    CHECK(!block.Allocate(1000, 1, &junk));
    // Freed pieces join their neighbours: all of it is one gap again
    CHECK(block.Free(b, 100));
    CHECK(block.Free(a, 100));
    CHECK(block.Free(c, 24));
    CHECK(block.Empty() && block.Gaps() == 1);
    // Freeing what isn't allocated changes nothing
    CHECK(!block.Free(0, 10));
    CHECK(!block.Free(2000, 10));
    CHECK(block.Empty());

    // The tightest gap is taken: a 16 byte hole and a 64 byte hole, a 10 byte piece goes in the 16
    RangeAllocator holes(256);
    u64 pieces[5] = {};
    CHECK(holes.Allocate(16, 1, &pieces[0]) && holes.Allocate(8, 1, &pieces[1]) && holes.Allocate(64, 1, &pieces[2]) &&
          holes.Allocate(8, 1, &pieces[3]));
    CHECK(holes.Free(pieces[0], 16) && holes.Free(pieces[2], 64));
    u64 fit = 0;
    CHECK(holes.Allocate(10, 1, &fit) && fit == pieces[0]);

    // Random work against the model: no two pieces overlap, alignments hold, the free count is right, and giving everything
    // back leaves one gap
    Random random(12345);
    RangeAllocator ranges(1 << 16);
    Model model(1 << 16);
    struct Piece
    {
        u64 offset;
        u64 size;
    };
    std::vector<Piece> live;
    u64 inUse = 0;
    bool overlaps = false;
    bool misaligned = false;
    for (int step = 0; step < 20000; step++)
    {
        if (live.empty() || (random.Below(100) < 55 && live.size() < 400))
        {
            const u64 size = 1 + random.Below(900);
            const u64 alignment = 1ull << random.Below(9);
            u64 offset = 0;
            if (ranges.Allocate(size, alignment, &offset))
            {
                overlaps = overlaps || !model.Free(offset, size);
                misaligned = misaligned || (offset % alignment) != 0 || offset + size > (1 << 16);
                model.Set(offset, size, 1);
                live.push_back({offset, size});
                inUse += size;
            }
        }
        else
        {
            const size_t which = random.Below(static_cast<u32>(live.size()));
            const Piece piece = live[which];
            live[which] = live.back();
            live.pop_back();
            CHECK(ranges.Free(piece.offset, piece.size));
            model.Set(piece.offset, piece.size, 0);
            inUse -= piece.size;
        }
        if (ranges.FreeBytes() != (1 << 16) - inUse)
        {
            CHECK(ranges.FreeBytes() == (1 << 16) - inUse);
            break;
        }
    }
    CHECK(!overlaps);
    CHECK(!misaligned);
    for (const Piece& piece : live)
    {
        CHECK(ranges.Free(piece.offset, piece.size));
    }
    CHECK(ranges.Empty() && ranges.Gaps() == 1);
}

// The device memory allocator with a fake backend: memory objects are numbers, host memory is a buffer
struct Fake
{
    u32 allocations = 0;
    u32 releases = 0;
    u32 live = 0;
    u64 nextHandle = 1;
    std::map<u64, std::vector<u8>> host;
    std::map<u64, u32> typeOf;

    MemoryBackend Backend()
    {
        MemoryBackend backend;
        backend.allocate = [this](u32 type, VkDeviceSize size, VkDeviceMemory* memory) {
            allocations++;
            live++;
            const u64 handle = nextHandle++;
            typeOf[handle] = type;
            host[handle].assign(size, 0);
            *memory = reinterpret_cast<VkDeviceMemory>(handle);
            return true;
        };
        backend.release = [this](VkDeviceMemory memory) {
            releases++;
            live--;
            host.erase(reinterpret_cast<u64>(memory));
        };
        backend.map = [this](VkDeviceMemory memory, void** mapped) {
            *mapped = host[reinterpret_cast<u64>(memory)].data();
            return true;
        };
        return backend;
    }
};

VkPhysicalDeviceMemoryProperties Properties()
{
    // Type 0: device local only; type 1: host visible, coherent; type 2: host visible, coherent, cached
    VkPhysicalDeviceMemoryProperties properties{};
    properties.memoryTypeCount = 3;
    properties.memoryTypes[0].propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    properties.memoryTypes[1].propertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    properties.memoryTypes[2].propertyFlags =
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
    return properties;
}

VkMemoryRequirements Need(u64 size, u64 alignment, u32 types = 7)
{
    VkMemoryRequirements need{};
    need.size = size;
    need.alignment = alignment;
    need.memoryTypeBits = types;
    return need;
}

void TestDeviceMemory()
{
    Fake fake;
    {
        DeviceAllocator allocator(Properties(), fake.Backend(), 1 << 20);

        // Many small pieces share a block: a thousand 4 KB images take 4 MB, four 1 MB blocks (not a thousand objects)
        std::vector<MemoryPiece> images;
        for (int i = 0; i < 1000; i++)
        {
            MemoryPiece piece;
            CHECK(allocator.Allocate(Need(4096, 256), MemoryUse::Device, true, &piece));
            CHECK(piece.offset % 256 == 0 && piece.mapped == nullptr && !piece.dedicated);
            images.push_back(piece);
        }
        CHECK(allocator.Pieces() == 1000 && allocator.BytesInUse() == 1000u * 4096);
        CHECK(fake.allocations == 4);
        CHECK(allocator.MemoryObjects() == fake.live);

        // A resource of another memory type allowed, or of optimal against linear tiling, doesn't share a block (the buffer-image
        // granularity is kept by keeping them apart)
        MemoryPiece buffer;
        CHECK(allocator.Allocate(Need(4096, 256), MemoryUse::Device, false, &buffer));
        CHECK(fake.allocations == 5);
        allocator.Free(buffer);

        // The device type is chosen for a device piece, a host visible coherent one for the CPU's, cached for a readback
        MemoryPiece upload;
        MemoryPiece readback;
        CHECK(allocator.Allocate(Need(1 << 16, 64), MemoryUse::Upload, false, &upload));
        CHECK(allocator.Allocate(Need(1 << 16, 64), MemoryUse::Readback, false, &readback));
        CHECK(upload.mapped != nullptr && readback.mapped != nullptr);
        CHECK(fake.typeOf[reinterpret_cast<u64>(upload.memory)] == 1);
        CHECK(fake.typeOf[reinterpret_cast<u64>(readback.memory)] == 2);
        CHECK(fake.typeOf[reinterpret_cast<u64>(images[0].memory)] == 0);
        // Two host pieces are different bytes
        std::memset(upload.mapped, 0xAB, upload.size);
        std::memset(readback.mapped, 0xCD, readback.size);
        CHECK(static_cast<u8*>(upload.mapped)[100] == 0xAB && static_cast<u8*>(readback.mapped)[100] == 0xCD);
        allocator.Free(upload);
        allocator.Free(readback);

        // A big piece has memory of its own, and gives it back when freed
        const u32 before = fake.live;
        MemoryPiece big;
        CHECK(allocator.Allocate(Need(600 * 1024, 1), MemoryUse::Device, true, &big));
        CHECK(big.dedicated && big.offset == 0 && fake.live == before + 1);
        allocator.Free(big);
        CHECK(fake.live == before);

        // A type the resource doesn't allow, and a piece of no size, are refused
        MemoryPiece none;
        CHECK(!allocator.Allocate(Need(4096, 1, 0), MemoryUse::Device, true, &none));
        CHECK(!allocator.Allocate(Need(0, 1), MemoryUse::Device, true, &none));
        // A piece given back twice is noticed and changes nothing
        MemoryPiece twice;
        CHECK(allocator.Allocate(Need(512, 16), MemoryUse::Device, true, &twice));
        allocator.Free(twice);
        const u32 piecesAfter = allocator.Pieces();
        allocator.Free(twice);
        CHECK(allocator.Pieces() == piecesAfter);

        // Everything given back: each kind of memory keeps one block for its next piece (device images, device buffers, the
        // CPU's upload memory and its readback memory: four), the rest is let go of
        for (const MemoryPiece& piece : images)
        {
            allocator.Free(piece);
        }
        CHECK(allocator.Pieces() == 0 && allocator.BytesInUse() == 0);
        CHECK(fake.live == 4);

        // A new piece after that needs no new memory object
        const u32 allocationsBefore = fake.allocations;
        MemoryPiece again;
        CHECK(allocator.Allocate(Need(4096, 256), MemoryUse::Device, true, &again));
        CHECK(fake.allocations == allocationsBefore);
        allocator.Free(again);
    }
    // The allocator gone: its memory is let go of
    CHECK(fake.live == 0);
    CHECK(fake.allocations == fake.releases);
}
}

int main()
{
    TestRanges();
    TestDeviceMemory();
    if (VkTest::g_failures != 0)
    {
        std::fprintf(stderr, "vulkan_allocator_test: %d failed\n", VkTest::g_failures);
        return 1;
    }
    std::printf("vulkan_allocator_test: passed\n");
    return 0;
}
