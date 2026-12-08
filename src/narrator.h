// The game's text read aloud by the computer's voice (ps2/speech.h), for players who can't read the screen: the item the menu's
// cursor is on when it moves, and the lines the game draws that aren't menu items (its messages and notes) as they appear. Both are
// switches of the Audio tab, off at first (the game as it was). The settings screens of our own say their rows through Say
#pragma once

namespace Narrator
{
// The switches' rows (before the game starts; none where the system has no voice)
void Use();
// Once a vertical blank, after the pointer's finders have run
void Update();
// A line of ours (UTF-8) said now when the menus are read aloud: the settings screen's rows and their values
void Say(const char* utf8);
// Whether the menus are being read aloud
bool Reading();
}
