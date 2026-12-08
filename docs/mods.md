# The community mods

Ports of community mods for Resident Evil Outbreak into these native builds, with their authors' permission (MIT): who made
what is in [CREDITS.md](CREDITS.md). They were written as mods of other programs (Snippy's for PCSX2, RaccoonRecomp's for
Resident Evil Outbreak Recompiled's mod host on the US disc); here each is native code of the program, its switches rows of the
PC settings (the game's OPTIONS).

In a static recompilation writing the game's code in memory does nothing (the code that runs is the compiled one), so every
code patch of a mod is a native override of the game function it patched (`config/fileN.toml`'s `overrides`), which runs the
game's own function as recompiled and does what the patch did while its switch is on. Data writes are made to the game's
memory at the addresses of the Japanese discs.

## The Modern camera (File 1)

`src/modern_camera.cpp` (the driver), `modern_camera_config.cpp` (the Camera tab), `modern_camera_game.cpp` (the game's
memory), `modern_camera_rig.cpp` (the rig, the follow heading, the walls; tested by `tests/modern_camera_rig_test.cpp`).
Adapted from RaccoonRecomp's REO-ModernCam 2.1.1 (its driver.c, game.c, rig.c, collision.c, config.c), itself a recreation
of Snippy's Outbreak ModernCam. ModernCam was written for this very disc; REO-ModernCam moved its addresses to the US disc and
noted Snippy's Japanese ones beside them. Snippy's own address maps (ro_addresses.py for File 1, ro_addresses_f2.py for
File 2) are in his ModernCam 1.2.0 release: read from it without running it.

**Switched** in the PC menus' Camera tab: View, Classic (the game's fixed cameras) or Modern. The tab has the framing
(distance, shoulder, height, field of view, the aim's distance and field of view), following, the look (mouse and stick
sensitivity, invert), aiming (Modern aim, free gun elevation, lock on enemy, aim sensitivity, the crosshair's style, size and
colour) and the room (collision, matching the room's cameras, hidden objects, the character light). The values it doesn't
offer keep ModernCam's File 1 defaults (`modern_camera_config.h`).

**Controls.** The game's own in play: the right mouse button (R1) aims, the left fires, WASD walk her relative to the camera
(the game's stick walking is relative to the camera block, which is this camera). The mouse turns the camera while it drives
(the runtime's `PS2_MOUSE_LOOK`: the pointer captured, its motion the camera's); with a gamepad the right stick does, and the
game then sees the right stick centred (it's the appeals' stick: turning would say lines). Swap shoulder is R3: the middle
mouse button or X (`camera_shoulder` in Controls), taken from the game's pad while the camera drives.

**How it holds the game's camera** (each override runs the game's function unless the camera drives):

| Override | Function (File 1) | What it does while the camera drives | ModernCam's patch it stands for |
|---|---|---|---|
| `mods_frame_end` | exe 0x19ECB0, the frame's end (the vblank wait and flip, called by 0x1B9140 before it stores the frame count 0x3065C4) | the game's, then the camera's frame: computed and written to the camera block | REO's frame mark (US 0x19F6C0) |
| `mods_pad_map` | exe 0x1AFC60, the button mapper (a0 a character's record) | for her record: the mapped record's sticks centred as needed, R3 taken, her walk hold let go and the stick turned where the game would step her back; then the game's | the VBTN hook at 0x1AFD38 (`lw t4,0(a2)`): nothing before it in the mapper changes the record |
| `game_camera_fixed_cut` | GAME.BIN 0x58EC70, the cut dispatcher's handler 1 (called only from 0x58EAEC) | skipped | the call NOP'd at 0x58EAEC |
| `game_camera_rail_cut`, `_spline_cut` | 0x58ED80 (handler 3, from 0x58EB0C) and 0x58F230 (handler 2, from 0x58EAFC) | run, the camera block 0x306320-0x30638F put back after (the camera init 0x345480 they call writes that block; the dispatcher's camera apply rebuilds the projection from it after them) | REO's narrowed freeze (the init call and the block's stores); ModernCam NOPs the calls |
| `game_camera_follow` | 0x5A9080, the follow handler (doors; reached by a callback pointer) | skipped | `jr ra` at its entry |
| `game_gun_elevation` | 0x556800 (a0 a record), whose player branch sets the gun's elevation +0xBC8 by the servo 0x346BB0 and four stores | with free aim, for her record: +0xBC8 put back as the camera set it | the servo calls (0x556968, 0x556980, 0x556998) and stores (0x5569CC, 0x5569D8, 0x5569E4, 0x5569E8) NOP'd |

The dispatcher (0x58E7B0) calls the camera apply 0x345740 every frame after its handlers: the projection from the field of
view 0x306380 and the view from the eye and target, so the camera written at the frame's end shows in the next frame's
picture. The words at the patch sites are Snippy's (ro_code_orig.json, ro_code_orig_f1_freeaim.json) and were checked on the
disc.

**Where it hands back.** It drives only in play: the game's loop task (0x341B80) without the cutscene task (0x341AF0) and the
game overlay not in its opening credits (0x48BF60 = 14) (the PC controls' layout, `BiohazardControls::File1`). In a cutscene
the game's camera is untouched (seen: the bar's zombie entrance plays with its own letterboxed camera; play resumes behind
her). The status screen over play keeps the view.

**Addresses** (File 1, `modern_camera_game.cpp`), Snippy's unless said, each checked:

| What | Address | Checked |
|---|---|---|
| eye, target, near value, far plane, field of view | 0x306338, 0x306344, 0x306374, 0x306378, 0x306380 | the fixed handler's stores (0x58EC94..0x58ED60); in play: eye (8505, 197, 12764), field of view 40 |
| aspect (4/3) | 0x239D48 | 1.3333 in memory |
| camera block written by the init | 0x306320-0x30638F | the init 0x345480's stores |
| the character light | 0x306298, mode 0x3062BC | Snippy's |
| frame count | 0x3065C4 | 0x1B9184 stores it; counts vblanks in play |
| control type, button map | 0x3065BC, 0x2168C0 | the mapper's loads (0x1AFD34, 0x1AFD08); type A's row is square 0x100, cross 0x10, circle 0x20 |
| pad records | 0x306410 (+8 held) | the mapper's 0x306418 + 48 × index; R3 held sets 0x2000 there |
| raw pad frames | 0x258698 → 0x292B80 | Snippy's RAW_PAD 0x292B9C is its +0x1C |
| characters | 0x476DD0, 0x10E0 each | the partners' AI's; the local player's id 0x48BF7D (the mapper's compare at 0x1AFC8C), record 0 offline |
| aim target (+0x24) | | the aim stance's entry 0x61CEBC stores the target finder 0x62D6A0's result there and sets the stance 2 |
| enemies | 0x3FFCA0, 0xD90 each | the partners' AI's |
| cuts | 0x3AEF50 | 10 cuts in the bar, the current 3 |
| objects: count, flags, matrices | 0x470902, 0x470930, 0x470BB0 | the room's draw data 0x470090 (US 0x49EEF0 - 0x2EE60): 96 objects in the bar |
| walls | 0x3938C4 → 0x925730 in the bar | Snippy's WALL_PTRS file1 |
| near-camera hide radii | 0x6D6CF0 | 20, 80, 180, 300 in memory |

**Three optional camera rows** (written for this port after reading a description of how RE4 frames its camera; none of its
code was used):

- **Wall probes** (Room group; on by default). The wall test casts the boom's line three times: the centre and two lines moved
  sideways by half the near plane's width (`NearHalfWidth`: the near value 50 at the field of view and the game's aspect
  0x239D48), and keeps the nearest, so the near plane doesn't poke through a wall's corner or thin edge
  (`ClampEyeToWallsProbed`). A side line whose start is itself behind a wall (she stands against it) is left out, as pulling in
  can't help it and it would crush the boom to its minimum. Seen in J's Bar, turning on the spot by the bar's corner: with it
  off the boom swung out to full length through the corner three steps earlier (eye (8481, 13061) to (8627, 12975) in one
  step); with it on it stayed in until the corner cleared. No flash was visible in the off pictures, so the artefact itself is
  unconfirmed; the row changes only when the boom lengthens past a corner.
- **Look-angle boom** (Framing group; off by default, Light / Normal / Strong). Looking down raises the camera up to 60 units and
  pulls it back 45 at a 50 degree pitch, looking up lowers it 12 at -30, each smoothstepped from level (`LookAngleBoom`), scaled by
  the row and faded out while she aims. Seen in the bar: looking down she takes less of the picture and more floor shows; the
  lowering looking up was first 25 units and put the eye on the floor behind her (worse than without), so it is 12. In tight
  rooms the walls hold the boom short, so only the height shows there.
- **Crisp stops** (Framing group; off by default, Light / Normal / Heavy). The camera's pivot lags her sideways only, in the
  camera's own frame (`LateralLag`, eye and look point together); toward, away and up and down follow at once. Faded out while
  she aims. Note the camera has no positional smoothing otherwise (only its turning), so this adds a soft sideways follow
  rather than replacing one. In the bar's walk-stop-turn capture the difference at Normal is a few units for a few frames
  (look point 8458 against 8452 mid-turn): too small to see in a still. Whether it reads better needs a play session.

**Not ported** (the reasons): the camera's own Aim, Shoot, Reload, Sprint and Special buttons (the game's controls here already
aim with R1, fire, reload with L1 and run); its reload call (the game's L1 reloads); the reveal camera and Watch next
player (the last needs online play); the swap of shoulder written back into the settings (it lasts the session).

**J's Bar's restroom mirrors** (Modern and First person, File 1; `src/restroom_mirrors.cpp`, adapted from both mods' `mirror_*`
and `glow_*` code). The mirrors are grimy glass (object 46) in front of a mirrored copy of the room (objects 14 and 15) built
for the sinks' fixed camera only; from any other eye the glass was black with two posters floating in it. While either camera
drives there the copy is dropped from every cut (the artwork keeper's drop) and, before each object group's objects, the
group is drawn again mirrored about the glass (z = 13025) with the game's own functions, clipped to the panes on the screen;
the light bars' glow cards stop writing depth when seen from their left. The mods used a mark the US build put inside the room's
draw loop; here the loop's call before each group's objects is overridden (GAME 0x680AB0, recognised by its return to SUBMAIN
0x342244). The US addresses matched in this disc's code: the loop SUBMAIN 0x3421D0 (US 0x372284's), its data 0x470090;
set-slot 0x1AE9C0 (US 0x1AF780), render states 0x344960 (US 0x374B20), model draw 0x18BC50 (US 0x18C170), scissor 0x196C20
(US 0x197490, its value kept at 0x2821F8), the model records' pointer 0x23BA2C (the draw's gp - 0x6244, gp 0x241C70), the
materials 0x4BEEF0, the frame's size 0x23BAA0 / 0x23BA9C; the panes are projected with the frame's own projection (scratchpad
0x70003F00), so widescreen is right. Seen with Yoko in first person and in Modern (widescreen on): the tiled wall, the stall
doors, the arch and their notices reflected from several angles, the glass's grime over them; Classic
unchanged (the same pictures as before, no mirror drawn). Characters aren't reflected (the game's own mirror never did).

**Added since:** Recenter (L3, C: the camera swings behind her over 0.3 s, the port's `recenterTimer`) and the Alt view (L3
and R3 at once, V: the Alt rig's distance, height and field of view, each the main one's unless set, in the main rig's place
until pressed again), as REO-ModernCam has them. (Its camera window, the Camera tab over the running game on F8, was taken out 2026-12-08: the
port has no key-opened menus; the Camera tab is in the PC settings.)

**Checked** (File 1, headless, Metal 4x, J's Bar): the view behind Kevin; the mouse turning it; W walking her away from the
camera and S toward it (she turns to the way she walks); the right mouse aiming (stance 2, the gun's elevation following the
mouse's pitch), the crosshair drawn while she aims (the window's picture); swap shoulder (X); the status screen over the view;
the zombies' entrance cutscene with the game's own camera and the camera back behind her after it; the walls pulling the
camera in as it turns; 30 frames a second throughout (60 s with the zombies in).

## First person (File 1)

`src/first_person.cpp`, adapted from REO-FirstPerson 2.6.8 by RaccoonRecomp (MIT): View: First person. The same overrides hold
the game's camera; the mouse (or a gamepad's right stick) turns the view. F7 in play switches it (or Modern) off and on
again, as its On / Off key did (a "port" control: the runtime's ps2_take_control_presses); network play always keeps the
game's own camera. J's Bar's restroom mirrors reflect the room (above, under the Modern camera).
Checked: the bar from Kevin's eyes, the mouse turning the view, walking, aiming along the 45 Auto's sights.

## The cheats (File 1)

`src/cheats.cpp`: the regular and Greatest Hits lists merged (duplicates by effect folded into one row with every author
credited). Code patches are overrides: a round used (GAME.BIN 0x581A00), an item used (0x581B30), the gauge over time
(0x6359D0) and from a bite (0x62E6A0), damage to an enemy (0x60F0C0) and to a character (0x62F130), the death check
(0x62EE10), the single-play check (0x1AF4D0, at the death's call site only, by its return address 0x62E374), the movement
routine (0x62CA30, from the zombie update only: return 0x6644B8), the event timers (0x65A8C0), the collision (0x631CA0),
DEMO.BIN's collection check (0x554EC0) and scenario select readers. Addresses: records and submain's bss are the US disc's
- 0x2EE60 (the timers and files - 0x2EE70), the save block - 0x1DE00 (0x301D60), each checked in code or memory.
Not ported: the master codes (device hooks), item slot codes, Number Of Players (no address found), the codes Raccoon marks
as not working.

## Costume picker (both games)

`src/costumes.cpp`: the character select already offers each character's unlocked costumes (the save's costume bits: bit 0 Type B,
bit 1 Type C, Type A always) with the pad's up and down, drawing the chosen one's name under the figure. The picker lists them in
a box of the game's own solid rectangles and font, and adds the pointer: hovering a row chooses it, a click confirms the
character in it, the wheel steps. It writes the select's own choice byte (title work +0xD, the one up and down write), so the
setup block, and anything sent to a host, are what the game makes of a costume chosen with the pad. The Gameplay tab's
"Costume choice" turns the box on (off by default: the game's own name label and arrows stay as they were). The select's tick is File 1's 0x545AB0 (the decomp's func_00545AB0) and File 2's 0x553C30
(found as the function using the setup block, File 2's 0x308070, and File 1's call pattern); its work area's fields are
`Costumes::Layout` in src/file1.cpp and src/file2.cpp. Costumes are unlocked by the collection's costumes or the cheats' "Unlock costumes".

## File 2

Matched by masking addresses and field offsets in File 1's functions and aligning them with File 2's: frame 0x19F390, mapper
0x1B08B0, handlers 0x595410/0x595520/0x5959C0, follow 0x5AA6C0, gun 0x557B30, ammo 0x586500, item 0x5867A0, gauge 0x63B1F0,
bite 0x633950, enemy damage 0x615A40, character damage 0x634720, death check 0x634350, death path's single-play return 0x6335B8,
movement 0x6318E0 (zombie update return 0x674EB0), timers 0x66BC20, collision 0x637630; fields in src/modern_camera_game.cpp's
File2Fields and src/cheats.cpp's File2. The single-play check is 0x1AFB10 (File 1's 0x1AF4D0's code over the play mode at
0x3137D2; the death path calls it from 0x6335B0). Installed in src/file2.cpp; what's been seen in play is in STATUS.md. The cut
records start at the header's +0x30 (File 1's +0x34): each record's camera read there is a camera (the zoo's cut 2: eye 11635,
190, 14184, looking at 11910, 150, 13324, 55 degrees), and the masks line up with the room's objects (cut 2 leaves out object 6
only); at +0x34 the eye read (190, 14184, 12140) and the fourth mask word was the next field (`Layout::cutRecords`).

## RE4 weapons and items: File 2

src/guest_weapons_file2.cpp's Layout and tools/guest/re4_weapons_kinds.py's FILE2, each matched to File 1's by code: a
function by its body with addresses and offsets masked (exact), by the call a matched function makes at the same place
(call), or as the most similar body between matched neighbours checked side by side (side); a data address or a field by
the aligned instruction that forms it in both (voted over every matched pair: the count is the votes).

- Functions (File 1 → File 2): characters' update 0x6383E0 → 0x63EAF0 (call, side), control step 0x637C60 → 0x63D780 (call,
  side), reload slot 0x556070 → 0x556EE0 (exact), pack slot 0x555F80 → 0x556DF0 (exact), fire 0x5521B0 → 0x551B60 (exact),
  shots' frame 0x552940 → 0x552320 (side), heal 0x581CE0 → 0x586940 (side), sweep 0x5AA9B0 → 0x5ACEF0 (side, 0.94), messages
  0x6ACBC0 → 0x6BC4B0 (exact), 0x6ACE70 → 0x6BC850 (call), 0x6ADE30 → 0x6BD890 (exact), icon setup 0x6A5CB0 → 0x6B54D0 (its
  constants: 0x81 icons of 0x900; it takes the icon file from the word at 0x76A6EC, not a1), icon address 0x6A71B0 →
  0x6B68D0 (call, side), file read 0x1A96E0 → 0x1A9B30, texture unpack 0x1AE810 → 0x1AEE20, texture take 0x1D0250 →
  0x1D3A30 (exact), make attack 0x5A9960 → 0x5ABDA0 (exact), new shot 0x551E30 → 0x5517E0 (call), blast effect 0x680260 →
  0x68DD90 (call), shot sound 0x1B8C60 → 0x1B9DC0 (exact), make object 0x560E80 → 0x564FA0 (call), free object 0x5609F0 →
  0x564B20 (exact), drop item 0x5815C0 → 0x5860C0 (exact), show item 0x561270 → 0x5653E0 (call), damage 0x578300 →
  0x57CE40 (side: the same arguments, the attack float +0xBC4 at +0xBDC), critical roll 0x636990 → 0x63C390 (the reader of
  the parameter rows' +0xC; a different body, an RNG call and a +0xBD3 flag first), enemy damage 0x60F0C0 → 0x615A40
  (docs above), the start-up's heap call returns to 0x19F1A4 (File 1's 0x19EAC4), the hit routine 0x549EA0 → 0x54A040
  (between matched neighbours).
- Data: frame 0x23BA98 → 0x24ACA0 (6), characters 0x476DD0 → 0x47BD30 (238, 0x1100 bytes), classes 0x716980 → 0x75D100
  (19), combinations 0x7177A0 → 0x75DD60 (5) to 0x75E120 (5: 0x1E0 halfwords), icons 0x720AA0 → 0x767110 (41), categories
  0x6FE4E0 → 0x73F2F0 (14), entry ranges 0x6FE508 → 0x73F318 (7), heal amounts 0x6D62B8 → 0x7183E8 (the heal's lui/addiu),
  current room 0x3065AC → 0x3137BC (46), load buffer 0x3065DC → 0x3137FC (157), load room 0x3065D8 → 0x3137F8 (2), models'
  heap size 0x2821AC → 0x29036C (3), enemies 0x3FFCA0 → 0x403DB0 (23; 0xDB0 bytes: the index multiply, 50: its loops),
  attacks 0x6E7C90 → 0x729490 (204 records, self-numbered), base damage 0x700090 → 0x740E90, percentages 0x707390 →
  0x74BF30 (72 kinds), weapon parameters 0x6E5940 → 0x726F90 (36; 0x46 rows), messages pointer gp-0x5CB0 → gp-0x5EC0.
- Character fields: in hand +0xC7C → +0xC8C, pack +0xC84 → +0xC94, weapon number +0xCA8 → +0xCB8, motion +0x54F → +0x54B,
  pressed +0xF78 → +0xF88, held +0xF80 → +0xF90 (each voted in the functions that use them), hit points +0x544/+0x546 →
  +0x540/+0x542 (enemies too); measured in the zoo: aim 0x400, attack 0x20 held as File 1's. Shot, attack and object
  offsets and the enemies' hit spheres are File 1's (voted the same).
- The weapon parameter table (0x46 rows, read by 69 functions; live data right after it) has no room for weapon numbers of
  the RE4 weapons' own, and 11 of File 1's RE4 numbers are File 2's own weapons: an RE4 weapon keeps the number of the
  Outbreak weapon it's made like (`rulesByKind`), its rules found by its kind, its shots by what their thrower held, and
  its base damage, percentages and no critical laid for its hits by DamageCalc and CriticalRoll. File 2 names firearm
  kinds 0xC and 0xF-0x12: its RE4 weapons take 0x16, 0x1A, 0x1B, 0x24 and 0x25 (FILE2.kinds). The OBJS object list's
  head flags are 0 in File 2 (0x80000000 in File 1).
- Seen in the zoo (Wild Things), a patch with the Red9, Blacktail, Mine-Darts and Handgun Ammo: the Red9 (kind 0's class,
  magazine 8) picked up, its RE4 name, description and model on the status screen, 4 more icons read where pit_comn.dat's
  last entry ends; equipped (weapon number 1, the HANDGUN's), fired (8 rounds to 6, the Red9's rules' gate) and reloaded
  (RE4's reload frames, a round of Handgun Rounds). Not yet: the all-items build (a scenario's combinations table overflows
  its 0x1E0 halfwords), the whole-magazine reload and the magazine swap (File 2's 0x5884D0 and 0x588440 take other
  arguments), the models' heap measured, grenades and the Mine Thrower in play, File 2's own weapons as RE4 kinds (none
  listed), the RE4 pack's enemies, effects and sounds (src/re4_file2_absent.cpp), the Studio's Library for File 2.

**Parked: where I stopped (the costume picker).** Parked by the owner's decision on 2026-12-08: the game's own costume choice stays. The row is off by
default and, in File 2, not offered (its work-area fields are not known, so `AddSettings` adds nothing and `Step` runs the game's tick unchanged). Never built
or seen working in File 1 either: the carried-over code compiled once but no picture of the box was taken. For File 2, a run on the select with the save's costume
bytes poked to unlocked showed the select work area at `0x8e8e40` (title work `0x8bfe40`) whose layout is not File 1's: the wheel's nine x positions (floats) are at
`+0x786C`, 0x18 above File 1's `+0x7854`, and the 32-bit costume flags and counts were not found by pattern (no 8 triples of 0 or 1, counts of 1 at `+0x7A14` might be
something else). Next steps: find where File 2's select writes the costume flags (the tick `0x553C30` and its callees), fill `Costumes::Layout` in `src/file2.cpp`,
then take the pictures in both games.

