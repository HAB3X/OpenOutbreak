// What the "saving time" options decide, apart from the game: no memory or runtime in here, so a test can run it.
//
// Both options act in offline single play only. Online, every player's game must go through the same scenes at the same pace, so a
// player who skipped a cutscene or cut a fade short would fall out of step with the others: there the options do nothing.
#pragma once

#include <cstdint>

namespace SavingTime
{
// Whether a held button may skip the scene now: the option is on, the game is in single play, and a scene is playing
bool SkipAllowed(bool optionOn, bool singlePlay, bool inScene);

// The game's phases that matter here (gGame.state, the decompilation's GAME_PHASE_*) and how long the original makes its fades.
// The door's fade out is LevelFade_ToColour(0x20) (GamePhase_ChangeRoom, step 0), the fade in LevelFade_FromColour(0x78) (its step 7)
constexpr uint8_t PhasePlaying = 2, PhaseChangeRoom = 3;
constexpr int FadeOutFrames = 0x20, FadeInFrames = 0x78;
// What they are cut to
constexpr int QuickFadeOutFrames = 8, QuickFadeInFrames = 30;
// The level fade's modes (gLevelFade.mode)
constexpr uint8_t FadeRising = 1, FadeFalling = 2;

// What the game's memory shows at the end of one game frame
struct Sample
{
    bool optionOn;
    bool singlePlay;
    bool gameRunning; // the game's own task is up (the phase byte means something)
    uint8_t phase;    // gGame.state
    uint8_t step;     // gGame.step
    uint8_t fadeMode; // gLevelFade.mode
    float fadeStep;   // gLevelFade.step: the level's change each frame (positive rising to the colour, negative falling away)
};

// Watches the frames of a room change and says when to make its fades quicker. The fade's step is a float the game's fade task adds
// to its level each frame: a larger step ends the fade sooner, and the game's own wait (LevelFade_IsDone) ends with it.
class RoomChangeWatcher
{
public:
    // The step to write to the level fade now, or 0 when it should be left as it is
    float Update(const Sample& s);

private:
    uint8_t m_previousPhase = 0;
    bool m_outDone = false;   // this room change's fade out is already cut short
    bool m_inPending = false; // the fade out was cut short, so the fade in that follows the room change is cut short too
};
}
