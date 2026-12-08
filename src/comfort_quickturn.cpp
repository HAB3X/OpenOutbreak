// A one-key quick turn (item 43). The game already turns her about when run is pressed while the stick is pulled back (its
// Char_CheckQuickTurn); this key does both at once: it pulls the stick back and presses run for a moment.
#include "comfort.h"
#include "comfort_features.h"

#include "comfort_world.h"
#include "controls.h"
#include "partner_ai.h"
#include "mod_settings.h"

#include <cmath>

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
constexpr const char* ControlName = "quick_turn";
constexpr uint32_t PadCross = 1u << 14;
constexpr double HoldSeconds = 0.12;
constexpr uint32_t Facing = 0x92;
}

void QuickTurnAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Controls", "Quick turn key",
                              "X turns you about at once", OffOn, 0});
}

void QuickTurnControls(std::vector<Ps2GameControl>& controls, int playMode)
{
    controls.push_back({ControlName, "Quick turn (Comfort)", "port", "X", playMode});
}

void QuickTurnFrame()
{
    const int presses = ps2_take_control_presses(ControlName);
    if (presses == 0 || g_row < 0 || ModSettings::Choice(g_row) == 0 || !BiohazardControls::InPlay())
    {
        return;
    }
    // The game's quick turn is run pressed while the stick is pulled back, and the stick's direction is the camera's, not hers: back is
    // the way opposite to where she faces. Her facing (a 16-bit turn at +0x92, 0 towards +z, a quarter turn towards +x) is put into
    // the stick's frame (the camera's right and forward, on the floor)
    const PartnerAi::Layout& layout = Game().characters == &Cheats::File1 ? PartnerAi::File1 : PartnerAi::File2;
    Camera camera;
    float x = 0.0f, y = 1.0f;
    if (ReadCamera(camera))
    {
        const float turn = static_cast<float>(rd16(layout.characters + Facing)) * (6.2831853f / 65536.0f);
        const float wx = -std::sin(turn), wz = -std::cos(turn); // the way opposite to hers, on the floor
        const float forward = std::sqrt(camera.forward.x * camera.forward.x + camera.forward.z * camera.forward.z);
        if (forward > 0.01f)
        {
            x = wx * camera.right.x + wz * camera.right.z;
            y = -(wx * camera.forward.x + wz * camera.forward.z) / forward; // (the stick's up is -y)
        }
    }
    ps2_push_stick(0, x, y, HoldSeconds);
    ps2_press_buttons(PadCross, HoldSeconds);
}
}
