// A one-key quick turn (item 43): the key turns her half way round at once, as the remakes' quick turn does.
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "partner_ai.h"
#include "mod_settings.h"

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
constexpr const char* ControlName = "quick_turn";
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
    if (presses % 2 == 0 || g_row < 0 || ModSettings::Choice(g_row) == 0 || !BiohazardControls::InPlay())
    {
        return;
    }
    // Her facing (a 16-bit turn at +0x92, 0 towards +z) turned half a turn at once: the game's own quick turn needs run pressed with the
    // stick pulled back and plays its animation, which the stick the camera's way cannot be made to start from here (the checks
    // in the game's Char_CheckQuickTurn read her virtual pad)
    const PartnerAi::Layout& layout = Game().characters == &Cheats::File1 ? PartnerAi::File1 : PartnerAi::File2;
    wr16(layout.characters + Facing, static_cast<uint16_t>(rd16(layout.characters + Facing) + 0x8000));
}
}
