// The comfort options: small things that make either game nicer to play on a PC, each a row in the game's own settings screens and
// off (the original game's behaviour) until the player turns it on. Each lives in its own file (comfort_*.cpp); this header is the
// part they share: where each game keeps what they read, and how they are installed.
#pragma once

#include "cheats.h"

#include <cstdint>
#include <string>
#include <vector>

#include "ps2/runtime.h"

namespace Comfort
{
// Where one game keeps what the comfort options read or change (the decompilation's names in brackets; File 2's addresses are
// from the decompilation's shared symbol list)
struct Layout
{
    // The scenario's state (D_0048BF60): the play time is the bytes at +0x30 (hours, minutes, seconds) and +0x33 (frames of 60)
    uint32_t gameState;
    // The select screens: the word holding the select's work's address, the work's byte for which select is up, its sprite
    // records' offset, and the word holding the title's work's address (src/native_settings.h's SelectLayout, the same values)
    uint32_t selectPointer, selectScreen, titleState;
    // Inside the select's work (the word at selectPointer): its step byte (the select's own, within a screen), how many scenarios are listed, the
    // list of them (32-bit scenario numbers), the one the wheel is on; and in the title's work the character the wheel is on. 0 for
    // a field not found in this game
    const char* selectOverlay;
    uint32_t selectStep, selectFiles, selectFile, selectCurrent, titleCharacter;
    // The system save block (D_00301D60): the unlocked scenarios, the costumes and the collection are in it (0: not found here)
    uint32_t save;
    // The game's camera (its eye, its target, its field of view: three floats, three floats, one float)
    uint32_t cameraEye, cameraTarget, cameraFov;
    // The subtitles' window (D_007209B0)
    uint32_t subtitles;
    // Single play or network play: the byte (0 single play)
    uint32_t playMode;
    // The Cheats layout of the game: the characters' records, their virus gauge and its maxima
    const Cheats::Layout* characters;
    // CRI's file server (ADXT_ExecFsSvr): what moves a file read on, run by the library each vertical blank
    uint32_t fileServer;
};

extern const Layout File1;
extern const Layout File2;

// The game's layout, before anything else here is used
void Use(const Layout& layout);
// The rows of the settings screens; once, before the game starts
void AddSettings();
// The folder the game keeps its settings in: what the options remember is kept in it
void SettingsFolder(const char* folder);
// A character's door step, as recompiled (the override of the game's Char_StepDoor)
void DoorStep(Ps2Cpu* c, Ps2Function original);
// The covers' step, as recompiled (the override of the game's Fade_StepFullAndArea): a menu's fade arrives at once
void FadeStep(Ps2Cpu* c, Ps2Function original);
// A file read's state, as recompiled (the override of CRI's ADXF_GetStat): a read still going is moved on there and then
void ReadStatus(Ps2Cpu* c, Ps2Function original);
// A frame of play and the play time's count, as recompiled (the overrides of the game's service_scenario_gameplay_workers... and
// PlayTime_Count): left out while the status screen or the map is up and the game is set to stop
void PauseWorkers(Ps2Cpu* c, Ps2Function original);
void PauseTime(Ps2Cpu* c, Ps2Function original);
// A partner's think, as the partners' AI leaves it (the override of the game's, chained after src/partner_ai.h's Think): a partner told
// to Stay or Hold has its virtual pad cleared of what moves it
void PartnerThink(Ps2Cpu* c, Ps2Function original);
// The save block copied into the save image the game writes to the card, and a loaded save's records copied back, as recompiled
// (the overrides of the game's reset_save_image and read_game_records_from_save): "Unlock everything" kept out of the player's save
void UnlockSaveImage(Ps2Cpu* c, Ps2Function original);
void UnlockSaveLoaded(Ps2Cpu* c, Ps2Function original);
// The subtitles drawn, as recompiled (the override of the game's draw_message_subtitle)
void SubtitleDraw(Ps2Cpu* c, Ps2Function original);
// The keys the options add to the game's controls (the Controls tab), for the controls' mode named Play
void AddControls(std::vector<Ps2GameControl>& controls, int playMode);
// Each vertical blank, on the game's side (src/controls.cpp's): what must go on while a movie plays
void Vblank();
// Once a game frame, at its end (src/mods.cpp)
void Frame();

// A new picture's path in the Pictures folder, without its ".png" (what ps2_screenshot takes): ~/Pictures/OpenOutbreak/
// <game>-<date>-<time>, with -2, -3... added when that second already has a picture. The folder is made. For the screenshot
// key (comfort_screenshot.cpp) and photo mode (src/photo.h)
std::string NewPicturePath();

// What the options read in common
const Layout& Game();
// Whether this is single play (the options that change the game's rules act there only)
bool SinglePlay();
}
