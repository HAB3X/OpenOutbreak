// Which weapon the mouse wheel goes to next: the choosing alone, with no game memory read, so tests/pc_input_test.cpp can check it.
#pragma once

#include <cstdint>

namespace QuickItems
{
constexpr int Pockets = 4; // the items a character carries in their own four pockets

// The pocket (0 to 3) of the weapon the wheel goes to, or -1 when there is no other weapon to go to.
// `items` are the item numbers in the four pockets (0: an empty pocket), `weapon` says which of them are weapons, `held` is the item
// in her hand (0: none) and `direction` is +1 for the next pocket along or -1 for the one before. From the held weapon's pocket the
// search goes round the pockets in that direction and stops at the first other weapon; with nothing in hand it starts before the
// first pocket (or after the last, going backwards)
inline int NextWeapon(const uint8_t (&items)[Pockets], const bool (&weapon)[Pockets], uint8_t held, int direction)
{
    int from = -1;
    for (int n = 0; n < Pockets; n++)
    {
        if (held != 0 && items[n] == held)
        {
            from = n;
        }
    }
    const int step = direction >= 0 ? 1 : -1;
    // With nothing in hand, the first step must land on pocket 0 going forwards and pocket 3 going backwards
    const int start = from >= 0 ? from : (step > 0 ? -1 : Pockets);
    for (int tried = 1; tried <= Pockets; tried++)
    {
        const int n = ((start + step * tried) % Pockets + Pockets) % Pockets;
        if (n != from && items[n] != 0 && weapon[n])
        {
            return n;
        }
    }
    return -1;
}
}
