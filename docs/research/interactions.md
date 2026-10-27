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
- **The build.** `tools/bh_studio.py` (`re4_object_areas`) gives each door placed in the Studio a trigger area: a copy of a
  scenario's script zone (tag 12) round the door's leaf, 100 units each side. Its fields:
  - 12: the mark 0x52453444;
  - 13: the object number;
  - 14: the last frame;
  - 15: the frames between samples;
  - 16: the sample count;
  - 17 on: the samples, two 16-bit turns to a field;
  - 41: where its wall triangles start, counted from the end of the room's walls file.

  The game takes tag 12 areas only for the script ops 0x157 and 0x167, and only with field 12 at 0 or 1.
- **The runtime.** `src/re4_objects.cpp` runs once a frame after the game's frame, in single play. It walks the area list for
  the marks and hands a door's area to `src/re4_doors.cpp`. When the action key is pressed inside one, it swings the object about its hinge: the closed matrix is turned
  about its own y by the motion's turn, mirrored to swing away from the player. It writes the open pose every frame after that.
- **Measured, J's Bar.** An RE4 iron door (et0d00) placed from the Studio's RE4 tab at (8995, 0, 13190) was built and booted.
  Kevin stood on its −z side and pressed the action key. The log said "object 96 opening, the player on its −z side", and the
  door swung from closed through edge-on to open over the shots. The room behind it showed through, and the door stayed open.
- **Collision (measured, J's Bar).** Each door gets 12 wall triangles at the end of the room's walls file
  (`bh_room_patch` `collision.walls_after`):
  - the closed leaf, and the leaf open to either side;
  - each as a wall facing both ways (a wall stops people on the side its normal points to);
  - the open ones parked at y −10000 until the door opens.

  The loaded walls file is at the address 0x23BD50 holds (the bar's `w0010100.bin`, 9400 bytes, in every RAM dump). When the
  door opens, `src/re4_doors.cpp` moves the closed leaf's triangles down to the park and the open leaf's (the side it swings to)
  up to the door's foot. Closing does the reverse. Measured with 1.5 to 2 seconds' walks:
  - walking into the closed door stopped Kevin at z 13252, against 13344 with no door;
  - after opening, the same walk through the doorway reached 13406 to 13409;
  - with the door turned 90 degrees in the Studio, walking across the open leaf stopped him at z 13250, where with the door shut
    he reached 13341.
- **Closing again, as RE4 does (emdoor.cpp).** RE4's auto-close check (`emDoorDoorAutoCloseCk`, `NEAR_CK`): an open door
  closes when no character and no live enemy stands within its half width + 150 mm across and 1500 mm in front or behind of
  the closed leaf's middle. Its Close state (`emDoor_R1_Close`) then turns the door 0.3 of the way back each frame for 20
  frames and stands it closed. The runtime does the same for the four characters' and the 50 enemies' records that are in use
  and in the room being played (`src/partner_ai.cpp`'s records). Not checked here: the height (the 500 mm), and RE4's check for
  shelves in the way (`ckObj`).

  Measured: after opening, Kevin moved away. The log said "closing", the door's matrix read closed again (its first row
  1, 0, 0), and the walk into the doorway stopped at z 13252 again.
- **Leon's own motion (done for Kevin).** RE4 plays Leon's motion 0x1E while the door plays 0x1F (emdoor.cpp `plemDoorOpen`).
  On the PS2 that is pl00.dat entry 26. Before it starts, Leon is put at door-local (−638.54, 0, ±440.4) mm, facing the door:
  he is moved a tenth of the way each frame and turned by up to π/16 a frame. The runtime does the same for Kevin, then starts
  the motion through the game's own motion start.

  How Outbreak plays a character's motion:
  - A character's record +3 (0 Kevin, 1 Mark, 2 Cindy) picks a 12-byte-entry table through the pointers at 0x6F4B70 (Kevin's
    at 0x6DE230: action n's entry gives bank 2 and the lower and upper motion ids 100, 101, 103 ...).
  - The record's +498 and +530 hold the lower and upper motion ids being played (100 standing, 103 and 104 walking).
  - game_00578250 sets an action through that table and calls game_0055b6d0 (the record, the record's +0x514 + 4 × bank, the
    motion id, the half). A character's set-action wrapper, game_00678e60, passes f12 = 0 and f13 = 10 × the byte at gp − 23796.
  - +0x514's words point at the loaded banks: Kevin's bank 2 in the bar is at 0x4A8180, a structure of type 1 (byte +2) with 5
    at byte +1. Its u16 at +4004 + 2 × id is the id's index, and the u16s at +4 + 2 × (index + half) are the handles. A motion
    whose index is 0 has no handle, and game_0055b6d0 returns without playing it.
  - A player bank file (romdata's `pl00_tbl.bin`, `pl00_pc_NNN.bin`) keeps five entries per motion id: lower body, upper body,
    face, then the two hands (10, 12, 6, 4 and 4 tracks where all five are there; groups with only the first two are common).
    The id is table × 100 + group, so id 120 is table 1's entries 100 to 104. The bank's indices step by five too (measured in
    the bar: 100 → 1000, 101 → 1005, 107 → 1035).
  - **The bank loader (`f_001d4880`) makes a handle for every entry of the file that isn't −1, whatever the action table
    names.** `pl00_pc_000.bin`'s ids are exactly 100 to 107, 300 to 302 and 370 to 379, the set Kevin has loaded in the bar
    (904 to 906 come from another file). So patching the action table doesn't load anything.

  So the build (tools/guest/re4_player_motion.py) adds Leon's motion as a new id, 120, to all 22 of Kevin's banks (now every character's: see "Every character's RE4 motions"). 120 is −1 in
  every bank and named by none of the 580 entries of Kevin's action table. Its lower and upper body motions go at the end of
  each bank, word aligned as the banks' motions are, and the face and hand entries stay −1. Nothing else in a bank moves.
  The motion is Leon's on Kevin's skeleton, node for node: both rest poses are T-poses with no rest turns (a motion of all
  zero turns stands Kevin in a T-pose), and Leon's pelvis height is scaled to Kevin's hips (114 to 110 cm).

  Measured in the bar (File 1, a door placed at (8250, 0, 13300) unturned): with the patched banks, id 120 has index 1040 and
  handles 1355 and 1356. Pressing the action key beside the door logged "object 96 opening, the player on its −z side, Kevin
  playing the door motion". +498 and +530 read 120 while the door opened, and Kevin was stepped to (8184.9, 13256.2) facing 0
  (the door's middle, 44 cm in front, facing it). In the pictures he reaches into the door as it swings away. Once it was
  open, his own motion (100) was playing again. He then walked through the doorway to z 13334.

  The player is held still while the door opens, as `plemDoorOpen` holds Leon. A character's control step (game_00637c60,
  just after its pad is copied into the record) has its pad taken away first: the pressed and held words (+0xF78, +0xF80) and
  the two sticks (+0xF98, 8 bytes each, centred as 0xC0000000 then 0). The sticks matter: the keyboard's walk keys push the
  left stick (measured with S held: held 0x20001, the left stick 0x8000007F, 0x7F0000). Measured: holding S through the open
  left Kevin at (8184.8, 13256.4) playing 120. Holding it afterwards walked him away.

  **Motion rate (measured).** In a player's record, +484 is the motion's current frame (a float) and +488 its length. Kevin's
  standing motion went from frame 16 to 40 while the game's frame counter (0x23BA98) went up by 12, so Outbreak plays a
  player's motion two of its frames per game frame. The runtime's frame (`Re4Objects::Frame`) runs once per counter step
  (logged every 60 calls, the counter went up 60 between most logs, sometimes 66). RE4 plays its motions one frame per game frame, and RE4's
  rules here count in those frames. So Leon's motions are stretched to twice their frames for Kevin
  (`re4_player_motion.FRAMES_A_GAME_FRAME`), and the runtime counts RE4's frames as game frames. Checked with the jump over:
  12 game frames in, the motion was at frame 24 of 96, and Kevin had gone 55 cm of the 189.6. It reached 94 of 96 as his
  travel ended at z 13449.6.

  A whole-number motion turn is 1/16384 of a turn (bh_motion.TURN). Measured with this door: raw ±4096 on the upper arms
  hung them straight down.
- **Not done:**
  - The door's locks and chains do nothing.
  - Partners and enemies don't open doors themselves (they do keep an open door from closing).
  - Only File 1 is supported (no File 2 layout).

## RE4 windows in Outbreak (built and measured)

How RE4 does it (the decomp, reference only):
- **Which windows.** `emwindow.cpp`'s WindowData has a row per window kind. Rows whose `field` is 1 get a scenario field on
  each side (`cEmWindow::init`: `SceAtCreateFieldAt`, a quad x ±500 by z ±1000 mm round the window, with 1.3962635 either way
  of its facing). Rows with `field` 0 can't be gone through (`SetEnableFence(0, 0)`). The rows with field 1 are 0, 1, 4 and
  10: et0001, et0701, et2901 and et4a01, 1300 or 2800 by 1400 mm with a 200 mm frame.
  - A row's BIN is the window broken. Its unbroken model is a placeholder of one or two degenerate triangles (the glass is drawn
    otherwise), which the catalogue leaves out. So the windows that can be placed are the broken ones.
  - `tools/guest/re4_objects.py` (`windows`) marks those four as behaviour `window`, with their type, size and frame.
- **When the player can go over.** `pl_class.cpp`'s `windowCheck` looks 1000 mm ahead of the player (p1). `ChkWindow` takes
  the window when the field holds p1, and the player and p1 are on either side of the window (`Front_check`, a quarter turn
  of its facing). Its normal points to the player's side.
- **What the action does depends on the glass** (`actionSelect`):
  - An unbroken window offers the jump through (`windowOn`, `ExeWindowEvent`): a head-first dive through the glass,
    pl00537.fcv or pl00538.fcv from the room's etc archive, the glass broken at frame 15 or 16.
  - A broken one (`ChkStatus` bit 0) offers the jump over (`ACT_JUMP_OVER`, `fanceOn`). That is what the windows placed here
    do, as they are the broken models.
- **The jump over.** `fanceOn` sets routine 0xC, sub 5, and `PlFanceFlag`. `pl_R1_Fance` (player.cpp) then:
  - plays Leon's motion 0x55 with its sequence 0x56 (sub bit 4: the narrow climb). That is pl00.dat entries 81 and 82 (the
    pack's entries are the decomp's numbers less 4). The sequence steps the motion one frame at a time (49 steps for its 48
    frames); its events are the sounds;
  - sets a motion base (`cMotBase`) at `PlFancePos`, 400 mm out from the window on his side, facing across it;
  - each frame, moves the base by the motion's travel (the null joint's, kind 1, turned by his facing). He is eased onto the
    base over 10 frames (`cMotBase::move`: 1/n of the way a frame, turned by up to π/n), then moved by the travel himself.
    The travel is 1896 mm forward over 48 frames;
  - from frame 30, a move key ends it (Leon's `pl_type` 0);
  - plays the foot sounds at frames 27.7 and 29.7.

What the port does:
- **Kevin's motion.** Entry 81 is retargeted as the door motion is, as id 122 (`re4_player_motion.JUMP_OVER_MOTION`).
  Id 121 is named by Kevin's action table (read from the bar's memory: it names 100–109, 115, 121 and 150–186 of table 1),
  so it isn't used. Node 1's travel is left out of all of Leon's motions, because RE4 moves Leon by the null joint and the
  runtime does that. Leon (`re4_motion.posed`) and Kevin with the baked motion were drawn side by side for frames 0–48. They
  match: the leg raised and the hand on the sill, then over and down.
- **The build.** `re4_object_areas` gives each window a script zone over RE4's field:
  - 12: the mark 0x52453457;
  - 13: the object number;
  - 14: Kevin's motion;
  - 15: its last frame;
  - 16: the frames between travel samples (5);
  - 17: their count;
  - 18: the base's distance out (400 mm);
  - 19: the easing frames (10);
  - 20: the frame he may move again from (30);
  - 22 on: the travel samples (x and z mm, 16 bits each);
  - 41: where its 4 wall triangles start.

  The wall stands across the window, half of sizeX plus the frame each way, from the floor to the model's top. In RE4 the wall
  under the sill is the room's; here the window stands on its own.
- **The Studio** puts a window's origin 100 cm over the floor that was clicked (`lift`). `ExeWindowEvent` puts Leon 1000 mm
  under a window's origin.
- **The runtime** (`src/re4_windows.cpp`):
  - The action key starts it when `windowCheck`'s conditions hold. The player is held still until frame 30, and the
    window's wall is parked.
  - The base and the easing follow `cMotBase`, and the travel `MotionAddSpeed`.
  - The player plays the motion: Leon's for the men, Ada's for the women (see below).
  - At the motion's end his own motion plays again and the wall comes back. If he moves after frame 30, his motion changes
    and it ends there.
- **Not done:** the dive through unbroken glass (no glass is drawn, so every window is placed broken), the sounds, the jump
  down (`ExeWindowEvent` direction 2), and enemies going through windows (the coordinator's enemy AI).

Measured in J's Bar (File 1, headless, scratch folder; a Window 00, et0001, at (8185, 100, 13300) unturned):
- From its −z side, at (8185, 13240) facing 0: the log said "the player jumping over it from its −z side, Kevin playing the
  jump". He raised a leg onto the sill and went over, then stood. He ended at (8170.3, 13449.6). The rule predicts the base
  at (8185, 13260) plus the travel (−147, 1896) mm, which is (8170.3, 13449.6).
- From its +z side, at (8185, 13360) facing 32768: he went over toward −z and ended at (8199.7, 13150.4), as predicted
  ((8185, 13340) minus the travel turned by π).
- After both, +498 read 100 and walking worked.
- An earlier version used the dive for these broken windows. Its run from the +z side ended at (8122.4, 13001.3), where its
  rules put him at about (8150, 12955): 28 cm across and 46 cm short. The cause wasn't found before that version was taken out
  (RE4 doesn't dive through a broken window). The jump over lands exactly where its rules say, from both sides.

## RE4 racks (shelves, boxes, the armour, statues) pushed in Outbreak (built and measured)

How RE4 does it (the decomp, reference only):
- **Which objects.** `EtcModel.cpp`'s Et*_init functions make a rack (`cEmRack`, enemy id 0x45) of et0400 (type 0, a shelf),
  et0500 (1, a tall shelf), et1500 (2, a box), et3000 (3, the armour) and et6600 (5, a statue). `SetRack` (emrack.cpp) sizes
  each type, and its collision box is the size less 100 mm across and deep (its atari's `m_radius` and `m_radius2`). For
  et0400 that is 600 by 300 mm half width and depth, 1000 mm tall. `catchCheck` takes every type but 4 (the wardrobe, made by
  stage code). `tools/guest/re4_objects.py` (`racks`) marks the five as behaviour `rack`.
- **Taking hold.** `actionSelect` offers `ACT_PUSH` with `ACTCTR_NO_TRG`, which `act_btn.cpp` fires while the action key is
  held, not only when it's pressed. `catchCheck` (pl_push.cpp) moves the player 300 mm toward where he faces and checks he
  touches the rack's box. The side he stands on (0 to 3, its +z, −x, −z, +x) is where his own place lies outside the box.
- **Pushing** (`pl_R1_ObjPush`, player.cpp):
  - He takes hold with motion 0x20 (12 frames), turned toward the pushed side by up to π/12 a frame (`plAdjust`).
  - He pushes with 0x21 (30 frames, played again each time it ends, a sound each time). The rack plays 0x59, turned to the
    push. Both are moved by their motions' null-joint travel: 1050 mm straight ahead each 30 frames. Leon's sways up to 18 mm
    across; the rack's has none.
  - The rack stops when blocked (`scrHitCheck`): a wall across its front or along a side at 100 mm up. It also stops when an
    enemy is caught between it and a wall within its half depth + 800 mm ahead (`emSandCheck`, the enemy 400 mm past its
    front). He then plays 0x31.
  - When the key is let go he lets go with 0x22 (20 frames). Let go before taking hold, he stands at once.
  - `adjustRange` limits a rack only when a stage script sets its range flag (0x10); `SetRack` leaves it off.

What the port does:
- **Kevin's motions:** ids 123–126, for hold, push, release and stuck (pl00.dat entries 28, 29, 30 and 45).
- **The build** (`re4_object_areas`, `_rack_area`) gives each rack a script zone:
  - 12: the mark 0x52453452;
  - 13: the object number;
  - 14: Kevin's first push motion;
  - 15 and 16: the half width and depth (mm);
  - 17: the frames between travel samples (6);
  - 18: the four motions' last frames (a byte each);
  - 19: the reach (300 mm) and the enemy check's 800 mm;
  - 20 on: the four motions' travel samples;
  - 41: its walls.

  The build checks that the rack's motion travels straight ahead as far as Leon's push does, so the runtime moves the rack by
  the push's z. The walls are the box's four sides, facing out, from the foot to its height. They are listed in every cell of
  the walls file's grid (`bh_collision`'s `everywhere`), so they can be moved anywhere.
- **The runtime** (`src/re4_racks.cpp`):
  - Taking hold follows `catchCheck`, with Outbreak's measured body radius in place of Leon's box.
  - The phases follow `pl_R1_ObjPush`, each moving the player by its motion's travel.
  - The rack's matrix and its 8 wall triangles move with it. The triangles' corners and their plane offsets are rewritten.
  - The player is held still throughout; his action key is read as his pad had it before the hold took it away.
- **The walls file's plane offset** is d with n · p + d = 0 (all 143 triangles of the bar's w0010100.bin). `bh_collision.plane`
  had it as n · p = d, so walls made by the Studio had it the wrong way round. That is fixed, and the runtime moves and tests
  with n · p + d = 0.
- **Not done:** the push sounds, and RE4's other rack behaviour (shaking when kicked, falling over when shot, breaking). A
  rack stands where it was made again when the room is loaded again (RE4 keeps it through its etc flags).

Measured in J's Bar (File 1, headless, scratch folder; a Shelf 00, et0400, at (8185, 0, 13300)):
- Walking straight at its −z side (z 13270), Kevin stopped at 13220: Outbreak's body radius of 50 cm, used for `catchCheck`.
- Holding the action key there, the log said "the player taking hold on its side 2, Kevin playing the push". +498 read 124 and
  the shelf went from z 13300 to 13618.7, Kevin behind it, until "blocked at (8185.0, 13618.7)". Its front was then at
  13648.7, and the bar's wall is at 13650.
  - Before the plane fix the same push went through that wall to 13689.9.
  - Let go, he played 125, then his own 100.
- Walking into the moved shelf stopped him at 13538.7, its back side (13588.7) less 50: its walls moved with it.
- Turned 90 degrees in the Studio and pushed from x 8105 (its half depth 30 + 50 from its middle), the shelf went along +x from
  8185 to 8572.9. Walking into it then stopped him at 8492.9, 80 short of its middle.

## Every character's RE4 motions: Leon's for the men, Ada's for the women (built and measured)

Every RE4 action (the door, the jump over, the push, the crank, a Ganado's holds) is played by whoever acts: Kevin, Mark, Jim,
George and David with Leon's motions, Alyssa, Yoko and Cindy with Ada's (`re4_player_motion.CHARACTERS`).

- **Ada's motions.** Ada is `pl02.dat`. Its entries are the decomp's numbers less 3 (Leon's `pl00.dat` less 4: the decomp's 0x1E door is
  Leon's entry 26 and Ada's 27). Ada's first 26 bones are laid out as Leon's, so she is retargeted the same way. Her
  pelvis is 1127 mm over the floor; it is scaled to the characters' 110 cm hips (`re4_player_motion.HIPS`).
  - The door: her own 0x1E (`emdoor.cpp` has no player type's own stand place, so she stands where Leon does).
  - The jump over: Ada (`pl_type` 2) plays 0x53 with sequence 0x54, the wide climb, whatever the window (`player.cpp`'s
    `pl_R1_Fance`). 38 frames, 1725 mm forward. A move key ends it from frame 60, not 30 (`JUMP_OVER["free_from"]`).
  - The push: her own 0x20, 0x21, 0x22, 0x31, and the rack's 0x59 from her pack (`PL_ARC_PTR(pG->pPlayer, 0x59)`). Her
    push is 24 frames and 400 mm; Leon's is 30 and 1050.
  - The crank: Ada has none in RE4 (it is r202's, a Leon room), so the women turn it with Leon's crank motion on their bones.
  - The holds: `em10.cpp`'s `plem10_NeckHang` and `plem10_Backhold` play the same motions from the Ganado's pack (0x297 on)
    for every player type, so the women play the same ones on their bones. Only the Ganado's hold places differ for Ada
    (`EmCatchPLSet`, `pl_type` 2): strangled at (-172.81, 0, 428.66) instead of (-180, 0, 470.18), set again at
    (-280.09, 0, 364.05) for the kick off (`r_no_2` 4), held from behind at x 178.53 instead of 178.63.
- **The characters' skeletons.** All eight costumes (`P0N_00.nbd`) have the same 22-node layout, hips at 110 cm and no rest
  turns; the women's limbs are slightly shorter. Each body's motions are baked once and written into every bank of the
  body's characters (`pl0N_tbl.bin`, `pl0N_pc_NNN.bin`: 176 files), under the same ids in every bank (see "The ids", below).
- **The ids (moved to table 6, 2026-10-27).** These motions first went in as table 1's 120 and 122 to 132. Those were −1 in
  every bank, but that isn't enough:
  - The game picks a character's action table through the pointers at 0x6F4B70 by the record's +3, its slot. In the bar the
    player's is 0x6DE230, and the partners' slots point at 0x6DFD60 and 0x6DDF50.
  - The 12 tables (541 entries, every one naming bank 2) name table 1's 110 to 123, 126, 128 to 136 and 140 to 147, among
    others. A partner left on its own in the bar for four minutes asked for 133 and 134.
  - A motion id that bank 2 doesn't have plays nothing: the id is written, and the length left is the motion before's. Those
    10 to 14 frame "lengths" were stale. So any of our motions at an id a table names would be played by that action instead.
  - Table 6 is named by no table and held by no bank but for 688. So the motions are now 600 the door, 601 the jump over,
    602 to 605 the push, 606 to 610 the holds, 611 the crank and 612 to 615 the chainsaw's (`re4_player_motion`'s
    constants; the runtime's `HeldMotionId` and `ChainsawMotionId`). Where a bank's table 6 is shorter, it is laid out again
    at the bank's end, filled with −1, with its head's count and place moved to it (`_room_for`).
  - Measured in the bar: Kevin's loaded bank 2 has indices 1105 to 1180 for 600 to 615 and Cindy's 1045 to 1120. Both played
    600 on opening the door, as 120 before.
  - The sections above and the measurements below keep the ids of their time.
- **The chainsaw kills** (`plem10_C_SawHit`, `plem10_C_SawCriHit`): the player plays em10's 0x101 struggling with the saw at
  the neck (case 0), 0x102 breaking free (case 2) and 0x103 the overhead critical's decapitation, all from the Ganado's pack
  for every player type. The failed mash's death (case 4) is the player's own pack's 0x4C with its sequence 0x4D (a frame a
  game frame): Leon's (87 frames) and Ada's own (82). Drawn on Cindy's skeleton beside RE4's own pose, the struggle and Ada's
  death match it frame for frame (the hands up at the saw, the collapse to the floor).
- **Which character.** A record's +3 is its slot (0 the player's, whoever it is), not the character. The character is the
  byte at +0xB98 (measured as the player: George 3, Yoko 6, Cindy 7; Kevin's partners Mark 1 and Cindy 7). The runtime
  (`Parts::Character`, `IsWoman`, `HeldMotionId`) reads it there.
- **One area a body.** A window's and a rack's areas hold their travel, which differs by body, so each gets two: "RE4W"
  and "RE4w" (0x52453477), "RE4R" and "RE4r" (0x52453472). The runtime runs the one for the player's body
  (`Parts::ForPlayersBody`). A window's enemy view is the same from either area.
- **The rack's own travel.** Leon's push moves frame by frame with the rack's 0x59, so the rack moves by the push's z. Ada's
  ends where the rack's does (400 mm) but sways on the way: her z reads 403 at frame 12 and 378 at frame 15, while the rack's
  stays at 400. So for a body whose push isn't the rack's, the area also carries the rack's own z samples (field 17's second
  byte their count, after the player's samples, two to a field). To fit before the sound's field 40, Ada's area samples every
  8 frames instead of 6 (field 17's low byte).
- **Measured in the bar** (character chosen with Right on the character select):
  - The window at (8185, 100, 13300). George played 122 (length 96, Leon's 48 frames doubled) and ended at z 13449.6
    (189.6 cm past the 400 mm base). Cindy played 122 (length 76, Ada's 38) and ended at z 13432.5 (172.5 cm). In the
    pictures, Cindy puts one hand on the sill and swings over, as Ada does.
  - The door at (8250, 0, 13300). George and Cindy both played 120, stepped to (8184.9, 13255.9) facing it.
  - The rack (`et0400`, turned a quarter, at (8185, 0, 13300)). Cindy played 124 and 125. The rack went 8185 → 8384.4 in
    40 cm strokes, never moving back, with her 85 cm behind it; Kevin, on Leon's, went 8185 → 8572.9. Walking into it after
    stopped both.
  - The bar's zombies on the Ganado's brain (the pack's `brains.txt`). George and Cindy were each strangled (127) and thrown
    (128) on their own skeletons. Other ids seen in the same runs (Cindy's 131 "of 120 frames", 132 "of 104") were the game's
    own actions asking for ids bank 2 didn't have then, with the length left from the motion before: the reason the ids
    moved to table 6.
- **Not done:** the partners don't use RE4's objects themselves. Yoko starts in the bar's restroom, so she wasn't checked
  with these placements.

## The scripts' flag bank in File 1 (measured)

The Studio's rules set flags with `FlagOp 0, n, 1` and test them with `IfFlagAB` (script-ops.md, File 2). In File 1 that bank is
at 0x48AD90: flag n is bit n & 31 of the word 0x48AD90 + 4 × (n >> 5).
- A room whose rules were `FlagOp 0 200 1` left bit 8 of 0x48ADA8 set; with `FlagOp 0 203 1` it was bit 11.
- The one other word that differed the same way, 0x7246C8, isn't the bank the rules read: with flag 201 poked into 0x48ADA8,
  a rule `IfFlagAB 201` + `FlagOp 0 202 1` set flag 202 (the word went from 0 to 0x600).

## RE4's crank in Outbreak (built and measured)

How RE4 does it (the decomp and r202.dat, reference only):
- **The crank.** r202.cpp's castle-wall crank (`r202_operateCrank`). r208's, r20d's and r225's cranks are turned the same way.
  - Its model is r202.dat's own BIN and TPL (`ROOM_ARC_PTR` 0x2A and 0x2B; a room pack's entries are the decomp's numbers less
    4, as an enemy pack's are: entries 38 and 39 are a BIN and a TPL).
  - Its axle is its origin. The model is a 340 mm arm and a 940 mm shaft, turned about its z by its motion 0x2C, three turns in
    151 frames.
- **Starting it.** It is started from r202's scenario area 2 (`SceAtDataSet_exec(2, ...)`). That is the AEV entry's record 2
  (read here: 0xA0-byte records after a 16-byte head of 'AEV', 0x104 and the count). Its quad runs about 3.2 by 2.2 m round
  the crank at `r202_crankPos` (19974, 11555, −21476). It fires on the action key (`trg_type` 8) with the point 550 mm in front
  of the player inside it (`hit_type` bit 0, sce_at.cpp's front). Its floor is 10596, so the axle stands 959 mm over the floor
  the player stands on.
- **Turning it:**
  - The player is put at (516.5, 0, −500) mm of the crank, facing its turn less π/2. He plays the room's motion 0x21 while the
    crank plays 0x2C. Both are looped through one of eight sequences by speed (0x22–0x29 and 0x2D–0x34). Read from r202.dat,
    each steps frames 0 to 150 evenly, at 1, 1.25 … 2.75 frames a game frame.
  - Each game frame, `accel` counts up to 8, after which `spd` falls by 5. The action key pressed adds `accel` to `spd` (at most
    159) and starts `accel` again. The level is spd / 20 (at most 7).
  - The wall rises (level + 1) × 3 mm a game frame until it has risen its 7539 mm. The cancel key leaves it where it got to.
    Once the wall is all the way up, the area stays off.
  - Sounds play at frames 0, 50 and 100.

What the port does:
- **The catalogue** has it as "Crank" (`r202_crank`, behaviour `crank`): its speeds, its axle height and its trigger quad,
  crank-local. The Studio keeps its origin, and puts it with its axle 95.9 cm over the floor clicked.
- **Kevin's motion:** 0x21 as id 132. The runtime sets Kevin's motion frame itself each game frame (the record's +484 and +516),
  at the speed the level gives, as RE4's sequences step it. Measured: with the action key mashed, the frame went up about 5.5 a
  game frame, which is 2.75 RE4 frames at level 7, doubled for Outbreak's rate.
- **The flag.** What RE4's crank raises is r202's wall. Here a crank sets one of the Studio's rule flags once it has risen its
  7539 mm (the inspector's "Sets flag", 1–32; the game's flag 200 + n − 1). The room's Rules then lock, unlock, show or hide
  things by it.
- **The build** gives it a script zone over RE4's area, turned and moved with the crank. Its fields are listed in
  `tools/bh_studio.py` (`CRANK_MARK`).
- **The runtime** (`src/re4_cranks.cpp`) follows `r202_operateCrank`: the place, the facing, `accel`/`spd`, the levels, the rise
  and the cancel key. It turns the crank's matrix about its z by its motion's turn at the frame reached, and holds the player
  still. The action and cancel keys are read as his pad had them before the hold took them away.
- **The camera (RE4's `CamCtrl.CutCall(3)`, back with `Comeback(0)`).**
  - r202.dat's CAM entry is a room camera file (cam_ctrl.h: "B404", 9 cuts). Its cut 3 is type 6, with two keys at frames 0 and
    330. Relative to the crank, the eye goes from (2042.8, 1595.0, 5049.4) to (1949.8, 2258.5, 4600.3) mm and the point looked
    at from (−42.9, 634.5, −5019.4) to (−36.2, 446.2, −4987.1), with a field of view of 50.
  - The build puts these in a second area of the crank (`CRANK_CAMERA_MARK`).
  - While the crank turns, the runtime holds Outbreak's camera there, turned and moved with the crank, in straight lines
    between the keys by game frame. It uses `ModernCamera::Hold` and `Release`, a native way into the camera that Outbreak
    Studio's mailbox already took.
  - Measured in J's Bar: with the crank turned 180 degrees, the cut showed a high, wide view of Kevin at the crank. With it
    unturned, the eye fell 5 m behind the crank, beyond the bar's back wall, and showed the wall's back.
  - So the eye is brought in along its line to the point looked at, 15 cm inside the first wall from its own side
    (`Parts::WallCrossing`, the room's walls file). With that, the unturned crank's cut looked down past Kevin's shoulder to
    the bar's counter, from inside the room. Pulling it in to the first wall from the point looked at instead put the eye
    nearly on that point (the counter's walls stand between), and the game drew nothing.
  - The Studio's inspector gives a crank "Camera: RE4's / The room's". The room's leaves the camera alone (no camera area is
    built).
- **Not done:** RE4's camera interpolation between keys of other types (this cut has two keys, taken in straight lines).

Measured in J's Bar (File 1, headless, scratch folder; a crank at (8185, 95.9, 13450) unturned, Sets flag 1, and a rule
`IfFlagAB 200` → `FlagOp 0 205 1`):
- Kevin at (8200, 13280) facing 0 pressed the action key. The log said "the player turning it (0 of 7539 mm), Kevin playing the
  crank". He was put at (8236.7, 13400) facing 49152, +498 read 132, and the crank's matrix turned.
- Pressed about every 4 game frames, it was turned all the way within about 13 seconds. The log said "turned all the way, flag
  200 set". The flag word read 0x2100: flag 200, and 205 from the rule. +498 read 100 again.
- Pressed only every 15 game frames, `spd` fell back to 0 between presses, so it stayed at level 0, as RE4's rule has it.

## RE4's lever switch in Outbreak (built and measured)

RE4's lever (`et0e00.bin`, `cEmSwitch`: `emswitch.cpp`, made by `EtcModel.cpp`'s `Et0e_init`):
- The model is a wall plate with a handle. Its origin is the plate's middle and its back is at z 0. The handle is bone 1's
  vertices (52 of the 70 triangles); bone 1 sits at bone 0's place, so the handle turns about the origin.
- It starts open (`SetEmSwitch`: Status 1, the handle up, turn 0).
- At rest (`emSwitch_R1_Set`), `emSwitchOperationActEvtCk` offers the action key when all of these hold:
  - the player is within 1500 mm across (`Ck_dis`);
  - his feet + 1000 mm are within 1000 mm of the lever's height;
  - he faces the lever within π/4 (`Muku`, the signed turn from his facing to the direction of the lever);
  - he is in front of it, within π/2 of its facing.
- The button's callback only calls `setClose` or `setOpen` (`act_btn.cpp` runs it). Leon plays no motion and isn't held.
- `emSwitch_R1_Close` plays the lever's sound (`SndCall(6, 0x23)`: block 6 of the room's bank) and turns part 1's x by
  0.17453292 (10°) a frame up to 1.3613569 (78°), then Status 2. `emSwitch_R1_Open` turns it back the same way to 0.
- With `setAutoOpen` (Mode 3) it swings back open as soon as it is down.
- Which way the handle goes: `math_sub.cpp`'s `RotMatrix` about x maps y to (0, cos, sin). So a positive turn tips the handle's
  top toward the lever's +z, the side the player must stand on.
- Where RE4 puts it: the rooms' ETS records (0x40 bytes on the PS2: ang at +0, pos at +0x10, id at +0x20, the lever 0x0E, scale
  at +0x30) place 18 levers. 13 have an AEV area floor within 1.5 m. 11 of those stand 1314 to 2026 mm over it; r204's and one of
  r31c's stand 4 m or more over the nearest area, which isn't their floor. The 11's median, 1653 mm (r30d's four), is where the
  Studio lifts a lever's origin.

What the port does:
- **The build.** The lever is two room objects. Its own object is the base (everything off the handle). The handle is one more
  object after all of the room's new objects, so the Studio's object numbers don't move (`_lever_handles`); it gets the
  lever's scenery change. One script zone, as far out each way as the reach:
  - 12: the mark 0x5245344C ("RE4L");
  - 13: the base's object number;
  - 14: the handle's object number;
  - 15: the game's flag set while it's down (Studio flag n is game flag 200 + n − 1; 0 none);
  - 16: the mode (0 RE4's toggle, 3 springs back);
  - 17 and 18: the turn down and the step a frame (floats);
  - 19 and 20: the reach and the height test (mm);
  - 21 and 22: the facing and front ranges (floats);
  - 40: the sound (a sound word).
- **The inspector** gives a lever "Sets flag" (1 to 32) and "Comes back": stays down (RE4's toggle) or springs back (`setAutoOpen`).
- **The runtime** (`src/re4_levers.cpp`) runs `emSwitch_R1_Set`, `Open` and `Close` as above. It turns the handle object's
  matrix about its own x (the y row becomes y cos + z sin, the z row −y sin + z cos) and writes it every frame once it has
  moved. The flag is set when the lever reaches the bottom. It is cleared when the lever is back up, unless it springs back:
  then one pull is enough and the flag stays set.
- **Measured in the bar** (a lever at (8185, 165, 13300) unturned, flag 5; Kevin at (8185, 13420) facing it):
  - Before: the handle's y row was (0, 1, 0) and game flag 204 was clear.
  - After the action key: the log said "pulled down" then "down, flag 204 set", the handle's y row read (0, 0.208, 0.978)
    (78° toward +z), and flag 204 was set.
  - After the action key again: "pushed up", then "up", the row was (0, 1, 0) and the flag clear.
  - In the pictures (snaps 3 s apart: a snap asked for while the one before is still being written comes back with the old
    picture), the handle's grip stands over the plate when up, is pulled out and down toward Kevin when down, and is back up
    after the second press.
- **Not done:** the lever has no collision (RE4's atari box isn't read here). Shooting it doesn't toggle it (`emSwitchDmCk`).
  RE4's "open only" mode (Mode 1) and its links to gates (`setBarred`) and to other levers (`setConnectSwitch`) aren't there;
  a room's Rules do that work with the flag.

## r212's floor switches in Outbreak: a stage puzzle (built and measured)

RE4's r212 (`st2/r212.cpp`) has four floor plates. All four pressed at once open the room's shutter:
- **What presses a plate** (`r212_SetSwitchInfo`): a plate is pressed while the player, Ashley or one of the room's two
  armour statues is in its scenario area (areas 2 to 5). The statues are ETS id 0x30, `ETC_YOROI`, pushed as racks.
  "In the area" is `SceAtCheckHitModel`, filled by `areaHitCheck_xz4`: the model's place inside the quad, from 100 mm under
  the area's floor to its height over it.
- **What it does:**
  - a plate pressed sinks 60 mm at once, with the room's sound 8 (`RoomSeCall`: `SndCall` block 6 of r212.snd);
  - let go, it rises again with sound 9;
  - a statue on a plate sinks and rises 60 mm with it.
- **The puzzle** (`r212_Puzzle`): all four pressed in the same frame (`hitNow & 0xF`) sets the room's flag for good (`RsfSet`),
  and the shutter opens.
- **The plates** are the scenery works 0xD, 0xF, 0x10 and 0x11 of r212's SMD. The decomp's table names 0x12 for the fourth,
  but on the PS2 disc 0x12 is the room's floor (bin 2, 741 triangles), and the plate over area 4 is 0x11 (bin 12).
- **Size and height:** each plate is 1.84 m square and 64 mm thick. Its top stands 10 mm over the area's floor (work y −22,
  model −32 to 32), so 56.4 mm of it is under the floor. Area 2 is 1570 by 1600 mm round its plate, 1000 mm high.

What the port does:
- **The catalogue** has "Floor switch" (`r212_s009`, work 0xD; `re4_objects.FLOOR_SWITCH`, `floor_switch_item`). Its
  behaviour holds the area's quad relative to the plate, the height, how far the plate stands under the floor, the sink and
  the sounds.
- **The Studio** stands it on the floor, 64 mm proud. r212's plate sits in a pit Outbreak's rooms don't have, so the plate
  gets its own raised floor instead (see "The plate's step" below). The inspector gives it "Sets flag": every floor switch of
  the room with the same flag is one puzzle.
- **The build** gives each plate r212's area for it, moved and turned with the plate:
  - 12: the mark 0x52453450 ("RE4P");
  - 13: the plate's object number;
  - 14: the game's flag;
  - 15: the sink (mm);
  - 16: the height (mm);
  - 17: the area's floor (a float);
  - 39 and 40: the sounds.
- **The runtime** (`src/re4_floor_switches.cpp`) follows `r212_SetSwitchInfo` each frame:
  - What presses a plate: any character (the player and the partners, in place of Ashley) or any RE4 rack of the room
    (`Racks::EachRack`), within RE4's area test.
  - It sinks and rises the plate, sinks and raises the racks on it (`Racks::Sink`) and plays the sounds.
  - It sets the flag once every plate of the room with that flag is pressed. The flag isn't cleared when they are let go.
  - It logs who pressed a plate.
- **Measured in the bar** (plates at (8185, 12900) and (8560, 13300) with flag 3, game flag 202; the shelf `et0400` at
  (8185, 13300) turned a quarter):
  - Kevin pushed the shelf to x 8572.9, onto the second plate. The log said "object 98 pressed (rack 96)". The plate went
    from y −5.6 to −11.6 and the shelf from 0 to −6.
  - Kevin put on the first plate: "object 97 pressed (the character in slot 0)", and flag 202 was set.
  - Kevin taken off it: the plate rose back to −5.6, and the flag stayed set.
  - In another run Cindy (slot 2) walked over the second plate and pressed it. A longer push took the shelf past it (x 8679.9):
    pressed as it crossed, then let go, the shelf back at 0, and the flag stayed clear with only one plate down.
- **The plate's step (the engine's ground, changed).** People stand on the plate as on r212's plate over its pit:
  - File 1's ground file (g0NNMM00.bin) gives the height people stand at as its triangles' y. The bar's floor behind the
    counter is at y 20, and Kevin stands at 20 there. That is not the negation measured in File 2 (rdt-format.md "Ground").
  - The game loads it with its lists' offsets made into addresses. 0x3938E0 holds the address of its +40 (the cell table),
    and 0x3938E4 that of its first triangle (`Layout::ground`). The file ends with its last triangle.
  - Outbreak lets nobody step up onto higher ground. Kevin walking at a 6.4 cm step with no ramp stopped at its edge
    (x 8407.9). The bar's own raised floor is reached by ramps 50 cm long for its 20 cm.
  - So the build (`_floor_switch_step`) cuts the ground away under the plate and 16 cm round it (`bh_collision.without_quad`:
    any convex quad, the floor boxes' cut now one case of it). It lays 18 triangles at the end of the ground file: the
    plate's top at its height, a ramp of the bar's slope (20/50) down from each side, and a piece at each corner. Fields 37
    and 38 say how many and where they start, counted from the file's end (`ground_cuts` and `ground_after` in the room's
    collision edits).
  - The runtime (`Parts::MoveGroundTop`) lowers the step's top corners with the plate and raises them again, the ramps' feet
    staying on the floor, and lays each triangle's plane again.
  - Measured in the bar (a plate at (8500, 0, 13300); Kevin walking from (8150, 13300) along +x): z 13300 all the way, he was
    at y 0 at x 8364.0, 4.1 at 8402.4 (on the ramp), then 0.4 at 8440.7 with the plate pressed: the plate at −6, the step's
    top 6.4 − 6. He walked off its far side at y 0 and the plate rose to 0. In the pictures from one camera, the plate
    stands as a slab with its front edge showing before he reaches it, and is flush with the floor under his feet.
- **Not done:**
  - r212's shutter (`cR212Door`): the room's Rules open a door by the flag instead.
  - Enemies don't press plates (RE4's don't either).

## RE4's sounds in Outbreak (built and measured)

**RE4's banks (PS2), read from the files.** BIO4DAT.AFS holds 358 .snd banks: core.snd, pl00.snd (Leon's), the rooms' rNNN.snd,
the enemies' emNN.snd, the weapons' and more. `tools/guest/re4_sound.py` reads them. Pieces are named after the GameCube
decomp's sound code (snd.cpp's `SndCall`, snd_drv.h):
- **The head:** eight words 0x20BEB6CA, then 0x20-byte records ended by 0xFFFFFFFF. Each record is: kind, size, what (0xFFF4
  the SIT table, 0xFFF2 the HD, 0xFFF3 the samples), where, and the block (`SndCall`'s first number). r202.snd holds blocks 5
  and 6, pl00.snd block 1, core.snd block 0.
- **The SIT table:** 28-byte records, one per sound number. Each holds the note (HD program << 8 | key), the voices, the
  priority, the pan and the volume (the GameCube's 24-byte `SND_SIT`, with four more bytes).
- **The HD:** Sony's layout without SCEI's tags. 'Head' gives the HD's and BD's sizes and where the chunks are.
  - 'Prog': each program is 8 bytes, then 14-byte tones (key range, volume, pan, sample).
  - 'Smpl': 12 bytes each (ADSR, root key, volume, pan, VAG).
  - 'Vagi': 16 bytes each (where, size, 0, rate).
- **The BD:** PS-ADPCM.
- **Checked:** r202's crank sounds, pl00's window and door sounds and r100's foot sounds decode to plausible effects: transients
  and decays, peaks under full scale, 0.2–2.3 s at 4000–11025 Hz.

**How Outbreak plays its own** (src/tsnd.cpp): Capcom's IOP driver drives 14 ports of HD/BD/TQ through the runtime's
modhsyn and SPU2. The sound memory is nearly full, and modhsyn only takes SCEI-tagged HDs. So RE4's sounds don't go through it.

**What the port does:**
- **The runtime** (ps2-native-runtime's `ps2/sound.h`) has `SoundAddMixer`: host-side voices mixed into the SPU2's 48 kHz output
  under the sound lock.
- **`src/re4_sound.{h,cpp}`** (`Re4Sound::Play(bank, number, place, volume)`, `Stop`, `Playing`, `Listener`) plays a bank's
  sound as RE4's driver picks it: the SIT entry's note, the program's tone for the key, the tone's sample, its VAG at its rate
  shifted from its root key, and the SIT's, tone's and sample's volumes. With a place and a SIT pan below 0, the pan comes from
  where the sound is against the listener (the player).
- **The banks** come from the player's RE4 disc. The Studio's build writes the ones its objects use into the RE4 pack's
  sound/ folder (`$BH_RE4_PACK`, src/re4_pack.h), and the runtime reads them from there. Nothing of RE4 goes into the patch.
- **The objects' sounds** are words in their areas (`re4_sound.sound_word`: the bank's code, the number, the frame):
  - the door's creak: pl00.snd block 1, 0x41 or 0x42 by its type, at frame 15 (`emDoor_R1_Open2`);
  - the jump over's feet: its room's block 5, 0xE at frame 28 and 0xD at 30 (`pl_R1_Fance`);
  - the push: its room's block 6, 0x55 each time it starts (`pl_R1_ObjPush`);
  - the crank: r202.snd block 6, 0x35 and 7 at the motion's frames 0, 50 and 100, and 8 once it's all the way round
    (`r202_operateCrank`).
- **RE4's driver's rules on top:**
  - **Random pitch:** `Snd_get_rnd_pitch` picks cents within the SIT's pitch_l..pitch_h (+10 and +12; in 1/16 steps of a range
    over 16), added to the key's cents (`iss_ax_set_pitch`). The jump over's feet in r100.snd have −200..100.
  - **The sample's ADSR envelope:** the Smpl entry's two words, run as Sony's SPU runs them at 48 kHz (attack, decay to the
    sustain level, sustain, and a release when `Stop` keys it off).
  - **The distance curves:** a room bank's sounds are heard by that room's sound table, its pack's STB entry (snd.h's
    `SND_INFO`), written as rNNN.stb beside rNNN.snd. A placed sound with a SIT curve (+9) of 0 or more is turned down by the
    curve's stereo volume curve (`offset_tbl`'s combination, `offset_vol`'s points, their distances times the table's
    scale, straight lines between them, the value of 128), at its distance from the listener (`sndVolCalc`). r202's table
    has 5 curves, e.g. 127 out to 2 m and down to 5 at 50 m.
  - None of the doors', windows', racks' or crank's sounds uses a curve: theirs are −1, or played with no place, as RE4
    plays the crank's. So the curves serve the enemies' sounds.
  - Re-measured after the envelopes went in: the creak still matched the dump (0.544, the best elsewhere 0.091).
- **Not done:**
  - the pitch and filter curves;
  - reverb;
  - the foot sounds' floor sets (`footSeCheck` adds the floor's set number; the first set is played).

**Measured (J's Bar, headless with `--audio-dump`, an iron door et0d00, type 1):** Kevin opened the door, and the dump was
cross-correlated with pl00.snd's 0x41 decoded and resampled to 48 kHz. It matched at 62.6 s with a normalised correlation of
0.56, under the bar's music; the best match anywhere else was 0.09.

## Enemies at RE4's doors and windows (built and measured)

How RE4 does it (the decomp, reference only):
- **`em10DoorOpenCk` (em10.cpp).** Every 15 frames (`HoseiCnt % 15 == 9`), a Ganado looks for a door it can take on:
  - within 2500 mm;
  - its facing within a quarter turn of the door's either way;
  - itself on the side the door faces into, within 800 mm of the door's plane and within the door's `Width` of its middle;
  - within 500 mm of its height.

  For a door that can be opened (`ckOpen` 0), the Ganado bashes it first (`DoorAtk`, 0x3D, `em10SetDamageDoor`) when the
  player is within 5 m. Otherwise it opens it from where it stands (`cEmDoor::setOpen`).
- **`cEmDoor::setOpen` and `emDoor_R1_Open`.** The door's sound plays: block 1's 0x19 for types 0 and 6, 0x1C for 1, 2, 4, 5
  and 7, and the room's block 6 0x2C for type 3. Then it swings a quarter turn away from the opener, by up to π/6 a frame from
  its front or π/7 from its back, until within π/1024. It shakes for 2 frames by π/128 to π/64 either way, then stands open.
- **Windows:** `em10WindowCk`, `WindowAtk` (0x3F) and `ClimbOver` (0x3C) are the Ganado's own routines. The object's side is
  `ChkWindow` with the enemy's fence flag.

What the port does:
- **For the RE4 enemies' code** (src/re4_objects.h):
  - `Doors::RoomDoors` gives the room's RE4 doors: hinge, facing, width, and state (0 can open, 1 open), as `ckOpen` has them.
  - `Doors::KickOpen(object, x, z)` is `setOpen` from (x, z): the kicked-open swing above, with its sound (`DOOR_KICKED`, the
    door area's field 39), then auto-close as any open door.
  - `Windows::RoomWindows` gives each window's place, facing, half width, passable (always: the windows placed are broken),
    and a place on each side, `PlFancePos`'s 400 mm out.
  - `Doors::Shock(object, x, z)` is `setShock` from (x, z): `DOOR_SHOCKED`'s sound (field 38: block 1's 0x18 for types 0 and 6,
    0x1B for 1, 2, 4, 5 and 7, the room's block 6 0x2B for type 3) and `emDoor_R1_Shock`'s 7 frames rattled about its closed
    facing. A rattled door still counts as closed (ckOpen 0) and can be kicked open.
  - `Windows::EnemyThrough(object)`, called every frame of an enemy's climb, parks the window's wall as the player's crossing
    does (RE4 lets an enemy by the window's own collision); it stands again a frame after the last call.
  - The Ganado's own side, its motions and routines, is the RE4 enemies' code (packs/re4/re4_ganado.h: `DoorAhead`,
    `DoorInBlow`, `DoorStillBefore`, `WindowAhead`, tested in packs/re4/tests/re4_ganado_test.cpp).
- **Outbreak's zombies** (`Re4Objects::ZombieFrame`): their frame routine (game 0x664290), chained after src/re4_enemies.cpp's,
  runs the zombie's own frame and then `em10DoorOpenCk`'s test. A closed RE4 door in front of a zombie is opened away from it.
  - Outbreak's zombies have no door bash, so they take the `setOpen` branch.
  - Their check comes round every 15 frames, offset by their slot.
  - The test is the Ganado's (`re4::DoorAhead`, the height within 500 mm checked; checked again in the bar on 2026-10-27:
    zombie 44 at (8230, 13314) facing +x before the door above, "object 96 kicked open from (8230, 13314)").
  - A zombie doesn't go through a window: Outbreak's zombies don't climb through openings. The window's wall stops it, as a
    closed door's walls and a pushed rack's do.

**The Ganado (built and measured, 2026-10-27).** The checks come round on HoseiCnt (`cEm10::move`: counted up each frame the
collision held it to less than half its move, down otherwise; the door's at 9 of every 15, the window's at 10), so it acts where
the walls stop it. The door's half width is RE4's `Width`, 650 mm for every door, its `base_mat` at the leaf's middle. In J's Bar
(scratch Studio build: the em10 villager on the Ganado's brain, a Door 00 et0300 hinged at (8300, 13250) facing +x, a Window 00
et0001 at (8650, 100, 13314) facing +x; the Ganado put at (7950, 13314), Kevin 2 m east to be found, then moved):
- Kevin at 8450 (2 m past the door): "routine 1 0x10 -> 1 0x3d", "object 96 rattled" three times (the sequence 0x7A's 0x20
  keys, frames 58, 89 and 100), "object 96 kicked open" (its 0x21 key, frame 127), "0x3d -> 1 0x10"; it walked through and
  grabbed him (0x33, 0x34).
- Kevin at 8900 (6.6 m off when it reached the door): "object 96 kicked open" with no 0x3d; then "0x10 -> 1 0x3c" at the window,
  x 8559 to 8794 over the climb (its plane 8650), "0x3c -> 1 0x10", and the grab.
- With the window's sill 100 cm over a Studio floor box of height 100 (x 7800 to 8650): "0x10 -> 1 0x43", landing at y 0
  ("sound 8/0x5"), "0x43 -> 1 0x10", the grab.
- Original game on, the same placing: no "re4" line in the log at all.
- The walls pointer: 0x23BD50 held w0010100.bin's address in the dumps without RE4 enemies, but with the Studio's Ganado loaded
  it held another file (its first word 0xFFFF0400), so `MoveWalls` found no walls file and moved nothing: a kicked door's
  closed walls stood. A RAM dump found the walls file at 0x9251C0, its +40 and first triangle at 0x3938C0 and +4, beside the
  ground's pair at 0x3938E0, each after its file's cell sizes, counts and corner: the Layout now reads 0x3938C0.

Measured in J's Bar (File 1, headless, an iron door et0d00 at (8250, 0, 13300)):
- The bar's zombies (enemy records 43 to 49, kind 1) stand still at the start. Zombie 44 was poked to (8185, 13360) facing
  32768: 60 cm in front of the door on its +z side, facing it.
- The log said "object 96 kicked open from (8185, 13355)", and the door's matrix read a quarter turn (its first row 0, 0, 1).

