# 60 fps animation (File 1 measured, File 2 from the decompilation)

HANDOFF_TODO item 8: characters, enemies, objects and the camera move at 60 pictures a second while the game's logic keeps its
own 30 steps a second, so its speed, timers, AI and physics are what they were. The PC menus' Display tab, "60 fps animation",
experimental and off by default. File 1 only so far (`src/sixty_fps.h`, `src/sixty_fps.cpp`, the layout in `src/file1.cpp`).

Addresses are File 1's (SLPM-65428). Everything below was measured on the running game (the scripts are described at the end).

## How the game makes a frame

The main loop's frame is `f_001b9070` (state 1). In order:

1. **The frame's end** (`f_001b9140` calls `f_0019ecb0` once, our `mods_frame_end`):
   - `f_001b91f0`: the 2D appended to the picture being built (text, the HUD's strips, fades);
   - `f_0018d0e0`: waits for the last picture's DMA;
   - `f_001a84a0`: waits for the flip (below);
   - timer 0 reset, the game's frame counter `0x23BA98` counted, `0x281E0C` (vblanks since the frame's end) set to 0;
   - `f_0018cf10`: the picture built is sent: one VIF1 chain from the packet buffer (1,176 tags in the bar; `--log dma`
     shows one VIF1 kick, one 1-tag GIF kick and three scratchpad save/restore pairs a frame);
   - `f_0018d7c0`: the next packet buffer made ready (two of 512 KB, `0x2821B4` the index, `0x2821B8/BC/C0` base, end, cursor);
   - `f_0019fee0`: the next picture's drawing environment (scissor, the clear sprite) put first in it; `0x2821A0 = 0`,
     `0x28219C = -1`;
   - `f_001b91a0`: logic (pads among it).
2. `f_001a8570`, `f_001121b0`, `f_001ae800`/`f_001ae710`.
3. **`f_001b63c0`**: the 16 process slots at `0x2F85D0` (the game overlay's logic: `game_005cd580` and the rest; every
   skeleton walk is here), then, unless `0x3063A0` is set (a load), **the draw phase `f_001aed60`**, then `f_001ba570` (the
   fade's tick).

The draw phase runs the task list (`0x29B0D0`, count `0x23BB30`): in play `submain_00341b80`, which draws the room (95 parts in
the bar), the characters and enemies (`submain_00341eb0`, per kind), the 2D strips (`f_001b17c0`), and **runs the camera
update itself** (`submain_00345740`, twice a frame): the projection (`f_0018f0e0`) and the view from the camera block
(eye `0x306338`, point looked at `0x306344`, field of view `0x306380`). Measured with a call trace (a native backtrace at each
skeleton walk, model draw, kick and camera update for three frames): every skeleton walk comes before the draw phase, every
model draw and camera update inside it.

**The flip.** The vblank handler `f_0019ec00` counts `0x281E0C`; when it's past the interval `0x281E04` and the frame end is
waiting (`0x281E10` = 1) it flips: the display index `0x281E00` toggles, `f_0019f930` sets DISPFB and the drawing FRAME of the
other buffer by a GIF packet (the 1-tag kicks at `0x281C70`/`0x281D10`), and `0x281E04 = 0x281E08`. The start-up sets the
interval to 1 once (`f_001b94e0` → `f_001a02a0(1)`): a picture every second vblank. So a chain sent after a flip draws into
the buffer that flip hid. A frame end called late (`0x281E0C` already past the interval) doesn't wait.

**What the draw reads.** A node's world matrix (`+0`, built by the walk `f_00192c00` from the local one and the parent's):
moving every walked node 500 mm before a draw moved the characters, the partners and the skeletal furniture in that picture;
the camera block's eye and target (the camera update is inside the draw phase); the room objects' matrices (`0x470BB0`).
Writing the view matrix the camera update leaves at `0x3062E0` changed nothing: it's made again in the draw.

**A second draw phase has no lasting effect on the game.** The test: in play, memory saved before the draw phase; the 60 fps
path run (halfway draw, its frame end, this step's draw), memory saved; memory put back to before; the step's draw alone
(the 30 fps path); the two compared. Done in the idle bar and in the bar with the zombies in (one grabbing Kevin): every byte
that differed is the drawing's own:
- the packet buffers (`0x10C11C0`, `0x11411C0`), the DMA chain's lists (`0x281AF0..`, `0x2C1000..`), the packet index;
- the texture manager (`0x1ED000-0x212000`: its upload rings and slots), the skinned vertices' rings (`0xE70000-0xF20000`),
  the scratchpad's save area (`0x24E280..`), the text's;
- vblank stamps and counters that differ because one path ran later (`0x23BA18` the vblank count, `0x292BFC`, ...), the SDK's
  DMA interrupt counter (`0x23D3D8`, `0x23EEC0`, `0x292F74`: one more transfer), the display index.
Nothing in the characters, enemies, camera block, objects or the game overlay's data changed.

## Approaches

**A. A halfway picture drawn by the game's own draw phase (chosen).** At the draw phase of step N: every node walked this step,
every room object and the camera put halfway between step N-1 and N; the draw phase and the 2D run (the halfway picture); N's
values put back; the frame's end up to the next picture's environment (wait for the last transfer, wait for a flip, send,
next packet buffer, environment); then the draw phase again for N. The game's frame end follows as ever, its flip at the time
the game's own would come (the halfway one is held for one vblank: `0x281E04 = 0`, `0x281E08 = 1`).
- Pros: the game draws every picture itself, so skinning, culling, lighting, shadows, the HUD and every effect are as the game
  makes them; one hook (the draw phase), the skeleton walk already hooked, the frame end already wrapped; nothing to know about
  the 27 VU1 programs or the packets.
- Cons: the draw phase's EE work and VU1/GS work twice a step; what isn't a node, an object or the camera (particles, muzzle
  flashes, blood, 2D) is drawn where it is at step N in both pictures: it still moves 30 times a second.

**B. Split the logic: 60 steps a second at half the step.** Rejected: the game's logic is per step everywhere (a player's motion
plays 2 motion frames a step; timers, AI and physics count steps); each would have to be found and halved, with no end to the
list and every miss a speed change.

**C. Halfway pictures from the packets.** Send the step's chain twice, the first time with its matrices halfway to last step's.
Rejected: the chain carries per-mesh MVP headers computed on the EE (24-qword blocks; no node matrix appears in the packet
buffer or is referenced by a REF tag) and skinned vertices made into rings on the EE, so the in-between values would have to be
derived per program from data built differently for each of 27 VU1 programs; matching last step's chain to this one's breaks
whenever culling or the draw order changes.

**D. Extrapolate half a step ahead** (draw step N and a picture predicted from N-1 to N). Rejected: wrong at every change of
direction or motion, and no cheaper than A.

**WoC's "levels at 60 fps" (v0.1.1)** isn't this: WoC's levels run at 60 on the PS2; that release made the renderer fast
enough to keep them there (`Crash-Wrath-of-Cortex-Mac` 34c89d0..ed469ed, runtime render thread and GPU work). Nothing there
to reuse.

## The design (A)

- **What's put halfway:** each node the skeleton walk finished this step (noted by `SixtyFps::SkeletonWalk`, chained after
  RE4's enemies' own hook, so their RE4-posed bones are put halfway too: nothing is needed from `Re4Enemies`), each room
  object's matrix, and the camera's eye, point looked at and field of view. A matrix's axes are put halfway in direction (the
  two lerped, then given the length halfway between theirs, keeping its scale), its place halfway.
- **Not put halfway (drawn as now):** a thing not there last step; one that moved more than 1.5 m in a step (a jump, a door,
  a scene placing it) or turned an axis more than 120°; the camera when the fixed cut changed (`0x3AEF54`), when its eye or
  point moved more than 1.5 m, or its view turned more than 45° (a scene's cut).
- **When:** the setting on, the draw phase's tasks being play's (`0x341B80`) or a scene's (`0x341AF0`) and not the status
  screen's (`0x6B9450`); the title, the menus, the status/pause screens and loads draw one picture a step as before.
- **The game's time is never held back for it:** a step whose logic ran past the vblank the halfway picture belongs to
  (`0x281E0C` not 0 at the draw phase) gets none; the step's flip waits for the same vblank the game's own frame end would (if
  the halfway flip is still waiting when the frame's end comes, the step's waits for its own time all the same).

## Drawing more into the scene from our own code (RE4's effects)

An extra 3D draw (sprites, small models drawn with the game's camera and depth-tested against the scene) goes **inside the draw
phase, after the game's own tasks**: chain it through the draw phase's override that's already there, never a second
override of `0x1AED60`:

```cpp
// file1.cpp: the game's draw phase, then ours, run by SixtyFps for each picture it draws
static void DrawPhaseAndEffects(Ps2Cpu* c) { f_001aed60(c); Effects::Draw(c); }
extern "C" void sixty_draw_phase(Ps2Cpu* c) { SixtyFps::DrawPhase(c, DrawPhaseAndEffects); }
```

There the camera update has run for the picture being drawn (its view at `0x3062E0` and its projection in the scratchpad's
matrix slot 32, `0x70003F00`, made from the camera block: halfway in the halfway picture), and what's appended to the packet
buffer goes out with the picture, before its 2D (the HUD, text and fades are added at the frame's end, over the scene). It runs
once a step with 60 fps off, twice with it on: once with `SixtyFps::DrawingHalfway()` true, once false. The effect's own
logic (spawning, moving, ageing particles) stays in the step's logic, never in the draw, so it runs once a step either way.
For the halfway picture each particle is drawn halfway between where it was last step and where it is now (the effect keeps
both; one new this step is drawn where it is), as the skeletons are; drawing it where it is now in both pictures is the
fallback, and it then moves 30 times a second.

## Verified

- `--fps` in play: 60 pictures in 60 vblanks a second (the bar, load average about 5 from other agents' games); with 60 fps
  off, 30 in 60.
- A GS recording of 22 vblanks of the bar in play (`--control record`, replayed with `--gs-replay`'s hashes): 11 distinct
  pictures with it off, 22 with it on. Pictures of 8 consecutive vblanks: with it off the moving part changes by 16,000-20,500
  pixels every second vblank and not at all between; with it on by 4,500-5,800 every vblank. Before the camera was put
  halfway too, the pictures alternated 2,000 / 15,000 changed pixels: the camera's moves came only with the step's pictures.
- The skeletons: the player's root node logged at each step (`last`, `now`, `drawn` x: 8158.2, 8154.3, 8156.2, and so on for
  every step): the halfway picture draws it halfway.
- The status screen, the pause menu and back to play with it on: drawn as with it off (one picture a step there).
- Play with the zombies in (one grabbing Kevin, the virus gauge rising): drawn, nothing broken; the memory comparison above.
- The halfway arithmetic: `tests/sixty_fps_blend_test.cpp` (ctest `sixty_fps_blend`).

## Cost

Every picture costs what a step's did: the draw phase's EE work, VIF1/VU1's and the GS's all run twice a step. Measured on the
M4 (shared with other agents' games throughout, so read the ratios):

| | 60 fps off | 60 fps on |
|---|---|---|
| `--fps`, the bar in play, load about 5: VU1 thread, ms a second | 265 | 526 |
| render thread | 164-183 | 320 |
| EE | 125-173 | 169 |
| GPU | 392-563 | 550 |
| GS replay of 24 vblanks of play (render thread CPU a vblank, median of passes 2-6) | 4.1 ms | 8.0 ms |
| VU1 replay of 2 s of play (thread CPU, load 47: there 43% of the steps had a halfway picture) | 0.48 s | 0.68 s |

(The `--fps` rows: two runs of the same hour, the one with it off a function-counting build whose EE is slower; its VU1
thread matches docs/PERFORMANCE.md's 9.1 ms a step.) So in the bar the VU1 thread needs about half a core and the render thread a third. A base M1 (about 1.6 times slower, as
docs/PERFORMANCE.md estimates) would need about 85% of a core for VU1: the zoo with zombies (File 2's heaviest, not covered)
would not fit. When the machine can't keep up, a step whose logic runs past the halfway picture's blank simply has none: under
load averages of 12-47 the halfway pictures dropped to some of the steps and the game kept its own pace.

## Known issues

- Particles, muzzle flashes, blood, sprites and the 2D move 30 times a second (drawn at step N in both pictures).
- A thing moved by a scene less than 1.5 m is drawn halfway along the move for one picture.
- The cost doubles the drawing (above); on a loaded machine steps late for the halfway picture get none, so it falls back
  towards 30 pictures a second rather than slower play.
- File 2 not done (its frame functions and addresses differ: the same code shape, `0x1BA360`'s dispatcher).
- The text map (`src/text_map.h`) sees the step's strings twice (both pictures draw them within one frame count).
- Not checked: a scene's own camera cuts by eye (a cut the 45 degree / 1.5 m test misses would blend two views for one
  picture); a window's play by eye (all runs were headless, the pictures read from GS recordings); File 2.

## How it was measured (scripts in the session's scratchpad, not kept in the repo)

- A call graph of the recompiled code (`void f_...` bodies, their `(c);` calls) for callers and callees.
- A private build with temporary overrides printing a native backtrace (names `f_`, `game_`, `submain_`) at the skeleton walk,
  the model draw `f_0018bc50`, the kick, the 2D, the logic and the camera update, for three frames.
- `--log dma` for the frame's transfers; a RAM dump (`--control ram`) walked as a VIF1 chain for what the packets hold.
- Memory compared around a second draw phase (above); `--control record` + `--gs-replay` with `--snapshot-at` for each
  vblank's picture.
- Runs from boot on game-time keys (`--key 24:E,...`: Skip intro movies on, the original partner AI) so two runs are the same
  game: two 30 fps runs gave the same characters' positions, headings and motion frames for 4,156 steps. Between machines'
  loads the intro's timing differs, so 30 against 60 can't be compared step for step that way; the memory comparison is the
  evidence that the halfway picture changes nothing the logic reads.

## File 2 (2026-12-08)

File 2's frame is File 1's code (the decompilation matches both from one C file), so File 2's layout is File 1's translated by the
maps, not measured again: every function by its name in `map/SLPM_656.92.functions.csv` (flFlip 0x19F390, flmwFlip 0x1A8990,
flPS2DmaWait 0x18D4C0, start_dma_send 0x18D2F0, flPS2SystemTmpBuffFlush 0x18DBA0, flPS2DrawPreparation 0x1A05C0, the frame's draw
phase 0x1AF3A0, the frame's tail 0x1BA360, the skeleton walk 0x1930F0), every variable by the shared symbol file's twin of File 1's
(`config/SLPM_656.92/shared.symbol_addrs.txt`: 0x281E0C is 0x28FFCC, and so on), the tasks from the decompilation's in-game
setup (the play task 0x344CB0, the scene task 0x344C10, the status task 0x6C8FA0). The camera block and the object matrices were
already known from the Modern camera's layout. **Not yet seen running**: File 2's 60 fps needs a play session with the
Display tab's row on; until then it is as much as the twin names say.

## Checked against the decompilation (2026-12-08, display2)

The frame's pacing and every address this mode uses, read from the decompilation (`src/shared/main/frame.c`, `display.c`, `sys.c`,
`include/system.h`; File 1's `flPs2State` is 0x281DB0, File 2's 0x28FF70):

| Used here | Decompilation | File 1 | File 2 |
|---|---|---|---|
| `vblanksSinceFrame` | `flPs2State.vcount`, +0x5C: the v-blanks since the last frame was finished (`flPS2VSyncCallback` counts it; `flFlip` zeroes it) | 0x281E0C | 0x28FFCC |
| `flipInterval` (+4: the next one) | `swapWait` +0x54 and `nextSwapWait` +0x58: the blanks to wait before the next flip (the start-up's `sys.c` sets 0, a later call sets `nextSwapWait`; the flip is made when `vcount > swapWait`, so 1 is a picture every second blank) | 0x281E04 / 0x281E08 | 0x28FFC4 / 0x28FFC8 |
| `flipWaiting` | `swapRequest` +0x60: set by `flmwFlip` (File 1) or `tick_sync_counter` (File 2), cleared by the v-blank handler when it flips | 0x281E10 | 0x28FFD0 |
| `waitFlip` | `flmwFlip`: when `vcount <= swapWait` it asks for the flip and waits (`sceGsSyncV`) until it is made; when the frame was late (`vcount` already past) it asks and waits one blank | 0x1A84A0 | 0x1A8990 |
| `waitTransfer`, `kick`, `packetSwap`, `drawEnvironment` | `flPS2DmaWait`, `start_dma_send`, `flPS2SystemTmpBuffFlush`, `flPS2DrawPreparation`, in the order `flFlip` calls them | 0x18D0E0, 0x18CF10, 0x18D7C0, 0x19FEE0 | 0x18D4C0, 0x18D2F0, 0x18DBA0, 0x1A05C0 |
| `waitFlip` and `kick` in a menu | hooked by src/menu_pictures.h, which sends the picture before the wait there; this table's names go through those hooks | | |
| the frame's end that `mods_frame_end` wraps | `flFlip` (`draw_frame`, `flPS2DmaWait`, `flmwFlip`, the timer and counters, `start_dma_send`, ...) | 0x19ECB0 | 0x19F390 |

What this says about the mode:
- The game's pace is the v-blank handler's: a frame that finishes early waits for its blank, one that finishes late is flipped at the next
  blank (a step then takes 3 blanks or more, the game's own slowdown). The halfway picture holds the flip for one blank (`swapWait` 0,
  `nextSwapWait` 1), so the step's picture flips at the blank the game's own would have: nothing the logic reads moves.
- File 2 differs in one place: `flmwFlip` calls `tick_sync_counter`, which does not ask for the flip until `D_0024AC1C` has counted down
  to 0. `flPS2DmaTerminate` sets it to 2 (a load, a scene change) and `sys.c` and `func_001B9140` clear it, so in play it is 0 and the flip
  is asked for at once, as File 1's. During a terminate the flip waits two frames; the 60 fps path is not on then (loads and menus draw one
  picture a step), so nothing to change.
- `flPS2VSyncCallback` also runs `service_adx_vblank` each blank: sound is on the blank, not the picture, so the extra picture does not
  speed it.
