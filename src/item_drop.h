// What dragging an item of the status screen onto something does, worked out one small step at a time.
//
// The game's item screen is driven by its own cursors and the confirm button: to combine two items by hand a player puts the cursor on
// the first item, confirms (a list of actions opens), moves to "Combine", confirms (the game asks for the second item), moves to the
// second item and confirms. A drag-and-drop does those same steps for the player: it writes each cursor and presses confirm, and waits
// for the game to reach the next list before going on. Nothing of the game's is skipped, so the game still makes every check it makes
// (whether the two items combine at all, whether the character is free to act) and plays its own sounds.
//
// This file is the plan alone: it is told what the screen looks like now (Menu) and answers what to write and press (Step). It reads no
// game memory itself, so tests/item_drop_test.cpp runs it against a stand-in for the game. src/menus_play.cpp reads the real screen
// and carries the answers out.
#pragma once

#include <cstdint>

namespace ItemDrop
{
// The item screen as the plan needs to see it (the names are the decompilation's: gMenu.part, gMenu.partStep, gItemCursor)
struct Menu
{
    uint8_t part = 0;      // which part of the screen has the controls: 1 the items
    uint8_t partStep = 0;  // 0 the cursor is on the items, 1 an item's list of actions is open
    uint8_t depth = 0;     // how many lists are open: 1 the actions, 2 the action's own question (Combine's "with which item?")
    uint8_t listKind = 0;  // which list of actions is up (0x0F, 0x10 and 0x11 are the lists for a partner's item, not actions)
    uint8_t kinds[8] = {}; // what each row of the list of actions does (Combine is 4)
    uint8_t player = 0;    // the player's own number
};

// What to do this vertical blank: each `set...` says whether the value beside it is to be written
struct Step
{
    bool setShown = false;  // whose items the screen shows (gUiScreen->sel)
    uint8_t shown = 0;
    bool setItem = false;   // the item the cursor is on (gItemCursor.item)
    uint8_t item = 0;
    bool setAction = false; // the row of the list of actions (gItemCursor.action)
    uint8_t action = 0;
    bool setTarget = false; // the second item Combine asks for (gItemCursor.target)
    uint8_t target = 0;
    uint32_t press = 0;     // the PS2 buttons to press (src/pointer.h's Button bits; 0: none)
};

// What a drop asks for
enum class Kind
{
    Combine, // one of the player's own items dropped on another: combine the first with the second
    Present, // one of the player's own items dropped on a partner's items: hold it out to be taken (the game's own Square)
    Request, // a partner's item dropped on the player's own items: ask the partner for it (the game's own question opens)
};

// The row of an action list that does `kind` (-1 when no row does). A list ends at its first 0: no row comes after it
int RowOfKind(const uint8_t (&kinds)[8], uint8_t kind);

class Plan
{
public:
    // A new plan. `from` and `to` are item numbers in a character's pockets (0 to 3; 4 the panel beside them); `who` is the partner
    // for Present and Request (their player number)
    void Start(Kind kind, int from, int to, int who);
    // Whether a plan is under way (the screen takes no other mouse input until it is over)
    bool Running() const { return m_stage != Stage::Idle; }
    // One vertical blank: what to write and press now (nothing while it waits for the game)
    Step Advance(const Menu& menu);
    // Given up (the screen was closed)
    void Stop() { m_stage = Stage::Idle; }

    // The plan gives up when the game has not reached the list it waits for in this many vertical blanks (a second and a half): the
    // game refused the step (it played its own error sound) and there is nothing more to do
    static constexpr int PatienceBlanks = 90;
    // Vertical blanks left between two presses, so the game sees each as its own press (the pointer engine's own gap)
    static constexpr int PressGapBlanks = 10;
    // Combine's number among the kinds of action (the game's table of actions, D_006D8AB0, and its handler table D_006D8B30)
    static constexpr uint8_t CombineKind = 4;

private:
    enum class Stage
    {
        Idle,
        Pick,        // put the cursor on the first item and press
        WaitActions, // wait for the list of actions, then choose Combine
        WaitTarget,  // wait for "with which item?", then choose the second item
    };
    Stage m_stage = Stage::Idle;
    Kind m_kind = Kind::Combine;
    int m_from = 0, m_to = 0, m_who = 0;
    int m_waited = 0; // vertical blanks spent in this stage
};
}
