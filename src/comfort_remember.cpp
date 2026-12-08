// The scenario and the character chosen last are where the selects start (item 40). The game starts the scenario select on the
// newest scenario and the character select on the first character; with this on, the scenario wheel starts on the scenario played
// last and the character wheel turns to the one played last. What was chosen is kept in comfort.txt in the settings folder.
#include "comfort.h"
#include "comfort_features.h"

#include "guest_memory.h"
#include "mod_settings.h"
#include "pointer.h"

#include "ps2/runtime.h"

#include <fstream>
#include <sstream>

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
std::string g_path;
int g_scenario = -1, g_character = -1; // the last chosen (-1: none yet)
bool g_loaded = false;

// The selects' steps: the scenario select is 8, the character select 9, the partners' 10, the difficulty 11
constexpr uint8_t StepStart = 6, StepScenario = 8, StepCharacter = 9, StepPartner = 10, StepEnd = 12;
constexpr int Characters = 8;
constexpr uint32_t PadRight = 1u << 5, PadLeft = 1u << 7;
constexpr int PressGap = 14; // game frames between one press of the wheel and the next (its turn takes about 8)

bool g_scenarioApplied = false;
bool g_characterDone = false;
int g_lastCharacter = -1;     // the character the wheel was on last while the character select was up
int g_sincePress = 0, g_presses = 0, g_before = -1;
bool g_flipped = false;      // Right turns the character wheel down, not up
bool g_pressedRight = true;  // the last press was Right

void Load()
{
    g_loaded = true;
    std::ifstream file(g_path);
    std::string line;
    while (std::getline(file, line))
    {
        const size_t equals = line.find('=');
        if (equals == std::string::npos)
        {
            continue;
        }
        const int value = std::atoi(line.c_str() + equals + 1);
        if (line.compare(0, equals, "scenario") == 0)
        {
            g_scenario = value;
        }
        else if (line.compare(0, equals, "character") == 0)
        {
            g_character = value;
        }
    }
}

void Save()
{
    if (g_path.empty())
    {
        return;
    }
    std::ofstream file(g_path);
    file << "scenario=" << g_scenario << "\ncharacter=" << g_character << "\n";
}

// The select's work, when the select is up
uint32_t SelectWork()
{
    const Layout& game = Game();
    if (!Pointer::OverlayLoaded(game.selectOverlay))
    {
        return 0;
    }
    const uint32_t work = GuestMemory::Pointer(rd32(game.selectPointer));
    return work >= GuestMemory::Low && work < GuestMemory::Main - 0x9000 ? work : 0;
}

uint32_t TitleWork()
{
    const uint32_t work = GuestMemory::Pointer(rd32(Game().titleState));
    return work >= GuestMemory::Low && work < GuestMemory::Main - 0x100 ? work : 0;
}

void Remember(int& slot, int value)
{
    if (value >= 0 && value != slot)
    {
        slot = value;
        Save();
    }
}

void StartScenario(uint32_t work)
{
    const Layout& game = Game();
    const int files = static_cast<int>(rd32(work + game.selectFiles));
    for (int i = 0; i < files && i < 35; i++)
    {
        if (static_cast<int>(rd32(work + game.selectFile + 4u * static_cast<uint32_t>(i))) == g_scenario)
        {
            wr32(work + game.selectCurrent, static_cast<uint32_t>(i));
            return;
        }
    }
}

void StartCharacter(uint32_t work, uint32_t title)
{
    const Layout& game = Game();
    const int now = rd8(title + game.titleCharacter);
    if (g_before >= 0 && now != g_before)
    {
        // the wheel moved: which way tells whether Right turns it up (to the next character) or down
        const bool movedUp = (now - g_before + Characters) % Characters == 1;
        g_flipped = g_pressedRight != movedUp;
    }
    g_before = now;
    if (now == g_character || g_presses > 24 || g_character >= Characters)
    {
        g_characterDone = true;
        return;
    }
    if (++g_sincePress < PressGap || rd8(work + game.selectStep) != 1)
    {
        return; // wait for the wheel to be still and ready (the step byte is 1)
    }
    const int up = (g_character - now + Characters) % Characters;
    const bool forward = up <= Characters / 2;
    g_pressedRight = forward != g_flipped;
    ps2_press_buttons(g_pressedRight ? PadRight : PadLeft, 0.05);
    g_sincePress = 0;
    g_presses++;
}
}

void RememberFolder(const std::string& folder)
{
    if (!folder.empty())
    {
        g_path = folder + (folder.back() == '/' ? "" : "/") + "comfort.txt";
    }
}

void RememberAddSettings()
{
    if (Game().selectCurrent == 0)
    {
        return; // this game's select screens are not mapped
    }
    g_row = ModSettings::Add({"Comfort", "Saving time", "Remember last choices",
                              "The scenario and character selects start on the scenario and character you played last", OffOn, 0});
}

void RememberFrame()
{
    if (g_row < 0 || ModSettings::Choice(g_row) == 0)
    {
        return;
    }
    if (!g_loaded)
    {
        Load();
    }
    const Layout& game = Game();
    const uint32_t work = SelectWork();
    const uint8_t step = work != 0 ? rd8(work + game.selectScreen) : 0;
    if (step < StepStart || step >= StepEnd)
    {
        g_scenarioApplied = g_characterDone = false;
        g_sincePress = g_presses = 0;
        g_before = -1;
        g_lastCharacter = -1;
        return;
    }
    const uint8_t sub = rd8(work + game.selectStep); // the select's own step within a screen
    if (!g_scenarioApplied && g_scenario >= 0 && (step == StepStart + 1 || (step == StepScenario && sub == 0)))
    {
        StartScenario(work);
        g_scenarioApplied = true;
    }
    if (step >= StepCharacter)
    {
        const uint32_t cursor = rd32(work + game.selectCurrent);
        if (cursor < 35)
        {
            Remember(g_scenario, static_cast<int>(rd32(work + game.selectFile + 4 * cursor)));
        }
    }
    const uint32_t title = TitleWork();
    if (title == 0)
    {
        return;
    }
    if (step == StepCharacter && sub == 1 && !g_characterDone && g_character >= 0)
    {
        StartCharacter(work, title);
    }
    if (step == StepCharacter)
    {
        g_lastCharacter = rd8(title + game.titleCharacter); // (File 2 puts the wheel back to the first as the partners' select comes up)
    }
    else if (step == StepPartner)
    {
        Remember(g_character, g_lastCharacter);
    }
}
}
