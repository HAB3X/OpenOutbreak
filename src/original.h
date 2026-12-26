// The Original gate: whether the scenario being played is the PS2 game untouched. It is the one thing every change of this port's to how the
// game plays asks before it acts. The player reaches it in two places only (owner, 2026-12-08: Classic is an option, not a mode): the
// "Classic (PS2)" row on the scenario rules screen (the Difficulty page), which switches the gate on for the scenario started from that
// screen, and the Controls tab's Control scheme (src/classic_controls.h), which sets the control rows alone to the PS2's.
//
// While the gate is on, every settings row reads as the PS2 game's own value (ModSettings::Choice, src/mod_settings.h), so a feature that
// reads its row needs no check of its own; the player's choices stay stored and come back when the scenario ends. A change that has no row
// asks Mods::Original() itself. What a PC needs to play at all is left alone: the keys and the pointer, the settings screen, the window
// and resolution, the volumes, the saves, the language and the online screens (rows added with ModSettings::AddKept).
#pragma once

namespace Mods
{
// True while the scenario being played is the untouched game. Any thread
bool Original();
// Set as a scenario starts and cleared when the game is back at its menus (src/native_settings.cpp)
void SetOriginal(bool on);

// The "Classic (PS2)" row, added once before the game starts: first on the Difficulty page
void AddOriginalSetting();
// Whether that row is On and offered: the scenario started from the rules screen is then played with the gate on
bool ClassicChosen();

// A character this port added (Leon, src/leon.h: only in a build with OO_LEON on) cannot be played as the untouched game: the PS2 game has no such character.
// `chosen` says whether the character picked on the select is one of ours. While it says so, the Classic (PS2) row is off the
// rules page and ClassicChosen is false, whatever the row holds from an earlier scenario. Set once, before the game starts
void ClassicNotOfferedWith(bool (*chosen)());
}
