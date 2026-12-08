# OpenOutbreak 0.3.0 test build 1

This is a test build, not the main release. It holds a lot of new work, and much of it has been seen only in pictures and tests, not played through.
Take it as a preview. The launcher only offers it to people who have switched on test builds. Your saves are kept: the first start of this version
backs up your memory card.

## What is new

**Difficulty.** The game's own difficulty box now lists Easy, Normal, Hard and Very Hard from the start, with a Custom box under them. Custom opens
a page of numbers: how fast the virus gauge rises, how much a bite adds to it, how much damage a hit does, and how fast the scenario's timers run.
Partner AI and inventory size sit on the new Gameplay tab and apply on every level.

**Partners and inventory.** An Improved partner AI with a switch for each ability: sharing items and ammunition, using healing, handing over key
items, opening doors, using weapons, how close they follow and how bold they are. Item slots for you and each partner, from 2 to 8.

**Online.** Pages for hosting and joining in the look of the original lobby, with room codes, a hidden address, ready marks, map votes, and kick and
mute, and a lobby server. These are our own pages: the game's original lobby screens are not used yet, and the real game has not yet been logged into the lobby server. Choosing the old PS2 server still goes to the game's own network setup and login. Treat online as a preview.

**Display.** Picture fit (Fit, Fill, Stretch), SMAA, V-sync Off, On and Adaptive, aspect choices up to 32:9, HUD at the edges or centred, and an
Auto resolution. In-between frames for the 60 frames a second mode.

**Camera.** A rebuilt Modern camera in both games, first-person look keys, and the F7 key gone: the view is chosen in the Camera tab.

**Sound.** The jukebox, the sound mix and output device choice.

**Comfort.** A Comfort tab: shorter door animations, a dark box behind subtitles, a really-paused status screen, health bars and damage numbers,
and more. Every one is off until you switch it on.

**Saves and help.** A Saves tab (profiles, a backup now, put back the newest backup, bring in a PCSX2 card), a Help tab (statistics, a problem report
you can attach to an issue, first-time hints, this list), a run timer, and a light bar on a DualSense or DualShock 4 that shows your health.

**Menus.** The pause settings and the main menu's Options are the game's own screens in both games. Right click does nothing in menus. There are no
function keys or hidden hotkeys: every feature is a row in the settings.

## Not tested, or not finished

- The sound's audio cues for doors and pickups do not work yet, and the typed-text speech is unseen.
- Auto resolution and the HUD at the edges have not been seen in play. The OpenGL window's SMAA and in-between frames have never run in a game, and
  nothing was seen on a 120 or 144 Hz screen.
- First-person aiming, and the third-person camera at doors, stairs and in network play, are unchecked.
- The jukebox is unproven in play. The sound mix was compared with the console's by reading code, not by listening.
- Online: the lobby, hosting and joining have only been tried against test servers on one computer. The old PS2 servers still go through the game's
  own login as before.
- The new rows from the rules agent (item and enemy settings) do not travel online yet: a room carries only the four original Custom numbers.
- The light bar has not been tried on a real controller.

## What is not in it

No game data, no discs, and none of the converted decompiled code (it stays in a private repository).
