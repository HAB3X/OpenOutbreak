// Two things the mouse does in a menu that take more than one moment to tell: a double-click, and a drag. Both are worked out here
// from plain numbers (places in the game's 640 x 448 picture, and time counted in vertical blanks, 60 a second), with no game memory
// read, so tests/pointer_gesture_test.cpp can check them without a game. The pointer engine (src/pointer.cpp) and the Online screens
// (src/native_online.cpp) ask them what to do with each click.
#pragma once

#include <cmath>
#include <cstdint>

namespace Pointer
{
// A double-click chooses once.
//
// Why it is needed: in these menus one click already chooses the item under the pointer (the owner's rule of 8 December). A player
// used to double-clicking a list row would then choose the row with the first click, and the second click would land on whatever the
// next screen put under the pointer: a scenario started by accident, a question answered. So the second click of a double-click is
// dropped when the first click already opened another screen. When the screen is still the same one (a key of the software keyboard
// typed twice, a scroll arrow clicked twice) both clicks count, as before.
class ClickGate
{
public:
    // Two clicks this close in time and place are one double-click (half a second, and 8 pixels of the picture: the usual desktop values)
    static constexpr int DoubleBlanks = 30;
    static constexpr float DoublePixels = 8.0f;

    // Asked for every click, in order. `blank` is the count of vertical blanks so far, `screen` a number that is the same only while
    // the same screen with the same items is up, and `acted` whether this click does something (it chooses an item or presses a
    // button; a click on an empty place does not). True when the click is to be dropped: it is the second half of a double-click
    // whose first half already changed the screen.
    bool Drop(float x, float y, uint32_t blank, uint32_t screen, bool acted)
    {
        const bool close = m_have && blank - m_blank <= static_cast<uint32_t>(DoubleBlanks) &&
                           std::hypot(x - m_x, y - m_y) <= DoublePixels;
        const bool drop = close && m_acted && screen != m_screen;
        // A dropped click is forgotten: the click after it is judged against nothing, so a triple click is not dropped twice
        m_have = !drop;
        m_x = x;
        m_y = y;
        m_blank = blank;
        m_screen = screen;
        m_acted = acted;
        return drop;
    }

private:
    bool m_have = false; // whether there is an earlier click to compare with
    bool m_acted = false; // whether that click did something
    float m_x = 0, m_y = 0;
    uint32_t m_blank = 0;
    uint32_t m_screen = 0;
};

// A drag: the left button goes down on something that can be picked up, the pointer moves away with the button held, and the button
// comes up over something else.
//
// Why a click must wait: a click on an item normally acts at once. An item that can also be dragged cannot act the moment the button
// goes down, because the player may be about to drag it. So for those items the click acts when the button comes up without the
// pointer having moved far; if it moved far, it is a drag, and what is under the pointer at the release is where the item is dropped.
class DragTracker
{
public:
    // The pointer must move this many pixels of the picture, with the button held, before a press counts as a drag and not a click
    // (a hand never holds a mouse perfectly still while clicking)
    static constexpr float StartPixels = 6.0f;

    enum class Result
    {
        Nothing, // no button came up this time
        Click,   // the button came up where it went down: act as a plain click at the place it went down
        Drop,    // the button came up after a drag: drop what was picked up at the place the pointer is now
    };

    // The button went down at (x, y) on something that can be picked up; `key` says what (the caller's own number for it)
    void Begin(float x, float y, int key)
    {
        m_held = true;
        m_moved = false;
        m_startX = m_x = x;
        m_startY = m_y = y;
        m_key = key;
    }

    // Called every vertical blank while a press is being followed, with where the pointer is now and whether the button is still down
    Result Update(float x, float y, bool buttonDown)
    {
        if (!m_held)
        {
            return Result::Nothing;
        }
        m_x = x;
        m_y = y;
        if (std::hypot(x - m_startX, y - m_startY) > StartPixels)
        {
            m_moved = true; // (and it stays a drag even if the pointer comes back to where it started)
        }
        if (buttonDown)
        {
            return Result::Nothing;
        }
        m_held = false;
        return m_moved ? Result::Drop : Result::Click;
    }

    // Given up without a click or a drop (the menu under the pointer went away)
    void Cancel() { m_held = false; }

    bool Held() const { return m_held; }        // a press is being followed
    bool Dragging() const { return m_held && m_moved; } // ... and it has become a drag
    int Key() const { return m_key; }           // what was picked up
    float StartX() const { return m_startX; }   // where the button went down
    float StartY() const { return m_startY; }
    float X() const { return m_x; }             // where the pointer was at the last update
    float Y() const { return m_y; }

private:
    bool m_held = false;
    bool m_moved = false;
    float m_startX = 0, m_startY = 0, m_x = 0, m_y = 0;
    int m_key = -1;
};
}
