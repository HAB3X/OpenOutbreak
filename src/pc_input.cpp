#include "pc_input.h"

#include "comfort.h"
#include "comfort_world.h"
#include "controls.h"
#include "guest_memory.h"
#include "hud.h"
#include "mod_settings.h"
#include "original.h"
#include "partner_ai.h"
#include "partner_ai_world.h"
#include "photo.h"
#include "pointer.h"
#include "quick_items.h"
#include "world_view.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace PcInput
{
namespace
{
constexpr const char* Tab = "Controls";
constexpr const char* GroupMouse = "Mouse";
constexpr const char* GroupKeys = "Keyboard and mouse keys";
constexpr const char* GroupHold = "Hold or toggle";

const char* const OffOn[] = {"Off", "On", nullptr};
const char* const OnOff[] = {"On", "Off", nullptr};
const char* const HoldToggle[] = {"Hold", "Toggle", nullptr};
const char* const MarkLabels[] = {"Crosshair", "Laser", "Both", "None", nullptr};
enum Mark : int
{
    MarkCrosshair = 0,
    MarkLaser = 1,
    MarkBoth = 2,
    MarkNone = 3,
};

// The controls that are held (src/controls.cpp marks them): each gets a Hold or Toggle row. The name is the control's own in
// bindings.txt, which is how the runtime is told (ps2_set_control_toggle)
struct HeldControl
{
    const char* control;
    const char* row;
    const char* description;
};
const HeldControl HeldControls[] = {
    {"run", "Run", "Toggle: one press starts running, the next stops"},
    {"ready", "Ready weapon", "Toggle: one press readies the weapon, the next lowers it"},
    {"ready_forward", "Ready forward", "Toggle: one press readies forward, the next lowers it"},
    {"appeal_shift", "Call a partner", "Toggle: one press starts calling, the next stops"},
};
constexpr int HeldCount = sizeof(HeldControls) / sizeof(HeldControls[0]);

// The rows' numbers (-1 until added)
struct Rows
{
    int pointerAim = -1, aimMark = -1, invertAim = -1, rawMouse = -1, dragItems = -1, wheelWeapon = -1, quickKeys = -1;
    int hold[HeldCount] = {-1, -1, -1, -1};
} g_rows;

bool On(int row) { return row >= 0 && ModSettings::Choice(row) == 1; }

// The keys' names in bindings.txt
constexpr const char* QuickKeyNames[QuickItems::Pockets] = {"quick_item_1", "quick_item_2", "quick_item_3", "quick_item_4"};
constexpr const char* CallKeyNames[4] = {"call_partner_up", "call_partner_down", "call_partner_left", "call_partner_right"};

// The game this is, as the partners' AI knows it (the characters' records, their pockets and the items)
const PartnerAi::Layout& Ai() { return Comfort::Game().characters == &Cheats::File1 ? PartnerAi::File1 : PartnerAi::File2; }

// The game's own "equip this item" (the decompilation's Char_StartItemStep2F: a0 the character's record, a1 the address of the pocket's
// byte). It is what the status screen's Equip runs: it checks she is free to act, starts her drawing the weapon and tells the other
// players. The same code at each game's own address
uint32_t EquipFunction() { return Comfort::Game().characters == &Cheats::File1 ? 0x5C2380 : 0x5C6CE0; }

// One of the game's functions called with two arguments from the frame's end; the registers are put back as they were, since the
// game's own code goes on after this
int32_t CallGame(Ps2Cpu* c, uint32_t function, uint32_t a0, uint32_t a1)
{
    R128 saved[32];
    std::memcpy(saved, c->r, sizeof(saved));
    c->r[4].sd[0] = static_cast<int32_t>(a0);
    c->r[5].sd[0] = static_cast<int32_t>(a1);
    ps2_call(c, function);
    const int32_t result = c->r[2].sw[0];
    std::memcpy(c->r, saved, sizeof(saved));
    return result;
}

// The player's four pockets read: the item in each and whether it is a weapon
void ReadPockets(uint8_t (&items)[QuickItems::Pockets], bool (&weapon)[QuickItems::Pockets])
{
    const PartnerAi::Layout& ai = Ai();
    for (int n = 0; n < QuickItems::Pockets; n++)
    {
        items[n] = rd8(ai.characters + ai.pack + static_cast<uint32_t>(n));
        weapon[n] = (PartnerAi::ItemClassFlags(ai, items[n]) & PartnerAi::ClassWeapon) != 0;
    }
}

void Equip(Ps2Cpu* c, int pocket)
{
    const PartnerAi::Layout& ai = Ai();
    CallGame(c, EquipFunction(), ai.characters, ai.characters + ai.pack + static_cast<uint32_t>(pocket));
}

// A recovery item used on the player the game's way, as the partners' AI uses one on itself (src/partner_ai.cpp's UseRecovery): the
// item's effect, and the item let go of and the pockets tidied when it is used up
void UseRecovery(Ps2Cpu* c, uint8_t item)
{
    constexpr int32_t UsedUp = 2;
    const PartnerAi::Layout& ai = Ai();
    if (static_cast<int8_t>(CallGame(c, ai.useEffect, item, ai.characters)) == UsedUp)
    {
        CallGame(c, ai.removeItem, ai.characters, item);
        CallGame(c, ai.tidyItems, ai.characters, 0);
    }
}

// The wheel in play: each notch goes one weapon along (up: the one before, down: the next)
void WheelWeapon(Ps2Cpu* c)
{
    float lines = 0;
    // (photo mode's free camera has the wheel while it is up: it is not taken from it)
    if (!WheelChangesWeapon() || Photo::Active() || !ps2_take_mouse_wheel(&lines) || lines == 0 || !BiohazardControls::InPlay())
    {
        return;
    }
    uint8_t items[QuickItems::Pockets];
    bool weapon[QuickItems::Pockets];
    ReadPockets(items, weapon);
    const PartnerAi::Layout& ai = Ai();
    const int pocket = QuickItems::NextWeapon(items, weapon, rd8(ai.characters + ai.weapon), lines < 0 ? 1 : -1);
    if (pocket >= 0)
    {
        Equip(c, pocket);
    }
}

// The quick item keys: a weapon is equipped, a recovery item used; anything else (a key, ammunition) is left for the status screen
void QuickKeys(Ps2Cpu* c)
{
    for (int n = 0; n < QuickItems::Pockets; n++)
    {
        // (the presses are always taken, so one made while the row is off is not kept for later)
        if (ps2_take_control_presses(QuickKeyNames[n]) == 0 || !On(g_rows.quickKeys) || !BiohazardControls::InPlay())
        {
            continue;
        }
        uint8_t items[QuickItems::Pockets];
        bool weapon[QuickItems::Pockets];
        ReadPockets(items, weapon);
        if (items[n] == 0)
        {
            continue;
        }
        if (weapon[n])
        {
            Equip(c, n);
        }
        else if ((PartnerAi::ItemClassFlags(Ai(), items[n]) & PartnerAi::ClassRecovery) != 0)
        {
            UseRecovery(c, items[n]);
        }
    }
}

// The call keys: the PS2's L2 held with the right stick pushed one way, made by one key. L2 is held a little longer than the stick
// is pushed, so the game sees the shift down for the whole push
void CallKeys()
{
    constexpr float Ways[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}}; // up, down, left, right (up is -y, as the PS2 reads a stick)
    constexpr double ShiftSeconds = 0.30, StickSeconds = 0.20;
    for (int n = 0; n < 4; n++)
    {
        if (ps2_take_control_presses(CallKeyNames[n]) == 0 || !BiohazardControls::InPlay() || Mods::Original())
        {
            continue;
        }
        ps2_press_buttons(Pointer::L2, ShiftSeconds);
        ps2_push_stick(1, Ways[n][0], Ways[n][1], StickSeconds);
    }
}

// The rows that are the runtime's to act on, passed on when they change (each a cheap call, so "when they change" only keeps the
// runtime's lock from being taken every frame)
void TellRuntime()
{
    static int toldHold[HeldCount] = {-1, -1, -1, -1}, toldInvert = -1, toldRaw = -1;
    for (int n = 0; n < HeldCount; n++)
    {
        const int toggle = On(g_rows.hold[n]) ? 1 : 0;
        if (toggle != toldHold[n])
        {
            ps2_set_control_toggle(HeldControls[n].control, toggle);
            toldHold[n] = toggle;
        }
    }
    const int invert = On(g_rows.invertAim) ? 1 : 0;
    if (invert != toldInvert)
    {
        ps2_set_mouse_stick_invert(invert);
        toldInvert = invert;
    }
    // (the row's first choice is On: raw is how the mouse has always been read here)
    const int raw = g_rows.rawMouse >= 0 && ModSettings::Choice(g_rows.rawMouse) == 1 ? 0 : 1;
    if (raw != toldRaw)
    {
        ps2_set_mouse_raw(raw);
        toldRaw = raw;
    }
}

// --- Aiming at the pointer -----------------------------------------------------------------------------------------------------

// Where the pointer is in the picture (640 x 448), kept from its last move, and whether the place under it was found this frame
float g_pointerX = 320, g_pointerY = 224;
bool g_aimFound = false;
WorldView::Vec g_aimPoint = {};
// She turns toward the pointer at most this many degrees a game frame (a fast turn that still shows her turning)
constexpr float TurnDegreesAFrame = 24.0f;
// The height of her chest and of what she aims at above the floor (the aim dot's own height, src/comfort_aim.cpp)
constexpr float ChestHeight = 110.0f;
// An enemy whose chest is within this many pixels of the pointer is what she aims at, not the floor behind it
constexpr int EnemyPixels = 28;

// The enemy under the pointer: the place of its feet, when the chest of a living enemy is drawn near the pointer
bool EnemyUnderPointer(const WorldView::Camera& camera, WorldView::Vec& feet)
{
    constexpr uint32_t Position = 0x38;
    const PartnerAi::Layout& ai = Ai();
    int best = EnemyPixels * EnemyPixels + 1;
    for (int n = 0; n < Comfort::EnemyCount; n++)
    {
        const uint32_t record = Comfort::EnemyRecord(n);
        if (rd16(record) == 0 || static_cast<int16_t>(rd16(record + ai.hp)) <= 0)
        {
            continue;
        }
        const WorldView::Vec at = Comfort::ReadVec(record + Position);
        int x, y;
        if (!WorldView::Project(camera, {at.x, at.y + ChestHeight, at.z}, x, y))
        {
            continue;
        }
        const int dx = x - static_cast<int>(g_pointerX), dy = y - static_cast<int>(g_pointerY);
        if (dx * dx + dy * dy < best)
        {
            best = dx * dx + dy * dy;
            feet = at;
        }
    }
    return best <= EnemyPixels * EnemyPixels;
}

// The pointer's place followed while in play (the menus' pointer engine follows it in the menus)
void FollowPointer()
{
    float x, y;
    if (AimsAtPointer() && BiohazardControls::InPlay() && ps2_mouse_moved(&x, &y))
    {
        g_pointerX = x * 640.0f;
        g_pointerY = y * 448.0f;
    }
}

// A line of small squares between two places of the picture: the game's boxes have no slanted line
void DottedLine(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t rgba)
{
    constexpr int Spacing = 6; // pixels between two squares
    const int steps = std::max(1, static_cast<int>(std::hypot(x1 - x0, y1 - y0)) / Spacing);
    for (int n = 0; n <= steps; n++)
    {
        const int x = x0 + (x1 - x0) * n / steps, y = y0 + (y1 - y0) * n / steps;
        Hud::Box(c, x - 1, y - 1, x + 1, y + 1, rgba);
    }
}

// The marks drawn while she aims at the pointer: the crosshair at the pointer, and the laser from her chest to what she aims at
void DrawAim(Ps2Cpu* c)
{
    if (!AimsAtPointer() || !BiohazardControls::InPlay())
    {
        return;
    }
    const PartnerAi::Layout& ai = Ai();
    constexpr uint32_t PadHeld = 8, Ready = 0x400, Position = 0x38; // (the virtual pad's ready, as src/comfort_aim.cpp reads it)
    if ((rd32(ai.characters + ai.padPressed + PadHeld) & Ready) == 0)
    {
        return;
    }
    const int mark = ModSettings::Choice(g_rows.aimMark);
    const int px = static_cast<int>(g_pointerX), py = static_cast<int>(g_pointerY);
    if (mark == MarkCrosshair || mark == MarkBoth)
    {
        const uint32_t white = Hud::Rgb(240, 240, 240), shade = Hud::Rgb(8, 14, 32, 0x60);
        constexpr int Arm = 9, Gap = 3; // each arm's far and near end from the middle
        Hud::Box(c, px - Arm - 1, py - 2, px + Arm + 1, py + 2, shade);
        Hud::Box(c, px - 2, py - Arm - 1, px + 2, py + Arm + 1, shade);
        Hud::Box(c, px - Arm, py - 1, px - Gap, py + 1, white);
        Hud::Box(c, px + Gap, py - 1, px + Arm, py + 1, white);
        Hud::Box(c, px - 1, py - Arm, px + 1, py - Gap, white);
        Hud::Box(c, px - 1, py + Gap, px + 1, py + Arm, white);
    }
    WorldView::Camera camera;
    if ((mark == MarkLaser || mark == MarkBoth) && g_aimFound && Comfort::ReadCamera(camera))
    {
        const WorldView::Vec her = Comfort::ReadVec(ai.characters + Position);
        int x0, y0, x1, y1;
        if (WorldView::Project(camera, {her.x, her.y + ChestHeight, her.z}, x0, y0) &&
            WorldView::Project(camera, {g_aimPoint.x, g_aimPoint.y + ChestHeight, g_aimPoint.z}, x1, y1))
        {
            DottedLine(c, x0, y0, x1, y1, Hud::Rgb(255, 60, 50));
        }
    }
}

// The mark that follows the pointer while an item of the status screen is dragged: a frame the size of an item's cell, and the cell it
// was picked up from marked too
void DrawDrag(Ps2Cpu* c)
{
    Pointer::Rect from;
    float x, y;
    if (!Pointer::Dragging(from, x, y))
    {
        return;
    }
    const uint32_t amber = Hud::Rgb(255, 200, 80);
    auto frame = [c, amber](int x0, int y0, int x1, int y1) {
        Hud::Box(c, x0, y0, x1, y0 + 2, amber);
        Hud::Box(c, x0, y1 - 2, x1, y1, amber);
        Hud::Box(c, x0, y0, x0 + 2, y1, amber);
        Hud::Box(c, x1 - 2, y0, x1, y1, amber);
    };
    frame(static_cast<int>(from.x0), static_cast<int>(from.y0), static_cast<int>(from.x1), static_cast<int>(from.y1));
    const int px = static_cast<int>(x), py = static_cast<int>(y);
    frame(px - 28, py - 26, px + 28, py + 26);
}
}

bool DragItems() { return On(g_rows.dragItems); }
bool WheelChangesWeapon() { return On(g_rows.wheelWeapon); }
bool AimsAtPointer() { return On(g_rows.pointerAim); }

void TurnToPointer(const ModernCamera::Game& game)
{
    g_aimFound = false;
    if (!AimsAtPointer() || !game.PlayerAiming() || game.PlayerBusy())
    {
        return;
    }
    WorldView::Camera camera;
    if (!Comfort::ReadCamera(camera))
    {
        return;
    }
    const ModernCamera::Vec3 p = game.PlayerPosition();
    const WorldView::Vec her = {p.x, p.y, p.z};
    WorldView::Vec aim;
    // An enemy under the pointer first; otherwise the floor she stands on, where the pointer is over it
    if (!EnemyUnderPointer(camera, aim) && !WorldView::FloorPoint(camera, g_pointerX, g_pointerY, her.y, aim))
    {
        return;
    }
    g_aimFound = true;
    g_aimPoint = aim;
    // Her heading moved toward it, the short way round
    const float here = game.PlayerHeading(), want = WorldView::HeadingTo(her, aim);
    const float delta = std::remainder(want - here, 360.0f);
    game.SetPlayerHeading(here + std::clamp(delta, -TurnDegreesAFrame, TurnDegreesAFrame));
}

void AddSettings()
{
    g_rows.pointerAim = ModSettings::Add({Tab, GroupMouse, "Aim at the mouse pointer",
                                          "Fixed cameras: weapon ready, she faces the pointer", OffOn, 0});
    g_rows.aimMark = ModSettings::Add({Tab, GroupMouse, "Pointer aim mark", "What shows where she aims: crosshair, laser, both",
                                       MarkLabels, MarkCrosshair, nullptr, nullptr, [] { return AimsAtPointer(); }});
    g_rows.invertAim = ModSettings::Add({Tab, GroupMouse, "Invert mouse aim up/down", "Mouse up aims down, in the game's own aiming",
                                         OffOn, 0});
    // (kept in a Classic scenario: how the mouse is read is the PC's, not a change to the game)
    g_rows.rawMouse = ModSettings::AddKept({Tab, GroupMouse, "Raw mouse input", "On: no system pointer acceleration while aiming",
                                            OnOff, 0});
    g_rows.dragItems = ModSettings::Add({Tab, GroupMouse, "Drag items with the mouse",
                                         "Status screen: drop on an item to combine, a partner to give", OffOn, 0});
    g_rows.wheelWeapon = ModSettings::Add({Tab, GroupMouse, "Wheel changes weapon", "In play the mouse wheel equips the next weapon",
                                           OffOn, 0});
    g_rows.quickKeys = ModSettings::Add({Tab, GroupKeys, "Quick item keys", "5 to 8 equip or use the item in pockets 1 to 4",
                                         OffOn, 0});
    for (int n = 0; n < HeldCount; n++)
    {
        g_rows.hold[n] = ModSettings::Add({Tab, n == 0 ? GroupHold : nullptr, HeldControls[n].row, HeldControls[n].description,
                                           HoldToggle, 0});
    }
    Hud::Add(DrawAim);
    Hud::Add(DrawDrag);
}

void AddControls(std::vector<Ps2GameControl>& controls, int playMode)
{
    controls.push_back({QuickKeyNames[0], "Quick item 1", "port", "5", playMode});
    controls.push_back({QuickKeyNames[1], "Quick item 2", "port", "6", playMode});
    controls.push_back({QuickKeyNames[2], "Quick item 3", "port", "7", playMode});
    controls.push_back({QuickKeyNames[3], "Quick item 4", "port", "8", playMode});
    // The PS2's L2 with the right stick, in one key each: no keys by default (F with 1 to 4 does the same), there to be bound
    controls.push_back({CallKeyNames[0], "Call partner 1", "port", "", playMode});
    controls.push_back({CallKeyNames[1], "Call partner 2", "port", "", playMode});
    controls.push_back({CallKeyNames[2], "Call partner 3", "port", "", playMode});
    controls.push_back({CallKeyNames[3], "Call partner 4", "port", "", playMode});
}

void Frame(Ps2Cpu* c)
{
    TellRuntime();
    FollowPointer();
    WheelWeapon(c);
    QuickKeys(c);
    CallKeys();
}
}
