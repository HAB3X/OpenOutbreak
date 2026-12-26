#include "pointer.h"

#include "pointer_gesture.h"

#include "text_map.h"

#include "ps2/iop.h"
#include "ps2/recomp.h"
#include "ps2/runtime.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace Pointer
{
namespace
{
bool (*g_clickHook)(float, float) = nullptr;
bool (*g_hoverHook)(float, float) = nullptr;
}
void SetClickHook(bool (*hook)(float, float)) { g_clickHook = hook; }
void SetHoverHook(bool (*hook)(float, float)) { g_hoverHook = hook; }

namespace
{
bool g_claimed = false;
}
void Claim(bool on) { g_claimed = on; }

uint8_t Byte(uint32_t address) { return *Ps2::EeMemory(address); }

uint16_t Half(uint32_t address)
{
    uint16_t value;
    std::memcpy(&value, Ps2::EeMemory(address), 2);
    return value;
}

uint32_t Word(uint32_t address)
{
    uint32_t value;
    std::memcpy(&value, Ps2::EeMemory(address), 4);
    return value;
}

int16_t Short(uint32_t address) { return static_cast<int16_t>(Half(address)); }

bool OverlayLoaded(const char* file)
{
    for (uint32_t n = 0; n < ps2_overlay_count; n++)
    {
        const Ps2Overlay& o = ps2_overlays[n];
        if (std::strcmp(o.file, file) != 0)
        {
            continue;
        }
        if (o.checkCount == 0)
        {
            return false; // nothing tells it from the others over its addresses: never taken for loaded
        }
        for (uint32_t k = 0; k < o.checkCount; k++)
        {
            if (Word(o.check[k].address) != o.check[k].word)
            {
                return false;
            }
        }
        return true;
    }
    return false;
}

void Tile(Rect* rows, int count, float margin)
{
    if (count == 0)
    {
        return;
    }
    float x0 = rows[0].x0, x1 = rows[0].x1;
    for (int n = 1; n < count; n++)
    {
        x0 = std::min(x0, rows[n].x0);
        x1 = std::max(x1, rows[n].x1);
    }
    float top = rows[0].y0, bottom = rows[count - 1].y1;
    for (int n = 0; n + 1 < count; n++)
    {
        float middle = (rows[n].y1 + rows[n + 1].y0) / 2;
        rows[n].y1 = middle;
        rows[n + 1].y0 = middle;
    }
    rows[0].y0 = top - margin;
    rows[count - 1].y1 = bottom + margin;
    for (int n = 0; n < count; n++)
    {
        rows[n].x0 = x0;
        rows[n].x1 = x1;
    }
}

void Screen::Reset()
{
    name = nullptr;
    count = 0;
    wheelUp = wheelDown = clickElsewhere = 0;
    moveSound = Sound();
    showHighlight = nullptr;
    follow = 0;
    mapSticks = false;
    drop = nullptr;
    readyAt = 0;
    readyValue = 0;
}

Target* Screen::Add()
{
    if (count == MaxTargets)
    {
        Ps2::Log("pointer: %s has more than %d targets: the rest are left out", name, MaxTargets);
        return nullptr;
    }
    targets[count] = Target();
    return &targets[count++];
}

Target& Target::With(uint32_t at, uint8_t bytes, int32_t to)
{
    if (alsoCount == MaxAlso)
    {
        Ps2::Log("pointer: a target writes more than %d values with its cursor: the rest are left out", MaxAlso);
        return *this;
    }
    also[alsoCount++] = {at, bytes, to};
    return *this;
}

Target& Screen::Item(const Rect& rect, uint32_t cursor, uint8_t size, int32_t value, uint32_t press)
{
    static Target spare; // what a full screen hands back (nothing is kept of it)
    Target* t = Add();
    if (t == nullptr)
    {
        spare = Target();
        return spare;
    }
    t->rect = rect;
    t->cursor = cursor;
    t->size = size;
    t->value = value;
    t->press = press;
    return *t;
}

void Screen::Press(const Rect& rect, uint32_t buttons)
{
    if (Target* t = Add())
    {
        t->rect = rect;
        t->press = buttons;
    }
}

void Screen::Action(const Rect& rect, void (*action)())
{
    if (Target* t = Add())
    {
        t->rect = rect;
        t->action = action;
    }
}

void Screen::PressTimes(const Rect& rect, uint32_t buttons, int times)
{
    if (Target* t = Add())
    {
        t->rect = rect;
        t->press = buttons;
        t->times = times;
    }
}

void Screen::Setting(const Rect& rect, uint32_t cursor, uint8_t size, int32_t value, const Rect& less, const Rect& more)
{
    // The arrows first: they're inside the row
    for (const Rect* arrow : {&less, &more})
    {
        if (Target* t = Add())
        {
            t->rect = *arrow;
            t->cursor = cursor;
            t->size = size;
            t->value = value;
            t->press = arrow == &less ? Left : Right;
            t->wheelUp = Right;
            t->wheelDown = Left;
        }
    }
    if (Target* t = Add())
    {
        t->rect = rect;
        t->cursor = cursor;
        t->size = size;
        t->value = value;
        t->wheelUp = Right;
        t->wheelDown = Left;
    }
}

namespace
{
// The picture's fractions (the runtime's) in the game's 640 x 448 coordinates
constexpr float Width = 640.0f, Height = 448.0f;

int32_t Read(uint32_t address, uint8_t size)
{
    switch (size)
    {
    case 1: return Byte(address);
    case 2: return Half(address);
    default: return static_cast<int32_t>(Word(address));
    }
}

void Write(uint32_t address, uint8_t size, int32_t value)
{
    std::memcpy(Ps2::EeMemory(address), &value, size); // little endian: the low bytes
}

const Target* Under(const Screen& screen, float x, float y)
{
    for (int n = 0; n < screen.count; n++)
    {
        if (screen.targets[n].rect.Contains(x, y))
        {
            return &screen.targets[n];
        }
    }
    return nullptr;
}

// $BH_POINTER_LOG: the menu's targets at each change of menu, and the strings drawn in the last finished frame and their places
// then and every three seconds (docs/controls.md: how menus are found)
bool Diagnostics()
{
    static const bool on = getenv("BH_POINTER_LOG") != nullptr;
    return on;
}

// A number that changes when the targets do (their places, cursors and presses)
uint32_t Shape(const Screen& screen)
{
    uint32_t hash = 2166136261u;
    auto mix = [&hash](uint32_t v) { hash = (hash ^ v) * 16777619u; };
    for (int n = 0; n < screen.count; n++)
    {
        const Target& t = screen.targets[n];
        mix(static_cast<uint32_t>(t.rect.x0));
        mix(static_cast<uint32_t>(t.rect.y0));
        mix(static_cast<uint32_t>(t.rect.x1));
        mix(static_cast<uint32_t>(t.rect.y1));
        mix(t.cursor);
        mix(static_cast<uint32_t>(t.value));
        mix(t.press);
    }
    return hash;
}

void LogTargets(const Screen& screen)
{
    if (!Diagnostics())
    {
        return;
    }
    for (int n = 0; n < screen.count; n++)
    {
        const Target& t = screen.targets[n];
        Ps2::Log("  target %.0f,%.0f-%.0f,%.0f cursor %08x = %d, press %04x x%d", t.rect.x0, t.rect.y0, t.rect.x1, t.rect.y1,
                 t.cursor, t.value, t.press, t.times);
    }
}

void LogText()
{
    if (!Diagnostics())
    {
        return;
    }
    const TextMap::Drawn* drawn;
    int n = TextMap::Last(drawn);
    for (int k = 0; k < n; k++)
    {
        char text[TextMap::KeptBytes] = {};
        for (int c = 0; c < TextMap::KeptBytes - 1 && drawn[k].bytes[c] != 0; c++)
        {
            uint8_t b = static_cast<uint8_t>(drawn[k].bytes[c]);
            text[c] = b >= 0x20 && b < 0x7F ? static_cast<char>(b) : '?';
        }
        Ps2::Log("  text %08x %.0f,%.0f-%.0f,%.0f \"%s\"", drawn[k].text, drawn[k].place.x0, drawn[k].place.y0, drawn[k].place.x1,
                 drawn[k].place.y1, text);
    }
}

Screen g_screen;
// Whether a finder found its menu up at the last vertical blank
bool g_found = false;
// Presses a click still owes (a carousel's steps): one each time the last has been taken and spaced
struct Owed
{
    uint32_t buttons = 0;
    int left = 0;
    int wait = 0;
} g_presses;
// Vertical blanks between two owed presses (the menus' tap spacing is 7 game frames; a press shows for a frame or two)
constexpr int PressGap = 10;
// Vertical blanks after a click's press during which the cursor stays where the click put it: the game reads the press a frame or two
// later, and a hover (or the next click) that moved the cursor in between would make the press act on another item
constexpr int SettleBlanks = 6;
// The pointer moving this many pixels of the picture in one move pushes a dragged stick fully (a map's scroll)
constexpr float DragPixels = 6.0f;

void Press(uint32_t buttons, int times)
{
    ps2_press_buttons(buttons, 0.05);
    g_presses = {buttons, times - 1, PressGap};
}

// The move sound owed since the last frame (function 0: none)
Sound g_owed;

// The cursor put on a target (when it isn't there already, its other values with it), with the menu's move sound owed
void Point(const Target& t)
{
    if (t.cursor == 0)
    {
        return;
    }
    bool there = Read(t.cursor, t.size) == t.value;
    for (int n = 0; n < t.alsoCount && there; n++)
    {
        there = Read(t.also[n].at, t.also[n].size) == t.also[n].value;
    }
    if (there)
    {
        return;
    }
    for (int n = 0; n < t.alsoCount; n++)
    {
        Write(t.also[n].at, t.also[n].size, t.also[n].value);
    }
    Write(t.cursor, t.size, t.value);
    g_owed = g_screen.moveSound;
    if (g_screen.showHighlight != nullptr)
    {
        g_screen.showHighlight(t.value);
    }
}
}

namespace
{
// The double-click and the drag being followed (src/pointer_gesture.h), and the place the dragged item was picked up from
ClickGate g_clicks;
DragTracker g_drag;
Rect g_dragFrom = {};
// Vertical blanks counted since the game started: the double-click's clock
uint32_t g_blank = 0;
}

bool Dragging(Rect& from, float& x, float& y)
{
    if (!g_drag.Dragging())
    {
        return false;
    }
    from = g_dragFrom;
    x = g_drag.X();
    y = g_drag.Y();
    return true;
}

bool Focus(Rect& place, const char*& menu)
{
    if (!g_found)
    {
        return false;
    }
    for (int n = 0; n < g_screen.count; n++)
    {
        const Target& t = g_screen.targets[n];
        if (t.cursor == 0 || Read(t.cursor, t.size) != t.value)
        {
            continue;
        }
        bool there = true;
        for (int k = 0; k < t.alsoCount && there; k++)
        {
            there = Read(t.also[k].at, t.also[k].size) == t.also[k].value;
        }
        if (there)
        {
            place = t.rect;
            menu = g_screen.name;
            return true;
        }
    }
    return false;
}

void Frame(Ps2Cpu* c)
{
    if (g_owed.function == 0)
    {
        return;
    }
    const Sound sound = g_owed;
    g_owed = Sound();
    // Called as the main loop would call it: its registers are the loop's again afterwards
    R128 saved[32];
    std::memcpy(saved, c->r, sizeof(saved));
    c->r[4].ud[0] = sound.a0;
    c->r[5].ud[0] = sound.a1;
    c->r[6].ud[0] = sound.a2;
    ps2_call(c, sound.function);
    std::memcpy(c->r, saved, sizeof(saved));
}

// The pointer at (x, y) (fractions of the picture): the hook that owns a place of its own (the difficulty select's Custom box) takes it, or
// the cursor goes to the target under it
static void Hover(float x, float y)
{
    if (g_hoverHook != nullptr && g_hoverHook(x * Width, y * Height))
    {
        return;
    }
    if (const Target* t = Under(g_screen, x * Width, y * Height))
    {
        Point(*t);
    }
}

// The game's own pointer put where the mouse is (the browser's)
void Follow(float x, float y)
{
    if (g_screen.follow != 0)
    {
        int16_t at[2] = {static_cast<int16_t>(std::clamp(x, 0.0f, 1.0f) * Width), static_cast<int16_t>(std::clamp(y, 0.0f, 1.0f) * Height)};
        std::memcpy(Ps2::EeMemory(g_screen.follow), at, sizeof(at));
    }
}

bool Vblank(const Finder* finders, int count)
{
    g_blank++;
    if (g_claimed)
    {
        g_drag.Cancel();
        return true; // a native screen reads the mouse itself
    }
    static const char* last = nullptr;
    static int ticks = 0;
    if (Diagnostics() && ++ticks % 180 == 0)
    {
        Ps2::Log("pointer: the text drawn now");
        LogText();
    }
    bool found = false;
    for (int n = 0; n < count && !found; n++)
    {
        g_screen.Reset();
        found = finders[n](g_screen);
    }
    g_found = found;
    const char* name = found ? g_screen.name : nullptr;
    // The same menu with other targets (a tab changed under it) is logged again: what the log lists is what is there now
    uint32_t shape = found ? Shape(g_screen) : 0;
    static uint32_t lastShape = 0;
    if (name != last || (Diagnostics() && shape != lastShape))
    {
        Ps2::Log("pointer: %s (%d targets)", name != nullptr ? name : "no menu", found ? g_screen.count : 0);
        last = name;
        lastShape = shape;
        if (found)
        {
            LogTargets(g_screen);
        }
        LogText();
    }
    float fx = 0, fy = 0;
    int kind;
    if (g_presses.left > 0 && found && --g_presses.wait <= 0 &&
        (g_screen.readyAt == 0 || Byte(g_screen.readyAt) == g_screen.readyValue))
    {
        ps2_press_buttons(g_presses.buttons, 0.05);
        g_presses.left--;
        g_presses.wait = PressGap;
    }
    if (!found)
    {
        g_presses = Owed(); // the menu's gone: its steps with it
        g_drag.Cancel();    // ... and an item being dragged over it
        // Nothing to point at: the pointer's events are let go (a click here isn't kept for the next menu)
        while (ps2_take_click(&fx, &fy) || ps2_take_mouse_event(&kind, &fx, &fy))
        {
        }
        return false;
    }
    static float dragX = 0, dragY = 0;
    static bool dragging = false;
    // While a click's press is on its way the cursor is the click's: the pointer's latest place is kept and the cursor follows
    // it once the press has been taken
    static int settle = 0;
    static bool hoverWaits = false;
    static float hoverX = 0, hoverY = 0;
    const bool pressing = settle > 0 || g_presses.left > 0;
    if (settle > 0)
    {
        settle--;
    }
    const bool moved = ps2_mouse_moved(&fx, &fy) != 0;
    const float movedX = fx, movedY = fy;
    if (moved)
    {
        Follow(fx, fy);
        if (g_drag.Held())
        {
            // The cursor stays on the item that was picked up until the button comes up
        }
        else if (pressing)
        {
            hoverWaits = true;
            hoverX = fx;
            hoverY = fy;
        }
        else
        {
            Hover(fx, fy);
        }
        if (g_screen.mapSticks && ps2_mouse_left_held())
        {
            if (dragging)
            {
                // The picture follows the pointer: the left stick pushed the other way for a moment, harder the faster the
                // pointer moved
                float dx = (fx - dragX) * Width, dy = (fy - dragY) * Height;
                ps2_push_stick(0, std::clamp(-dx / DragPixels, -1.0f, 1.0f), std::clamp(-dy / DragPixels, -1.0f, 1.0f), 0.1);
            }
            dragX = fx;
            dragY = fy;
            dragging = true;
        }
    }
    if (!ps2_mouse_left_held())
    {
        dragging = false;
    }
    if (hoverWaits && !pressing)
    {
        hoverWaits = false;
        Hover(hoverX, hoverY);
    }
    // A press on an item that can be dragged is followed until the button comes up (src/pointer_gesture.h): a click then acts at the
    // place the button went down, a drag drops the item on what is under the pointer now
    static float pointerX = 0, pointerY = 0; // where the pointer was last seen (the picture's 640 x 448)
    if (moved)
    {
        pointerX = movedX * Width;
        pointerY = movedY * Height;
    }
    bool releasedClick = false;
    switch (g_drag.Update(pointerX, pointerY, ps2_mouse_left_held() != 0))
    {
    case DragTracker::Result::Click:
        releasedClick = true;
        break;
    case DragTracker::Result::Drop:
        if (const Target* to = Under(g_screen, pointerX, pointerY); to != nullptr && to->dragKey >= 0 && to->dragKey != g_drag.Key() &&
                                                                     g_screen.drop != nullptr)
        {
            g_screen.drop(g_drag.Key(), to->dragKey);
        }
        break; // (dropped on nothing, or back on itself: nothing happens, the item stays where it was)
    case DragTracker::Result::Nothing:
        break;
    }
    // One click at a time, each with the cursor on what was under the pointer when it was made (the click's own place decides);
    // the rest wait in the queue until this one's press has been taken
    // (a click the hook takes, a native screen's, is taken from the queue and not pointed)
    bool clicked = releasedClick;
    if (releasedClick)
    {
        fx = g_drag.StartX() / Width;
        fy = g_drag.StartY() / Height;
    }
    else if (!pressing && !g_drag.Held() && ps2_take_click(&fx, &fy) && !(g_clickHook != nullptr && g_clickHook(fx * Width, fy * Height)))
    {
        clicked = true;
    }
    if (clicked)
    {
        Follow(fx, fy);
        hoverWaits = false;
        const Target* t = Under(g_screen, fx * Width, fy * Height);
        const bool acts = t != nullptr ? (t->press != 0 || t->action != nullptr) : g_screen.clickElsewhere != 0;
        // The second click of a double-click, when the first already opened another screen, is dropped (a released drag-click was
        // judged when its button went down)
        const uintptr_t nameBits = reinterpret_cast<uintptr_t>(g_screen.name);
        if (!releasedClick && g_clicks.Drop(fx * Width, fy * Height, g_blank, shape ^ static_cast<uint32_t>(nameBits), acts))
        {
            t = nullptr;
            clicked = false;
        }
        else if (!releasedClick && t != nullptr && t->dragKey >= 0 && g_screen.drop != nullptr && ps2_mouse_left_held() != 0)
        {
            // An item that can be dragged, and the button is still down: the cursor goes to it now, the click waits for the release
            Point(*t);
            g_dragFrom = t->rect;
            g_drag.Begin(fx * Width, fy * Height, t->dragKey);
            pointerX = fx * Width;
            pointerY = fy * Height;
            clicked = false;
        }
        if (clicked && t != nullptr)
        {
            Point(*t);
            if (t->press != 0)
            {
                Press(t->press, t->times);
                settle = SettleBlanks;
            }
            if (t->action != nullptr)
            {
                t->action();
            }
        }
        else if (clicked && g_screen.clickElsewhere != 0)
        {
            Press(g_screen.clickElsewhere, 1);
            settle = SettleBlanks;
        }
    }
    while (ps2_take_mouse_event(&kind, &fx, &fy))
    {
        if (kind != PS2_MOUSE_WHEEL_UP && kind != PS2_MOUSE_WHEEL_DOWN)
        {
            continue;
        }
        bool up = kind == PS2_MOUSE_WHEEL_UP;
        if (g_screen.mapSticks)
        {
            ps2_push_stick(1, 0, up ? -1.0f : 1.0f, 0.15);
            continue;
        }
        const Target* t = Under(g_screen, fx * Width, fy * Height);
        uint32_t buttons = t != nullptr && (t->wheelUp | t->wheelDown) != 0 ? (up ? t->wheelUp : t->wheelDown)
                                                                             : (up ? g_screen.wheelUp : g_screen.wheelDown);
        if (t != nullptr && (t->wheelUp | t->wheelDown) != 0)
        {
            Point(*t);
        }
        if (buttons != 0)
        {
            Press(buttons, 1);
        }
    }
    return true;
}
}
