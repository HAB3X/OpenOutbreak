// Shorter door animations (item 31). A character going through a door plays the door's motion at the speed in her record (the
// decompilation's Char_StepDoor: its steps 5 and 6 tick the motion by that speed, 1.0 as it sets it up). With this on, the speed is
// raised for those steps, so the door opens and she is through sooner; the fade and the room's loading are the game's own.
#include "comfort.h"
#include "comfort_features.h"

#include "mod_settings.h"

#include <cstring>

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const Choices[] = {"Off", "Faster", "Fastest", nullptr};
constexpr float Speeds[] = {1.0f, 2.5f, 6.0f};
// The record's steps (act[2], at +0xA): the door motion starts at 5 and runs through 6
constexpr uint32_t StepByte = 0xA;
constexpr uint8_t StepMotion = 5, StepMotionEnd = 6;
}

void DoorAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Saving time", "Door animation speed",
                              "How fast the door opens when you go through. Off: as the game plays it", Choices, 0});
}

void DoorStep(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t record = c->r[4].uw[0];
    original(c);
    const int choice = g_row >= 0 ? ModSettings::Choice(g_row) : 0;
    if (choice == 0 || !SinglePlay())
    {
        return;
    }
    const uint8_t step = rd8(record + StepByte);
    if (step >= StepMotion && step <= StepMotionEnd)
    {
        const float speed = Speeds[choice];
        uint32_t bits;
        std::memcpy(&bits, &speed, sizeof(bits));
        wr32(record + Game().characters->field.speed1, bits);
    }
}
}
