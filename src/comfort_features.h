// What each comfort option's file gives comfort.cpp: its rows, and what it does each game frame. Internal to src/comfort*.cpp.
#pragma once

#include "ps2/runtime.h"

#include <string>
#include <vector>

namespace Comfort
{
// 33: the scenario's time and the virus gauge as a percentage drawn in play (comfort_readout.cpp)
void ReadoutAddSettings();
// 34: the status screen and the map stop the game (comfort_pause.cpp)
void PauseAddSettings();
// 39: hold any button to skip a cutscene (comfort_skip.cpp)
void SkipAddSettings();
void SkipTick(); // each vertical blank (the movies' frames never reach the frame end)
// The fades between rooms made shorter (comfort_rooms.cpp)
void RoomsAddSettings();
void RoomsFrame();
// 40: the scenario and the character chosen last are the ones the selects start on (comfort_remember.cpp)
void RememberAddSettings();
void RememberFrame();
void RememberFolder(const std::string& folder);
// 41: every scenario, costume and collection item unlocked (comfort_unlock.cpp)
void UnlockAddSettings();
void UnlockFrame();
// 43: a key that turns her about (comfort_quickturn.cpp)
void QuickTurnAddSettings();
void QuickTurnControls(std::vector<Ps2GameControl>& controls, int playMode);
void QuickTurnFrame();
// 31: the door's motion played faster (comfort_door.cpp)
void DoorAddSettings();
// Item 11 of 24 December: the menus' fades arrive at once (comfort_fades.cpp)
void FadesAddSettings();
// Item 13 of 24 December: file reads without the library's vertical-blank waits (comfort_loading.cpp)
void LoadingAddSettings();
// 37: a box behind the subtitles (comfort_subtitle.cpp)
void SubtitleAddSettings();
// The box for a message's text (one line, or two with a line feed between) with `timer` frames left to show, in the picture's
// 640 x 448: its edges, and `fade` out of 21, how much of its darkness it has (the lines fade out over their last 21 frames).
// Empty (right == left) when nothing is on screen. Pure: tests/comfort_subtitle_test.cpp
struct SubtitleBox
{
    int left, top, right, bottom;
    int fade;
};
SubtitleBox SubtitleBoxFor(const char* text, int timer);
// 60: hold a key to list the controls (comfort_bindings.cpp)
void BindingsAddSettings();
void BindingsControls(std::vector<Ps2GameControl>& controls, int playMode);
// 59: a key that saves the picture (comfort_screenshot.cpp)
void ScreenshotAddSettings();
void ScreenshotControls(std::vector<Ps2GameControl>& controls, int playMode);
void ScreenshotFrame();
// 89: a key that hides what is added to the picture (comfort_recording.cpp)
void RecordingAddSettings();
void RecordingControls(std::vector<Ps2GameControl>& controls, int playMode);
void RecordingFrame();
// 53: a key held to run the game faster (comfort_fast.cpp)
void FastAddSettings();
void FastControls(std::vector<Ps2GameControl>& controls, int playMode);
void FastFrame();
// 45: health bars over the enemies and the damage as numbers (comfort_enemies.cpp)
void EnemiesAddSettings();
// The Advanced fold of the Controls group: whether its rows are shown now
bool AdvancedShown();
// 44: a dot on the enemy being aimed at (comfort_aim.cpp)
void AimAddSettings();
// 36: keys that tell each partner to Follow, Stay or Hold (comfort_partners.cpp)
void PartnersAddSettings();
void PartnersControls(std::vector<Ps2GameControl>& controls, int playMode);
void PartnersFrame();
}
