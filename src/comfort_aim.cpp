// A dot on what you are aiming at (item 44). With the classic fixed cameras the game turns her to a target when the weapon is
// readied (R1) and keeps it in the record's target (+0x24, "the aim's target": the record of an enemy); this puts a small dot on
// that enemy, at its chest, drawn with src/hud.h. Nothing is drawn with no target or the weapon down.
#include "comfort.h"
#include "comfort_features.h"

#include "comfort_world.h"
#include "controls.h"
#include "guest_memory.h"
#include "hud.h"
#include "mod_settings.h"
#include "partner_ai.h"

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
constexpr uint32_t Target = 0x24, Position = 0x38, PadHeld = 8;
constexpr uint32_t Ready = 0x400; // the virtual pad's ready (R1)
constexpr float ChestHeight = 110.0f;
constexpr int Dot = 4;

void Draw(Ps2Cpu* c)
{
    if (g_row < 0 || ModSettings::Choice(g_row) == 0 || !BiohazardControls::InPlay())
    {
        return;
    }
    const PartnerAi::Layout& layout = Game().characters == &Cheats::File1 ? PartnerAi::File1 : PartnerAi::File2;
    const uint32_t player = layout.characters;
    if ((rd32(player + layout.padPressed + PadHeld) & Ready) == 0)
    {
        return;
    }
    const uint32_t target = rd32(player + Target);
    // an enemy's record: one of the 50
    const uint32_t first = EnemyRecord(0);
    if (target < first || target >= first + layout.enemySize * EnemyCount || (target - first) % layout.enemySize != 0 ||
        rd16(target) == 0 || static_cast<int16_t>(rd16(target + layout.hp)) <= 0)
    {
        return;
    }
    Camera camera;
    Vec at = ReadVec(target + Position);
    at.y += ChestHeight;
    int x, y;
    if (ReadCamera(camera) && Project(camera, at, x, y))
    {
        Hud::Box(c, x - Dot - 1, y - Dot - 1, x + Dot + 1, y + Dot + 1, Hud::Rgb(8, 14, 32, 0x60));
        Hud::Box(c, x - Dot, y - Dot, x + Dot, y + Dot, Hud::Rgb(255, 80, 70));
    }
}
}

void AimAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Seeing things", "Aim dot on the target", "A red dot on the enemy you are aiming at",
                              OffOn, 0});
    Hud::Add(Draw);
}
}
