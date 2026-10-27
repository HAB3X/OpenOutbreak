// The RE4 pack's Ganado (packs/re4/re4_ganado.h): the sequence keys its routines read (packs/re4/re4_motion_player.h) as the
// PS2's em10.dat lays them out
#include "../re4_ganado.h"

#include <cstdio>
#include <vector>

namespace
{
int g_failures = 0;

void Check(bool ok, const char* what)
{
    if (!ok)
    {
        std::printf("FAIL: %s\n", what);
        g_failures++;
    }
}

void SequenceKeys()
{
    // em10.dat's 0x87 (the grab), its key 24: the free bits (2, the catch frame), the sound (1: number 0), the frame (24 in 64ths)
    std::vector<std::uint8_t> bytes = {1, 0, 0, 0, 2, 1, 0x00, 0x06};
    re4::Sequence sequence;
    std::string error;
    Check(sequence.Parse(bytes, error), "a one-key sequence parses");
    Check(sequence.keys.size() == 1 && sequence.keys[0].free == 2, "the key's free bits are its first byte");
    Check(sequence.keys.size() == 1 && sequence.keys[0].sound == 1, "the key's sound is its second byte");
    Check(sequence.keys.size() == 1 && sequence.keys[0].frame == 24 * 64, "the key's frame is its last two bytes");
}

}  // namespace

int main()
{
    SequenceKeys();
    if (g_failures)
    {
        std::printf("%d failed\n", g_failures);
        return 1;
    }
    std::printf("re4_ganado_test: all passed\n");
    return 0;
}
