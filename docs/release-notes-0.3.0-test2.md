# OpenOutbreak 0.3.0 test build 2

> This release's downloads replace the earlier test build 1 files. The source is on the branch `release-0.3.0-test1`.

This is a test build, not the main release. Much of it has been seen only in pictures and tests, not played through. Your saves are kept: the
first start of this version backs up your memory card.

## What is new since test build 1

**Online, rebuilt around the game's own screens.** Network Play now opens a small Host / Join box like the difficulty box. Host and Join are pages
in the look of the game's Rule screen. After that you are in the game's own online screens: Select Area, the area page, the room list, the Rule screen
and the waiting room, with our extra rows added. The host's custom settings (the Custom difficulty rows and the extra rules) reach every game in
the room, and the waiting room shows the rule set, difficulty, players and a hidden address. The game's PS2 chores (the NET file and the card
format questions) are answered for you. Choosing the old PS2 server still goes to the game's own network setup and login: the Obsrv login page
comes up.

**Two File 2 games on one computer stay connected.** The "connection was unstable" cut after Start had a real cause: a game that dialled the game
server a few seconds after its peer was treated as missed, and both were cut at the end of the opening movie. The lobby now starts all the games of a
match together.

**Keyboard and mouse everywhere.** Combine and Give act on the item under the pointer; the difficulty box keeps its four labels when Custom is marked,
and the Custom page opens with its first row marked; the Controls tab no longer has two actions on one key; M closes the map; the pause opens on its
first tab and Select closes it; every added readout follows the HUD placement; no hidden hotkeys; every label and description in the settings fits
on its line. Closing the window or choosing Quit now always ends the program.

## Not tested, or not finished

- Online has been tried with two games on one Mac, not on two computers, and a real second player has not joined from another machine.
- File 1 online: hosting works as far as the game's own waiting place; joining a room and the game's room list were not reached. A chat line reaching
  a host is contained, not fixed at its root.
- Ready marks show for the host's side; the map vote, mute and kick are not built. The host's rules reach every game but were not seen changing
  play.
- Comfort: enemy health bars, the dark box behind subtitles and hold-to-skip on File 2's opening movie do not work; damage numbers, the aim dot and
  the door speed were not seen. The virus gauge percent and hold-to-skip on File 1's cutscenes work.
- The sound's audio cues for doors and pickups do not work yet.
- Auto resolution, the OpenGL window's SMAA and in-between frames, 120 and 144 Hz screens, first-person aiming and the third-person camera at doors
  and stairs have not been seen in play. The light bar has not been tried on a real controller.
- The Windows, Linux and Intel Mac downloads were built and checked by tools, not played on those systems.

## What is not in it

No game data, no discs, and no copy of the game's code. The decompilation the port is built on is a separate public repository:
https://github.com/HAB3X/Biohazard-1-2-Decomp
