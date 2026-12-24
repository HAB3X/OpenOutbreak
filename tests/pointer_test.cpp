// The menus' pointer engine (src/pointer.cpp) with the game and the mouse stood in for: a click acts on what is under it, the second
// half of a double-click is dropped when the first opened another screen, and an item that can be dragged clicks at its release or is
// dropped on another. Prints one line and returns nonzero on a failure.
#include "pointer.h"
#include "pointer_gesture.h"
#include "text_map.h"

#include "ps2/iop.h"
#include "ps2/runtime.h"

#include "check.h"

#include <cstdarg>
#include <deque>
#include <utility>
#include <vector>

// --- the game's side and the mouse, stood in for -------------------------------------------------------------------------------

static uint8_t g_memory[0x1000];             // the game's memory: the test's menus keep their cursors in it
static std::deque<std::pair<float, float>> g_clickQueue; // clicks waiting, as fractions of the picture
static bool g_moved = false, g_leftHeld = false;
static float g_mouseX = 0, g_mouseY = 0;
static std::vector<uint32_t> g_pressed;      // every press the engine made, in order

namespace Ps2
{
u8* EeMemory(u32 address) { return &g_memory[address % sizeof(g_memory)]; }
void Log(const char*, ...) {}
}
const Ps2Overlay ps2_overlays[1] = {};
const u32 ps2_overlay_count = 0;
extern "C" void ps2_call(Ps2Cpu*, uint32_t) {}
extern "C" void ps2_press_buttons(uint32_t buttons, double) { g_pressed.push_back(buttons); }
extern "C" void ps2_push_stick(int, float, float, double) {}
extern "C" int ps2_mouse_left_held(void) { return g_leftHeld ? 1 : 0; }
extern "C" int ps2_take_mouse_event(int*, float*, float*) { return 0; }
extern "C" int ps2_mouse_moved(float* x, float* y)
{
    if (!g_moved)
    {
        return 0;
    }
    g_moved = false;
    *x = g_mouseX;
    *y = g_mouseY;
    return 1;
}
extern "C" int ps2_take_click(float* x, float* y)
{
    if (g_clickQueue.empty())
    {
        return 0;
    }
    *x = g_clickQueue.front().first;
    *y = g_clickQueue.front().second;
    g_clickQueue.pop_front();
    return 1;
}
namespace TextMap
{
int Last(const Drawn*& drawn)
{
    drawn = nullptr;
    return 0;
}
}

// --- two menus of the test's own ---------------------------------------------------------------------------------------------

constexpr uint32_t Cursor = 0x100; // the menus' cursor byte
static int g_menu = 0;             // which menu is up: 0 a list of four rows, 1 a question that came after it
static bool g_draggable = false;   // whether the list's rows can be dragged
static int g_droppedFrom = -1, g_droppedTo = -1;

static void Dropped(int from, int to)
{
    g_droppedFrom = from;
    g_droppedTo = to;
}

// The list: four rows of 100 x 20 from (100, 100), each setting the cursor and confirming
static bool List(Pointer::Screen& screen)
{
    if (g_menu != 0)
    {
        return false;
    }
    screen.name = "list";
    screen.drop = g_draggable ? Dropped : nullptr;
    for (int n = 0; n < 4; n++)
    {
        Pointer::Target& t = screen.Item(Pointer::Box(100, 100 + 20.0f * static_cast<float>(n), 100, 20), Cursor, 1, n);
        t.dragKey = g_draggable ? n : -1;
    }
    return true;
}

// The question: Yes and No where the list's rows were
static bool Question(Pointer::Screen& screen)
{
    if (g_menu != 1)
    {
        return false;
    }
    screen.name = "question";
    screen.Item(Pointer::Box(100, 100, 100, 40), Cursor, 1, 0);
    screen.Item(Pointer::Box(100, 140, 100, 40), Cursor, 1, 1);
    return true;
}

static const Pointer::Finder Finders[] = {List, Question};

static void Blank(int count = 1)
{
    for (int n = 0; n < count; n++)
    {
        Pointer::Vblank(Finders, 2);
    }
}

// The mouse: moved to a place of the picture, and its left button
static void MoveTo(float x, float y)
{
    g_mouseX = x / 640.0f;
    g_mouseY = y / 448.0f;
    g_moved = true;
}
static void ButtonDown(float x, float y)
{
    MoveTo(x, y);
    g_leftHeld = true;
    g_clickQueue.emplace_back(x / 640.0f, y / 448.0f);
}
static void ButtonUp() { g_leftHeld = false; }

static void Reset(int menu, bool draggable)
{
    Blank(Pointer::ClickGate::DoubleBlanks + 20); // (long enough that no earlier click or press is still in play)
    g_menu = menu;
    g_draggable = draggable;
    g_memory[Cursor] = 0;
    g_pressed.clear();
    g_clickQueue.clear();
    g_droppedFrom = g_droppedTo = -1;
    g_leftHeld = false;
    Blank(2);
}

int main()
{
    // Pointing moves the cursor; a click puts it under the pointer and confirms
    Reset(0, false);
    MoveTo(150, 150); // row 2
    Blank();
    CHECK(g_memory[Cursor] == 2 && g_pressed.empty());
    ButtonDown(150, 165); // row 3, with no move in between that the engine saw
    ButtonUp();
    Blank();
    CHECK(g_memory[Cursor] == 3 && g_pressed.size() == 1 && g_pressed[0] == Pointer::Circle);

    // A double-click on a row that opens the question: the question is not answered by the second click
    Reset(0, false);
    ButtonDown(150, 110);
    ButtonUp();
    Blank();
    CHECK(g_pressed.size() == 1);
    g_menu = 1; // (the game opened the question)
    Blank(8);
    ButtonDown(150, 110); // the second click, 9 vertical blanks after the first, over "Yes"
    ButtonUp();
    Blank(8);
    CHECK(g_pressed.size() == 1);
    // A later, separate click on the question does answer it
    Blank(Pointer::ClickGate::DoubleBlanks);
    ButtonDown(150, 150);
    ButtonUp();
    Blank();
    CHECK(g_pressed.size() == 2 && g_memory[Cursor] == 1);

    // Two quick clicks on a list that stays up both count
    Reset(0, false);
    ButtonDown(150, 110);
    ButtonUp();
    Blank(12);
    ButtonDown(150, 110);
    ButtonUp();
    Blank(12);
    CHECK(g_pressed.size() == 2);

    // A row that can be dragged: the click acts when the button comes up, at the place it went down
    Reset(0, true);
    ButtonDown(150, 130); // row 1
    Blank(3);
    CHECK(g_pressed.empty() && g_memory[Cursor] == 1); // (the cursor is on it already; nothing is confirmed while the button is down)
    Pointer::Rect from;
    float x, y;
    CHECK(!Pointer::Dragging(from, x, y));
    ButtonUp();
    Blank();
    CHECK(g_pressed.size() == 1 && g_memory[Cursor] == 1 && g_droppedFrom == -1);

    // ... and dragged onto another row it is dropped there: nothing is confirmed, the cursor stays on the row picked up
    Reset(0, true);
    ButtonDown(150, 110); // row 0
    Blank();
    MoveTo(160, 150);
    Blank();
    CHECK(Pointer::Dragging(from, x, y) && from.y0 == 100 && x == 160 && y == 150);
    MoveTo(170, 170); // over row 3
    Blank();
    CHECK(g_memory[Cursor] == 0);
    ButtonUp();
    Blank();
    CHECK(g_droppedFrom == 0 && g_droppedTo == 3 && g_pressed.empty());
    CHECK(!Pointer::Dragging(from, x, y));

    // Dropped on nothing, or back on itself: nothing happens
    Reset(0, true);
    ButtonDown(150, 110);
    Blank();
    MoveTo(400, 300);
    Blank();
    ButtonUp();
    Blank();
    CHECK(g_droppedFrom == -1 && g_pressed.empty());
    Reset(0, true);
    ButtonDown(150, 102);
    Blank();
    MoveTo(190, 118); // far enough to be a drag, still row 0
    Blank();
    ButtonUp();
    Blank();
    CHECK(g_droppedFrom == -1 && g_pressed.empty());

    // The menu goes away mid-drag: the drag is given up, and the release does nothing on the next menu
    Reset(0, true);
    ButtonDown(150, 110);
    Blank();
    MoveTo(160, 160);
    Blank();
    g_menu = 2; // no menu
    Blank();
    g_menu = 1;
    ButtonUp();
    Blank(3);
    CHECK(g_droppedFrom == -1 && g_pressed.empty());

    return Finish("pointer engine");
}
