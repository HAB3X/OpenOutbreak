# The game's camera, from the decomp (2026-12-08)

What the Modern camera (`src/modern_camera*.cpp`) relies on, each fact read in the decomp (`~/Developer/outbreak-decomp/repos/Outbreak-decomp`,
the map `~/Developer/outbreak-decomp/map/SLPM_654.28.functions.csv` for File 1 and `SLPM_656.92` for File 2) and, where it says so, seen in the
running game. File 1 addresses first, File 2's after a slash.

## The camera block

`include/camera.h`, `Camera`: the block at 0x306320 / 0x313530, 0x70 bytes. The game hands it to the renderer with `flSetRenderState(0x18, ...)`.

| Field | Offset | Address (File 1 / File 2) | Used by us as |
|---|---|---|---|
| pos | 0x18 | 0x306338 / 0x313548 | the eye |
| target | 0x24 | 0x306344 / 0x313554 | the point looked at |
| unk54 | 0x54 | 0x306374 / 0x313584 | **the look distance**, not the near plane: `RoomCam_SetFixed` puts the target at pos + 0,0,-unk54 turned by the camera's angles and then overwrites it with the room camera's own target. Writing it does nothing to the picture. (The old code called this "near" and set it; it had no effect.) |
| far | 0x58 | 0x306378 / 0x313588 | the far plane, 50000 after the init |
| near | 0x5C | 0x30637C / 0x31358C | the near plane, 1.0 after the init |
| fov | 0x60 | 0x306380 / 0x313590 | the vertical field of view in degrees |

`func_00345480` (0x345480) is the camera's init: it sets every field (pos 0,0,500; fov 27; far 50000; near 1; up 0,1,0). `RoomCam_SetFixed`
and `RoomCam_SetRail` call it first, so every frame a fixed camera is chosen the near and far planes are reset.
`func_00345740` (0x345740, "hands the camera to the renderer") builds the projection from far, near, fov and the 4/3 aspect at
0x239D48 / 0x2491FC, then the view matrix (`build_view_matrix`: from pos, target, up and roll) into 0x3062E0. It is called from the in-game
draw task `func_00341B80` every frame and at the end of `RoomCam_Choose`, `MsgCam_UpdateKeys` and `MsgCam_UpdateCut`.

## Who writes the block in play

* `RoomCam_Choose` (0x58E7B0 / File 2 0x594F00), once a frame in the update: picks the room camera (`RoomCams`, the decomp's `D_003AEF50`, cams of
  0x198 bytes from +0x34, File 2 +0x30), and, when the choice changes, sets the room's lights, the parts of the room shown (`D_00470090.partFlags`
  from the camera's 128-bit mask at +0x154) and the switches; then runs the handler of the camera's type: type 1 `RoomCam_SetFixed` (0x58EC70 /
  0x595410), type 8 `RoomCam_SetPath` (0x58F230 / 0x5959C0), others `RoomCam_SetRail` (0x58ED80 / 0x595520). It ends with `func_00345740`.
* `func_005A9080` (0x5A9080 / 0x5AA6C0), the task that frames a character using an item (kind 1, behind and above) or going through a door
  (kind 2), writes pos, target, fov and roll every frame while `D_003AEF50.mode` is 1 or 2.
* The message cameras `MsgCam_UpdateKeys` / `MsgCam_UpdateCut` (cutscenes and scripted scenes): not touched by us.

So the Modern camera overrides the three handlers and the follow task: each runs the game's own function and then, while the view
drives, the camera it wants is written back over the block (and the whole block put back for first person).

## What reads the block

* `Player_SetStickButtons` (0x6307E0 / 0x636040) turns the walking stick into direction buttons: its angle is `angle(eye -> target)
  (func_00346C50 on 0x306338, 0x306344) + stick angle`, compared with the character's heading (`unk92`). So the walking is relative to the
  camera block, whichever camera writes it.
* After a cut change (`RoomCams.unk4`, 0x3AEF54 / 0x3B31D4) it keeps the old stick direction (`unkFAA` = ctrl + 0x32) so a new fixed angle does not
  turn the character round mid-walk. Our camera does not cut, so the step is run with `unk4` read as 0 and `unkFAA` cleared.

## The player and the pad

`include/object.h` `DrawObjFull` (a player is 0x10E0 bytes, File 2's 0x1100), File 1 offsets (File 2's from `OBJ_FIELDS_B98` on are +0x18, see
the header's comment): kind 0x03 (character id), act[0] 0x08 (the stance: 1 weapon down, 2 aiming, 3 hit aiming), act[1] 0x09, aim
target 0x24, position 0x38, heading 0x92 (0x10000 to a turn), `unk54F` the action, gun elevation 0xBC8 (s16, +-0x2000 = +-45 degrees; File 2
0xBE0), head bone matrix 0xBF0, item in hand 0xC7C, controls `Ctrl` at 0xF78 (File 2 0xF88: 0x30 bytes: pressed, released, cur, prev[3],
repeat, timer, then the walking stick rmag, rangle, rx, ry at +0x20 and the other stick lmag, langle, lx, ly at +0x28), `isNpc` 0xFF0 (File 2
0xBB4).

`copy_mapped_input_to_actor` (0x1AFC60 / 0x1B08B0) copies the pad's record (0x306410 + 0x30 * pad: `cur` +8, sticks at +0x20 and +0x28) into the
character's `Ctrl`. In the game the stick the character walks with is the `r*` one (+0x20); the stick the camera looks with is `l*` (+0x28),
which the game uses for ad-lib lines. Seen in play: W held gives rmag 125, rangle 0, ry -125 (up is negative y); the L3 key sets bit 0x1000
of `cur`, R3 bit 0x2000.

`update_local_actor_resource_pose_pitch_candidate` (0x556800 / 0x557B30; `src/file1.cpp` overrides it) sets the gun's elevation (0xBC8) from the
stick's up and down, eased toward +-0x1FFF (or set to +-0x2000), and for a partner aims at its target's bone.

## The game's own wall test

`shorten_segment_endpoint_across_grid_lists_and_global_list_copy_contact_type_candidate` (0x5494C0 / 0x549660, `collision.c`): `(from, to, hit,
normal, mask, 0, &kind)` returns 1 and the nearest hit point of the segment against the room's collision triangles (`CollTri`, 0x38 bytes:
info = kind in the low byte and flags above, three vertices, the plane). The mask picks kinds (the low half's bits) and flags (the high half);
`0x20FFFF` is what the game itself uses to find the wall in front of a character (`a_more30.c`). The camera casts its boom with this call (through
`ps2_call`), so it stops at what the game's own characters stop at: doors that are shut count, floors and ceilings with the wall flag do.

## The room's parts

`Room` (`include/room.h`, 0x470090 / 0x475...): parts count at +0x872 (0x470902), part flags +0x8A0 (0x470930: 1 shown, 0x80 hidden by an event),
part matrices +0xB20 (0x470BB0). `RoomCam_Choose` clears bit 1 of every part and sets it for the parts in the chosen camera's mask, only when
the choice changes.

## Seen in the running game

* Both games, camera block: in J's Bar the block read eye (8461, 197, 12764) with the old camera, near 1.0 at 0x30637C and the look distance
  500 (0x43FA0000) at 0x306374, far 50000, field of view 60 (0x42700000): the decomp's `Camera` as written above.
* The pad record's `cur` (+8): the L3 key sets 0x1000, R3 0x2000, W (up) 0x10000; the walking stick (+0x20) gave magnitude 125 and angle 0 for
  W, `ry` -125.
* `options.online` (0x32 of the options at 0x306590 / 0x3137D2 in File 2) is the play-mode byte the camera reads to keep the game's own camera
  in network play (`Options.online`, include/options.h).
* The camera written over the handlers' writes: behind her in both games, the walking relative to it, and the cut handlers still choosing
  the room's camera (the nearest cut is forced; the part flags follow).
* The gun elevation (0xBC8 / 0xBE0) read back as 0xF444 (-3004, -16.5 degrees) after 16.5 degrees of looking down while aiming: the game's own
  servo did not overwrite it.
* The zombies' cutscene in File 1: the game's camera while the cutscene task runs, ours again behind her afterwards.
