// The hardware renderer's records of the CPU's rectangle writes (ps2-native-runtime/hw/hw/partial_writes.h): no disc and no GPU needed
#include "partial_writes.h"

#include <bitset>
#include <cstdint>
#include <cstdio>
#include <vector>

static int g_failures = 0;
#define CHECK(condition)                                                              \
    do                                                                                \
    {                                                                                 \
        if (!(condition))                                                             \
        {                                                                             \
            std::printf("FAILED line %d: %s\n", __LINE__, #condition);                \
            g_failures++;                                                             \
        }                                                                             \
    } while (0)

// The fields of hwgs.cpp's PartialWrite that the records' rules use
struct Write
{
    std::uint32_t psm, bp, bw;
    struct
    {
        std::int32_t left, top, right, bottom;
    } rect;
    std::bitset<512> pages, valid;
};

static Write Upload(std::uint32_t psm, std::uint32_t bp, std::int32_t right, std::int32_t bottom, unsigned page)
{
    Write w = {psm, bp, 4, {0, 0, right, bottom}, {}, {}};
    w.pages.set(page);
    w.valid.set(page);
    return w;
}

// What hwgs.cpp does with each upload: the cap of 64 (the oldest half's valid pages forgotten, then the records with nothing left
// let go), then the fold, then the new record. `fold`: the fold is made (without it, the code before this fix).
static void Record(std::vector<Write>& writes, Write w, bool fold)
{
    if (writes.size() >= 64)
    {
        for (std::size_t i = 0; i < writes.size() / 2; i++)
        {
            writes[i].valid.reset();
        }
        NativeGraphics::PartialWrites::Drop(writes);
    }
    if (fold)
    {
        NativeGraphics::PartialWrites::FoldCovered(writes, w);
    }
    writes.push_back(w);
}

int main()
{
    // File 1's status screen: the same two pictures uploaded every frame for a minute into pages no draw reads from memory's copy,
    // so their merges never come (pages stay waiting)
    std::vector<Write> before, after;
    for (int frame = 0; frame < 60 * 60; frame++)
    {
        for (bool fold : {false, true})
        {
            std::vector<Write>& writes = fold ? after : before;
            Record(writes, Upload(0x13, 0x3000, 255, 63, 40), fold);          // (an 8-bit picture)
            Record(writes, Upload(0x00, 0x3100, 15, 15, 41), fold);           // (its palette)
        }
    }
    CHECK(before.size() == 2 * 60 * 60);          // (the old rule: the cap let none go, as each still waited for its merge)
    CHECK(after.size() == 2);

    // The older record's waiting and valid pages go to the one that covers it
    std::vector<Write> writes;
    Write small = Upload(0x13, 0x3000, 63, 31, 40);
    small.pages.set(42);
    writes.push_back(small);
    Write big = Upload(0x13, 0x3000, 255, 63, 40);
    CHECK(NativeGraphics::PartialWrites::FoldCovered(writes, big) == 1);
    CHECK(writes.empty() && big.pages.test(40) && big.pages.test(42) && big.valid.test(40));

    // A rectangle not inside the new one, or of another format, base or width, is kept: its merge copies pixels the new one does not
    writes = {Upload(0x13, 0x3000, 300, 10, 40), Upload(0x00, 0x3000, 15, 15, 40), Upload(0x13, 0x3020, 15, 15, 40)};
    Write other = Upload(0x13, 0x3000, 4, 4, 40);
    other.bw = 8;
    writes.push_back(other);
    Write upload = Upload(0x13, 0x3000, 255, 63, 40);
    CHECK(NativeGraphics::PartialWrites::FoldCovered(writes, upload) == 0);
    CHECK(writes.size() == 4);

    // A record is let go once nothing of it waits and local memory no longer has its rectangle right
    Write done = Upload(0x13, 0x3000, 15, 15, 40);
    done.pages.reset();
    Write waiting = done;
    waiting.pages.set(43);
    Write right = done;          // (merged, still right in local memory)
    done.valid.reset();
    writes = {done, waiting, right};
    NativeGraphics::PartialWrites::Drop(writes);
    CHECK(writes.size() == 2);

    if (g_failures == 0)
    {
        std::printf("partial writes: all checks passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
