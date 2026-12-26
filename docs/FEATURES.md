# What OpenOutbreak does, and where it is going

OpenOutbreak is a native PC version of Biohazard Outbreak File 1 and File 2. This page lists what the project gives you and what is planned.
Each line says where it stands:

- **Done**: in the game now.
- **Early**: works, but unfinished.
- **Planned**: not started or only designed.

This is a list of goals, not a promise of dates.

## Running anywhere

- **A real PC game (Early).** A native Mac, Windows and Linux program, not an emulator. Steam Deck, ARM machines and consoles could follow.
- **Faster, smoother play (Done).** No emulation overhead, so it runs cool and quiet. Fades are instant and loading is fast.
- **Long-term preservation (Done).** The game does not depend on PS2 hardware or emulators surviving. The C source is the game, documented.

## Rendering and graphics

- **Any resolution and widescreen (Done).** No stretching, as emulators do.
- **High frame rates (Planned).** 60, 120 or more. The decompiled code shows exactly which parts assume 30 frames a second. 60 is experimental in File 1 now.
- **Sharper shadows, lighting and textures (Early).** The Sharp shadow quality is done.
- **A modern renderer (Planned, in steps).** Replace the PS2's graphics chip work with Metal or Vulkan, with proper anti-aliasing and no PS2 blur.
- **HD texture and model packs (Planned).** Loaded by name, because each file is known.
- **Field of view, camera and photo mode (Done).**
- **Fixes for original drawing bugs (Planned).** For example, the File 2 opening draws 460 passes a frame.

## Sound and video

- **Clean, crackle-free sound (Done).**
- **Surround sound (Done).**
- **Higher-quality music and voices (Planned).** Swapped in once the sound library's playback is fully understood.
- **Modern movie files (Done).** Instead of the PS2's old video format.
- **Separate volume sliders (Planned).** Music, voices and effects.

## Controls

- **Real keyboard and mouse (Done).** Aiming understands the game; it is not just a key remapper.
- **Any controller, with rebinding (Planned).**
- **Modern control options (Planned).** An alternative to tank controls, built on how the movement code works.

## Online play

- **Online without the PS2 network adapter or DNAS (Early).** DNAS is Sony's old disc check. The checks it makes are known.
- **Security fixes (Done).** The original online code trusts what other players send. The holes found in the code sweep are closed.
- **Reconnecting after a dropout (Done).**
- **Cross-play (Planned).** Between PC and real PS2s, and later between the Japanese, US and European versions.
- **Fewer desyncs (Planned).** Desync is when players see different things. The game's network messages and their timing are readable now.

## Quality of life

- **Native save files and more save slots (Done).**
- **Skipping or shortening loading screens and cutscenes (Planned).**
- **Subtitles, accessibility options and UI scaling (Early).** The subtitle box is done.

## Later: gameplay and content

These come after the items above.

- **Bug fixes for the original game (Planned).** Many are already marked in the decompiled code, such as the float printer that always prints "0.0". Each fix gets a "Classic" switch that keeps the original behaviour.
- **Play as any character (Early).** Leon: removed from this release, switch OO_LEON (`CMakeLists.txt`). He comes back later.
- **All maps in one game (Planned).** File 1 and File 2 scenarios in one program, because both games build from the same code.
- **New scenarios, rooms and enemy placements (Planned).** The room scripts and enemy tables are understood, and there is a room editor.
- **Mods (Planned).** Rule changes, cheats, difficulty tweaks and new items, as packs you switch on or off.
- **Better partner AI (Planned).** The partners' decisions can be read in the code.
- **The English fan translation, built in (Planned).** Other languages are easier too, now that every piece of text can be traced to its source.
