// Shorter fades between rooms. A door to the next room (the decompilation's GamePhase_ChangeRoom, phase 3 of the game task) fades the
// picture to black over 32 frames (LevelFade_ToColour(0x20), step 0) and waits for the fade to end (step 1, LevelFade_IsDone) before
// the room is loaded; the room then fades in over 120 frames (LevelFade_FromColour(0x78), step 7) while the game is already playing. This
// option makes the first 8 frames and the second 30: the fade's step (gLevelFade.step) is made larger once the game has started the
// fade, so the game's own wait ends sooner, and its loading and everything else go on as they were.
// Offline single play only (src/saving_time.h says why).
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "mod_settings.h"
#include "saving_time.h"

#include "ps2/iop.h"

#include <cstring>

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};

// The level fade (gLevelFade, the decompilation's LevelFade: mode at 0, level at 0xC, step at 0x10), each game's
constexpr uint32_t FadeFile1 = 0x2F8890, FadeFile2 = 0x308050;
constexpr uint32_t ModeOffset = 0, StepOffset = 0x10;
// The game's state (Layout::gameState): the phase (state) at +0 and the step inside it at +1
constexpr uint32_t PhaseOffset = 0, StepInPhaseOffset = 1;

SavingTime::RoomChangeWatcher g_watcher;
uint64_t g_frames = 0;          // game frames seen
uint8_t g_lastPhase = 0xFF;
uint64_t g_phaseSince = 0;      // the frame the room change began at
bool g_shortened = false;       // this room change's fade out was cut short

float ReadFloat(uint32_t address)
{
    const uint32_t bits = rd32(address);
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
}

void RoomsAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Saving time", "Quicker room changes",
                              "Shorter fades when going through a door",
                              OffOn, 0});
}

void RoomsFrame()
{
    const Layout& game = Game();
    const uint32_t fade = &game == &File1 ? FadeFile1 : FadeFile2;
    SavingTime::Sample s{};
    s.optionOn = g_row >= 0 && ModSettings::Choice(g_row) != 0;
    s.singlePlay = SinglePlay();
    s.gameRunning = BiohazardControls::GameTaskUp();
    s.phase = rd8(game.gameState + PhaseOffset);
    s.step = rd8(game.gameState + StepInPhaseOffset);
    s.fadeMode = rd8(fade + ModeOffset);
    s.fadeStep = ReadFloat(fade + StepOffset);
    g_frames++;
    // A line in the log for each room change, so a run shows how many frames it took (in single play, whatever the option)
    if (s.gameRunning && s.singlePlay && s.phase != g_lastPhase)
    {
        if (s.phase == SavingTime::PhaseChangeRoom)
        {
            g_phaseSince = g_frames;
            g_shortened = false;
        }
        else if (g_lastPhase == SavingTime::PhaseChangeRoom)
        {
            Ps2::Log("room change: %llu frames from the door to play (quicker room changes %s)",
                     static_cast<unsigned long long>(g_frames - g_phaseSince), g_shortened ? "on" : "off");
        }
    }
    g_lastPhase = s.gameRunning ? s.phase : 0xFF;
    const float step = g_watcher.Update(s);
    if (step != 0.0f)
    {
        g_shortened = true;
        Ps2::Log("room change: fade step %g -> %g (frame %llu)", s.fadeStep, step, static_cast<unsigned long long>(g_frames));
        uint32_t bits;
        std::memcpy(&bits, &step, sizeof(bits));
        wr32(fade + StepOffset, bits);
    }
}
}
