// original_programs IN OUT: runs the original graphics programs on what the game would send them.
// IN: records of {program number, count of words} and the words. OUT: for each record, the count of packets the programs sent on to the
// graphics chip, then each packet as {count of quadwords} and its data.
#include "ee/gif.h"
#include "ee/vif.h"
#include "ee/vu.h"
#include "gs/gs.h"

#include <cstdio>
#include <memory>
#include <vector>

struct Packets final : Ee::Gif::Forward
{
    std::vector<u32> words;
    u32 count = 0;

    void Transfer(u32, const u8*, u32) override {}
    void Kick(const u8* memory, u32 address, u32 quadwords, u32) override
    {
        constexpr u32 Memory = 0x400;               // quadwords; a packet may run past the end to the start
        count++;
        words.push_back(quadwords);
        for (u32 i = 0; i < quadwords; i++)
        {
            const u32* from = reinterpret_cast<const u32*>(memory + (address + i) % Memory * 16);
            words.insert(words.end(), from, from + 4);
        }
    }
};

int main(int count, char** arguments)
{
    if (count != 3)
        return 2;
    FILE* in = fopen(arguments[1], "rb");
    FILE* out = fopen(arguments[2], "wb");
    if (!in || !out)
        return 2;
    auto chip = std::make_unique<Gs::Gs>();
    auto sender = std::make_unique<Ee::Gif>(*chip);
    auto processor = std::make_unique<Ee::Vu>(1);
    Ee::Vif feeder(1, *processor, sender.get());
    processor->xgkick = [&](u32 address) { sender->Kick(processor->data(), address); };
    Packets packets;
    sender->SetForward(&packets);
    u32 head[2];
    std::vector<u32> words;
    while (fread(head, sizeof head, 1, in) == 1)
    {
        words.resize(head[1]);
        if (fread(words.data(), 4, words.size(), in) != words.size())
            return 3;
        feeder.Process(words.data(), static_cast<u32>(words.size()));
        fwrite(&packets.count, 4, 1, out);
        fwrite(packets.words.data(), 4, packets.words.size(), out);
        packets.words.clear();
        packets.count = 0;
    }
    return fclose(out) == 0 ? 0 : 3;
}
