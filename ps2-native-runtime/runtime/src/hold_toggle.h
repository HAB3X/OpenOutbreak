// Hold to toggle: a control that normally lasts only while its key is held (run, ready the weapon) is switched on by one press and off
// by the next, so the key need not be held down. The arithmetic alone, apart from the input code, so a test can check it
// (tests/hold_toggle_test.cpp in the game's repository).
#pragma once

#include <cstdint>

namespace Ps2
{
struct HoldLatch
{
    uint32_t latched = 0; // the buttons switched on now
    uint32_t wasHeld = 0; // the toggled buttons the player was pressing at the last update (to see a new press)
    int lastMode = -1;    // the game's mode at the last update (play, a menu...)

    // One update. `pressed` is every PS2 button the player is pressing now; `toggled` the buttons that are set to toggle in this
    // mode (0: none are); `mode` what the game is doing; `menus` whether the PC menus are up over the game.
    // Returns the buttons the game is to see: the toggled ones as their switches stand, the rest as pressed.
    uint32_t Apply(uint32_t pressed, uint32_t toggled, int mode, bool menus)
    {
        // A change of mode (the status screen opening, a cutscene) lets every switch go: a run left switched on would otherwise
        // carry into a menu as a held cancel button
        if (mode != lastMode)
        {
            latched = wasHeld = 0;
            lastMode = mode;
        }
        // A button no longer set to toggle is let go at once
        latched &= toggled;
        if (toggled == 0)
        {
            wasHeld = 0;
            return pressed;
        }
        // While the PC menus are up the game sees no switched-on button, and the switches are kept for when the menus close
        if (menus)
        {
            return pressed & ~latched;
        }
        const uint32_t held = pressed & toggled;
        latched ^= held & ~wasHeld; // each new press flips its switch
        wasHeld = held;
        return (pressed & ~toggled) | latched;
    }
};
}
