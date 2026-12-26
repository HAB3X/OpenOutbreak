# OpenOutbreak 0.4.0 test build 1

This is a test build, not the main release. The games were played through by our test tool (every scenario of both
games, with no window), but many of the new features below have been checked only by tests and pictures, not by a
person playing. Your saves are kept: the first start of this version backs up your memory card.

Downloads: macOS (one app for Apple silicon and Intel) and Windows x64. Linux is not in this build; the 0.3.0 Linux
downloads still work.

## What is new since 0.3.0

**Classic (PS2).** A preset on the scenario rules page that plays the game exactly as the PS2 does: every change this
port makes to how the game plays is switched off for that scenario.

**Faster and smoother.** Menu fades are instant, loading is faster, and two slowdowns are fixed:
- A very heavy scene (File 2's End of the Road opening) no longer freezes for 30 seconds; it now plays a little slower
  instead.
- The status screen, the pause menu and the results screen no longer get slower the longer they are open.

**Save files.** The Saves tab can keep each save as its own file instead of a PS2 memory card (the card stays the
default).

**Online.** The security fixes from our code review of the three small servers a host runs (the lobby, the relay and the room
list). A player who drops can reconnect.

**Look and play.**
- Photo mode: a free camera over the game.
- The Look row (camera and field-of-view settings), with brightness kept when you change the look.
- A box behind subtitles, so they are easy to read.
- Leon as his own character (not in Classic scenarios).

**Keyboard and mouse.** Better mouse aiming and camera control. Every new key is a row in the Controls tab that you can
rebind or clear. Right click still does nothing and Escape is still the game's pause.

**Picture and sound.**
- Shadow quality "Sharp".
- The crackle in the sound is fixed, and surround sound is supported.

**Fixes found by the playthrough test.** The test tool now plays every scenario of both games, tours 257 of the 309
rooms, and tries Classic and forced actions. The last full run passed 43 of 43.

## Not tested, or not finished

- Most new features (photo mode, save files, reconnect, the Look row, the new mouse controls, surround sound) were built
  and tested by tools, not seen by a person playing.
- Online was not tried between two computers.
- The Windows and Intel Mac downloads were built and checked by tools, not played on those systems.
- The modern movie files (AV1) are not in this build: the games play your disc's own movies, as the PS2 does. The movie
  decoder is not yet bundled for Intel Macs and Windows.

## What is not in it

No game data, no discs, and no copy of the game's code. You need your own disc: the launcher asks for it and makes the
English patch from it on your computer.

## First start

- macOS: the first time, System Settings > Privacy & Security > Open Anyway (the app is not notarised).
- Windows: "Windows protected your PC" > More info > Run anyway (the program is not signed).

SHA-256 of each download is in `SHA256SUMS.txt`.
