# Known bugs

Found something else? [Report it](https://github.com/HAB3X/Biohazard-Outbreak-Mac/issues/new/choose).

**Online**
1. Starting a scenario from an online room isn't confirmed yet.
2. The mouse in the online lobby may not work everywhere.

**Mods**
3. Character models bigger than the costume they replace are skipped.
4. Some HD texture packs show pale patches on trees in File 2's zoo.
5. File 2, first person and Modern: a pale strip in the road of the zoo's first street. It's a gap in the street's grime overlay (room object 6, drawn over the road without writing depth): the clean road shows through it, and it follows the camera. The game's own VU1 code pins vertices of the overlay's big triangles near the camera to a fixed screen range, which bends them and leaves the gap; the software renderer shows it too. The game itself leaves object 6 out of the street's own fixed camera (cut 2), whose view would show it. Not fixed: it needs those triangles clipped (the overlay's render-state byte +0x8A is its blend, not a clipping switch: tried).

**Other**
6. The first time, macOS blocks the app: System Settings › Privacy & Security › Open Anyway.
7. File 1's 60 fps animation (experimental): blood, sparks, muzzle flashes and the HUD still move at 30 fps, and a slow Mac
   shows fewer in-between pictures.
