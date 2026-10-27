# Known bugs

Found something else? [Report it](https://github.com/HAB3X/Biohazard-Outbreak-Mac/issues/new/choose).

**Online**
1. Starting a scenario from an online room isn't confirmed yet.
2. The mouse in the online lobby may not work everywhere.

**Mods**
3. Character models bigger than the costume they replace are skipped.
4. Some HD texture packs show pale patches on trees in File 2's zoo.
5. Fixed (2026-10-27): the pale strip in the road of File 2's zoo's first street in First person and Modern. It was an authored gap: object 7 of the room's model (r040.afs/r0400300.nbd), a box under the road whose inner faces darken the street, has no +z end, and from head height the bare road showed through it (the game's fixed cameras look into the box from above). The emulation and the game's VU1 clipping were checked and draw it as the PS2 would. The port's data fixes (tools/bh_data_fixes.py, laid with the English patch) add the missing end.

**Other**
6. The first time, macOS blocks the app: System Settings › Privacy & Security › Open Anyway.
7. File 1's 60 fps animation (experimental): blood, sparks, muzzle flashes and the HUD still move at 30 fps, and a slow Mac
   shows fewer in-between pictures.
