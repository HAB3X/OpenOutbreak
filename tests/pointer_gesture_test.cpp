// The double-click and the drag (src/pointer_gesture.h), and the drag-and-drop plan of the status screen (src/item_drop.h), without a
// game. Prints one line and returns nonzero on a failure.
#include "item_drop.h"
#include "pointer.h"
#include "pointer_gesture.h"

#include "check.h"

using Pointer::ClickGate;
using Pointer::DragTracker;

static void DoubleClicks()
{
    // A double-click on a row whose first click opened another screen: the second click is dropped
    {
        ClickGate gate;
        CHECK(!gate.Drop(100, 100, 1000, /*screen*/ 1, /*acted*/ true));
        CHECK(gate.Drop(101, 100, 1010, /*screen*/ 2, true));
        // ... and the click after that is a click again (a triple click is not dropped twice)
        CHECK(!gate.Drop(101, 100, 1020, 2, true));
    }
    // The same key of the software keyboard clicked twice quickly: the screen is the same, both count
    {
        ClickGate gate;
        CHECK(!gate.Drop(50, 50, 10, 7, true));
        CHECK(!gate.Drop(50, 50, 15, 7, true));
    }
    // Two clicks too far apart in time, or in place, are two clicks even across a change of screen
    {
        ClickGate gate;
        CHECK(!gate.Drop(50, 50, 10, 1, true));
        CHECK(!gate.Drop(50, 50, 10 + ClickGate::DoubleBlanks + 1, 2, true));
        CHECK(!gate.Drop(90, 50, 10 + ClickGate::DoubleBlanks + 5, 3, true));
    }
    // A first click that did nothing (on an empty place) drops nothing after it
    {
        ClickGate gate;
        CHECK(!gate.Drop(50, 50, 10, 1, false));
        CHECK(!gate.Drop(50, 50, 12, 2, true));
    }
}

static void Drags()
{
    // Down and up in one place: a click, at the place it went down
    {
        DragTracker drag;
        drag.Begin(100, 100, 3);
        CHECK(drag.Held() && !drag.Dragging());
        CHECK(drag.Update(102, 101, true) == DragTracker::Result::Nothing);
        CHECK(drag.Update(102, 101, false) == DragTracker::Result::Click);
        CHECK(!drag.Held() && drag.StartX() == 100 && drag.StartY() == 100 && drag.Key() == 3);
    }
    // Moved away with the button down: a drag, dropped where the pointer is at the release
    {
        DragTracker drag;
        drag.Begin(100, 100, 5);
        CHECK(drag.Update(100 + DragTracker::StartPixels + 1, 100, true) == DragTracker::Result::Nothing);
        CHECK(drag.Dragging());
        // (coming back to the start does not turn it into a click again)
        CHECK(drag.Update(100, 100, true) == DragTracker::Result::Nothing && drag.Dragging());
        CHECK(drag.Update(200, 150, false) == DragTracker::Result::Drop);
        CHECK(drag.X() == 200 && drag.Y() == 150 && !drag.Held());
    }
    // Nothing followed: nothing comes of an update; a cancelled press gives neither a click nor a drop
    {
        DragTracker drag;
        CHECK(drag.Update(1, 1, false) == DragTracker::Result::Nothing);
        drag.Begin(10, 10, 1);
        drag.Cancel();
        CHECK(drag.Update(90, 90, false) == DragTracker::Result::Nothing);
    }
}

// A stand-in for the game's item screen, as the decompilation's ItemMenu_RunScreen moves it: a confirm on an item opens its list of
// actions two vertical blanks later, a confirm on Combine opens its question, a confirm there combines; cancel closes the list
struct FakeScreen
{
    ItemDrop::Menu menu;
    uint8_t item = 0, action = 0, target = 0, shown = 0;
    int combinedFrom = -1, combinedWith = -1; // what was combined (none: -1)
    int presented = -1, requestedFrom = -1;   // the item held out with Square; the partner whose item was confirmed
    uint32_t pending = 0;                     // the press on its way to the game
    int delay = 0;
    int presses = 0;

    FakeScreen()
    {
        menu.part = 1;
        menu.player = 0;
    }

    void Apply(const ItemDrop::Step& step)
    {
        if (step.setShown) shown = step.shown;
        if (step.setItem) item = step.item;
        if (step.setAction) action = step.action;
        if (step.setTarget) target = step.target;
        if (step.press != 0)
        {
            pending = step.press;
            delay = 2;
            presses++;
        }
    }

    // One vertical blank of the game
    void Blank()
    {
        if (pending == 0 || --delay > 0)
        {
            return;
        }
        const uint32_t press = pending;
        pending = 0;
        if (menu.partStep == 0 && press == Pointer::Circle)
        {
            if (shown != menu.player)
            {
                requestedFrom = shown;
                menu.partStep = 1;
                menu.depth = 1;
                menu.listKind = 0x11;
                return;
            }
            menu.partStep = 1;
            menu.depth = 1;
            menu.listKind = 1;
        }
        else if (menu.partStep == 0 && press == Pointer::Square)
        {
            presented = item;
        }
        else if (menu.depth == 1 && press == Pointer::Circle && menu.kinds[action] == ItemDrop::Plan::CombineKind)
        {
            menu.depth = 2;
        }
        else if (menu.depth == 2 && press == Pointer::Circle)
        {
            combinedFrom = item;
            combinedWith = target;
            menu.depth = 0;
            menu.partStep = 0;
        }
        else if (press == Pointer::Cross)
        {
            menu.depth = 0;
            menu.partStep = 0;
        }
    }
};

// The plan run against the stand-in until it is over; the vertical blanks it took
static int Run(ItemDrop::Plan& plan, FakeScreen& screen)
{
    int blanks = 0;
    while (plan.Running() && blanks < 1000)
    {
        screen.Apply(plan.Advance(screen.menu));
        screen.Blank();
        blanks++;
    }
    for (int n = 0; n < 10; n++)
    {
        screen.Blank(); // (the last press arrives)
    }
    return blanks;
}

static void Drops()
{
    const uint8_t herb[8] = {2, 4, 6, 0, 0, 0, 0, 0}; // Use, Combine, Use at a spot (a row of the game's D_006D8AB0)
    const uint8_t key[8] = {2, 0, 0, 0, 0, 0, 0, 0};  // Use only: no Combine
    CHECK(ItemDrop::RowOfKind(herb, 4) == 1 && ItemDrop::RowOfKind(key, 4) == -1);
    // (a list ends at its first 0: a 4 after it is not a row)
    const uint8_t ended[8] = {2, 0, 4, 0, 0, 0, 0, 0};
    CHECK(ItemDrop::RowOfKind(ended, 4) == -1);

    // Item 2 dropped on item 0: the cursor goes to 2, Combine is chosen from its list, item 0 is the answer
    {
        FakeScreen screen;
        for (int n = 0; n < 8; n++) screen.menu.kinds[n] = herb[n];
        ItemDrop::Plan plan;
        plan.Start(ItemDrop::Kind::Combine, 2, 0, 0);
        Run(plan, screen);
        CHECK(screen.combinedFrom == 2 && screen.combinedWith == 0 && screen.presses == 3);
        CHECK(screen.menu.depth == 0 && !plan.Running());
    }
    // An item with no Combine: its list is opened, closed again, and nothing is combined
    {
        FakeScreen screen;
        for (int n = 0; n < 8; n++) screen.menu.kinds[n] = key[n];
        ItemDrop::Plan plan;
        plan.Start(ItemDrop::Kind::Combine, 1, 3, 0);
        Run(plan, screen);
        CHECK(screen.combinedFrom == -1 && screen.menu.depth == 0 && screen.menu.partStep == 0 && screen.presses == 2);
    }
    // Dropped on a partner: held out with Square, one press, the screen showing the player's own items
    {
        FakeScreen screen;
        screen.shown = 2;
        ItemDrop::Plan plan;
        plan.Start(ItemDrop::Kind::Present, 3, 0, 2);
        Run(plan, screen);
        CHECK(screen.presented == 3 && screen.shown == 0 && screen.presses == 1);
    }
    // A partner's item dropped on the player's: the partner's item confirmed (the game's own question opens), and no more
    {
        FakeScreen screen;
        ItemDrop::Plan plan;
        plan.Start(ItemDrop::Kind::Request, 1, 0, 2);
        Run(plan, screen);
        CHECK(screen.requestedFrom == 2 && screen.item == 1 && screen.presses == 1 && screen.combinedFrom == -1);
    }
    // The game never opens the list (she was not free to act): the plan gives up, having pressed once
    {
        FakeScreen screen;
        screen.menu.part = 1;
        ItemDrop::Plan plan;
        plan.Start(ItemDrop::Kind::Combine, 0, 1, 0);
        int blanks = 0;
        while (plan.Running() && blanks < 1000)
        {
            plan.Advance(screen.menu); // (the stand-in is never told: nothing opens)
            blanks++;
        }
        CHECK(!plan.Running() && blanks <= ItemDrop::Plan::PatienceBlanks + 2);
    }
    // Not from a screen that is busy (a list already open): nothing is written or pressed, and it gives up
    {
        FakeScreen screen;
        screen.menu.partStep = 1;
        ItemDrop::Plan plan;
        plan.Start(ItemDrop::Kind::Combine, 0, 1, 0);
        Run(plan, screen);
        CHECK(screen.presses == 0 && !plan.Running());
    }
}

int main()
{
    DoubleClicks();
    Drags();
    Drops();
    return Finish("pointer gestures and item drops");
}
