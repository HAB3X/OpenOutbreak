# Interactions: what Outbreak (File 1) and Resident Evil 4 let a character use, and RE4's doors in Outbreak

All Outbreak addresses are File 1's (SLPM-65428). They were measured in the running game through the runtime's `--control`
commands: `ram` dumps, `peek`, `poke`, `pokef` and snapshots. Headless runs went through `tools/bh_autoplay.py` to J's Bar,
in a scratch folder. The RE4 side was read from the decomp in ~/Downloads/re4-master, as reference only, and from the disc.

## Outbreak's own interactions

What triggers an interaction is the room's trigger areas (`rdt-format.md`). Each area is 176 bytes in the room file. When a
room loads, the game copies each one into a runtime list.

- **The runtime list (measured).** 0x23BD90 holds the room's first area. Every RAM dump taken in the bar had it pointing at
  the same 51-area chain. The runtime record is laid out as `script-ops.md` gives it for File 2:
  - the quad at +0 and the heights at +32;
  - the next area at +40 and the previous at +44;
  - the tag byte at +48 and the subtype at +49;
  - the active byte at +60;
  - the fields from +64, four bytes each.

  The bar's room door, its area 26 with fields 3, 0, 2, 0, 1, was found at 0x3B6CD4 with its id 3 at +64 and its field 14 (2)
  at +72. Some tags carry bit 7 in the runtime list (128, 129, 132, 133). Their meaning is not read.
- **Doors to another room (tag 0)** and **exits (tag 1)** change the room (`rdt-format.md`).
- **Room doors (tag 2, subtype 4)** are doors that open inside the room. They come in pairs, one on each side:
  - field 12 is the id, field 14 is 0 or 2, field 15 the facing, field 16 the side;
  - the bar has one, id 3, at x 7950 to 8050 by z 13649;
  - its script turns it off (`Deactivate 2, 3, 1`, script word 215).

  With that word's id changed to 99 the area stayed on. Kevin then stopped at it (z 13600 when walking on), and the action key
  put him in a dark scene at about (0, 0, 0). Its x and z were then 6, -37, then -17, 146, and it stayed there: the game ran on
  and nothing else showed. That door's opening is a sequence of the game's own, not followed further.
- **A room object that moves** (measured):
  - **The matrix table.** The game draws every object of the room model with a matrix from a table at 0x470BB0, 64 bytes an
    object, by object number. This was checked on several objects:
    - object 0 (on bone 2) at 0x470BB0;
    - the bar door's object 12 (bone 14) at 0x470EB0, whose translation is (7950, 0, 13650);
    - an added RE4 crate (object 97), whose translation at 0x470BB0 + 97 × 64 is where the Studio put it.
  - **What turns objects.** The bar door's object is turned by an object animation task (update routine game_005d3f50, made
    by game_00573cd0):
    - the task's byte +6 is the object number (12), taken through game_00551690;
    - it interpolates keys from a table and writes 0x470090 + 2848 + 64 × the number;
    - with the room door's area active, the task held a turn of about 6.3 degrees.
  - **Writing a matrix there turns the object.** 45 and 90 degrees written into object 12's and object 97's matrices turned the
    bar door and the crate on screen. The game writes those matrices again now and then: an RE4 door left open stood closed again
    a second later, so a moved object's matrix has to be written every frame.
- **Ladders (tag 6)** are measured in `rdt-format.md`. Pushable objects, switches, climbing over and crawling through: not read yet.
- **The action key** is bit 5 (0x20) of the player record's new presses, +0xF78 (`src/partner_ai_pad.h`). The player's record
  is at 0x476DD0, with x at +0x38 and z at +0x40.

## RE4's interactive objects (the decomp's EtcModel.cpp, by the class each Et*_init makes)

| class | ids | what it does (the class's own file) |
|---|---|---|
| cEmDoor | 36 | doors: opened by hand (Open2) or kicked (Open), locks, chains, panes; type 2 drop doors are kicked down (emdoor.cpp) |
| cEmWindow | 29 (et00.cpp) | windows and fences the player and enemies jump through (ExeWindowEvent), a break model each (emwindow.cpp) |
| cEmBarred | 11 | barred gates, opened by a lever (cEmSwitch) |
| cEmTorch | 8 | torches and lanterns |
| cEmBox | 7 | breakable boxes and barrels |
| cEmRack | 5 | shelves and wardrobes: shaken when kicked, toppled or broken when shot (emrack.cpp: "pushable shelves / crates that fall over when shot") |
| cEmBarrel | 3 | the explosive barrel, the drum, the gas cylinder |
| cObjLadder | 2 | ladders, with Leon's ladder motions in the room's etc archive (pl00017-25.fcv, et06000-3.fcv) |
| cEmSwitch | 1 | the lever switch, toggled by the action button or a hit |
| cEmBar, cEmItem | 1 each | a wooden bar, an item |

Cranks, the pushable bookshelves of the scenario and the puzzles (tablets, emblems, the lion) are not among the etc models.
They are the stage rooms' own code (src/st*/r*.cpp) and their models. They are not read yet.

**The door opened by hand** (emdoor.cpp, emDoor_R1_Open2):
- it plays the player archive's motion 0x1F on the door, mirrored by the side it is opened from (setOpen2, types 0 to 3);
- the creak plays at frame 15;
- it then rests fully open.

On the PS2 that motion is Leon's pack, pl00.dat, entry 27. The enemy packs' entries are the decomp's numbers less 4
(`tools/guest/re4_catalog.py`), and 0x1F − 4 = 27. Entry 27 is the one FCV of the pack that turns a single part about y alone:
0 up to frame 10, then a Hermite curve to −90 degrees at its last frame, 55. The motion's frames are taken as game frames. RE4's
motion rate against Outbreak's frame rate is not measured.

RE4's door models (et0300, et0d00 and the others) have their origin at the hinge: x runs from 0 to about −1299 mm.

## RE4 doors in Outbreak (built and measured)

- **The catalogue.** `tools/guest/re4_objects.py` marks 29 objects as doors (behaviour `door`). These are the cEmDoor models
  other than the drop doors and the parts a door function also fetches. The swing comes from `door_swing`, read from the disc.
  A door keeps RE4's origin, its hinge, in `room_geometry`.
- **The build.** `tools/bh_studio.py` (`re4_door_areas`) gives each door placed in the Studio a trigger area: a copy of a
  scenario's script zone (tag 12) round the door's leaf, 100 units each side. Its fields:
  - 12: the mark 0x52453444;
  - 13: the object number;
  - 14: the last frame;
  - 15: the frames between samples;
  - 16: the sample count;
  - 17 on: the samples, two 16-bit turns to a field.

  The game takes tag 12 areas only for the script ops 0x157 and 0x167, and only with field 12 at 0 or 1.
- **The runtime.** `src/re4_doors.cpp` runs once a frame after the game's frame, in single play. It walks the area list for
  those marks. When the action key is pressed inside one, it swings the object about its hinge: the closed matrix is turned
  about its own y by the motion's turn, mirrored to swing away from the player. It writes the open pose every frame after that.
- **Measured, J's Bar.** An RE4 iron door (et0d00) placed from the Studio's RE4 tab at (8995, 0, 13190) was built and booted.
  Kevin stood on its −z side and pressed the action key. The log said "object 96 opening, the player on its −z side", and the
  door swung from closed through edge-on to open over the shots. The room behind it showed through, and the door stayed open.
- **Not done:**
  - Kevin plays no motion of his own.
  - The door has no collision, closed or open.
  - It doesn't close again, and partners and enemies don't use it.
  - Its locks and chains do nothing.
  - Only File 1 is supported (no File 2 layout).
