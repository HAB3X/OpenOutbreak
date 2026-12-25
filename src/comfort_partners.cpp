// A key for each partner to Follow, Stay or Hold (item 36). The partners are driven by a virtual pad the AI writes each think (the
// partners' AI notes, docs/research/partner-ai.md); after the think, a partner told to Stay has that pad cleared, so it stands where it
// is, and one told to Hold has only its movement cleared (forward, back and run), so it stands and still turns and fires at what comes.
// Pressing the key goes Follow, Stay, Hold and round again, and the screen says what the partner was told.
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "hud.h"
#include "mod_settings.h"
#include "partner_ai.h"

#include <chrono>
#include <string>

namespace Comfort
{
namespace
{
using Clock = std::chrono::steady_clock;

int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
constexpr const char* ControlNames[2] = {"partner_1_command", "partner_2_command"};
constexpr const char* Commands[3] = {"Follow", "Stay", "Hold"};
const char* const CharacterNames[8] = {"Kevin", "Mark", "Jim", "George", "David", "Alyssa", "Yoko", "Cindy"};
constexpr uint32_t PadReleased = 4, PadHeld = 8, PadSticks = 0x20, StickBytes = 16;
constexpr uint32_t Movement = 0x1 | 0x2 | 0x10; // forward, back, run
constexpr double NoticeSeconds = 2.5;

int g_command[2] = {0, 0};
Clock::time_point g_noticeUntil;
std::string g_notice;

const PartnerAi::Layout& Ai()
{
    return Game().characters == &Cheats::File1 ? PartnerAi::File1 : PartnerAi::File2;
}

// The record of the nth partner (0 or 1): the nth of the characters after the player that the game's AI plays; 0 when there is none
uint32_t PartnerRecord(int n)
{
    const PartnerAi::Layout& layout = Ai();
    int seen = 0;
    for (uint32_t i = 1; i < 8; i++)
    {
        const uint32_t record = layout.characters + i * layout.characterSize;
        if (rd8(record + layout.cpu) != 0 && rd16(record) != 0)
        {
            if (seen++ == n)
            {
                return record;
            }
        }
    }
    return 0;
}

void Draw(Ps2Cpu* c)
{
    if (Clock::now() >= g_noticeUntil || !BiohazardControls::InPlay())
    {
        return;
    }
    const int width = static_cast<int>(g_notice.size()) * 10 + 16;
    Hud::Box(c, 6, 410, 6 + width, 434, Hud::Rgb(8, 14, 32, 0x50));
    Hud::Text(c, 14, 414, Hud::Rgb(235, 235, 235), g_notice);
}
}

void PartnersAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Controls", "Partner command keys", "T and Y: Follow, Stay or Hold a partner",
                              OffOn, 0});
    Hud::Add(Draw, Hud::Place::Screen);
}

void PartnersControls(std::vector<Ps2GameControl>& controls, int playMode)
{
    controls.push_back({ControlNames[0], "Partner 1: Follow, Stay, Hold (Comfort)", "port", "T", playMode});
    controls.push_back({ControlNames[1], "Partner 2: Follow, Stay, Hold (Comfort)", "port", "Y", playMode});
}

void PartnersFrame()
{
    for (int n = 0; n < 2; n++)
    {
        const int presses = ps2_take_control_presses(ControlNames[n]);
        if (presses == 0 || g_row < 0 || ModSettings::Choice(g_row) == 0 || !SinglePlay() || !BiohazardControls::InPlay())
        {
            continue;
        }
        const uint32_t record = PartnerRecord(n);
        if (record == 0)
        {
            continue;
        }
        g_command[n] = (g_command[n] + presses) % 3;
        const uint8_t type = rd8(record + Game().characters->field.characterType) & 7;
        g_notice = std::string(CharacterNames[type]) + ": " + Commands[g_command[n]];
        g_noticeUntil = Clock::now() + std::chrono::milliseconds(static_cast<int>(NoticeSeconds * 1000));
    }
}

void PartnerThink(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t record = c->r[4].uw[0];
    original(c);
    if (g_row < 0 || ModSettings::Choice(g_row) == 0)
    {
        return;
    }
    for (int n = 0; n < 2; n++)
    {
        if (g_command[n] == 0 || PartnerRecord(n) != record)
        {
            continue;
        }
        const PartnerAi::Layout& layout = Ai();
        const uint32_t pressed = layout.padPressed;
        if (g_command[n] == 1)
        {
            wr32(record + pressed, 0);
            wr32(record + pressed + PadReleased, 0);
            wr32(record + pressed + PadHeld, 0);
            for (uint32_t i = 0; i < StickBytes; i += 4)
            {
                wr32(record + pressed + PadSticks + i, 0);
            }
        }
        else
        {
            wr32(record + pressed, rd32(record + pressed) & ~Movement);
            wr32(record + pressed + PadHeld, rd32(record + pressed + PadHeld) & ~Movement);
        }
    }
}
}
