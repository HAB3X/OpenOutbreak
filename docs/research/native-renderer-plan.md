# Native renderer: the plan, piece by piece (2026-12-24)

**The short version.** Today the game still talks to an emulated PlayStation 2 graphics chip (the GS), and the port draws that
chip's commands on Metal or OpenGL at up to 8 times the PS2's resolution. A native renderer skips the chip: the game's own drawing
functions hand meshes, matrices and textures straight to the graphics card. We do not switch over in one go. We replace one kind of
drawing at a time, keep the old way beside it, and compare pictures of the two before the new way becomes the default (the owner's
decision of October 2026: hybrid first, then native, piece by piece, checked against the hybrid picture).

The first piece is done on this branch: sharp shadows (section 6). It also showed that the hybrid already draws shadows at the full
output resolution, which changes what "native" has to win for each piece: see the verdict column in section 2.

Terms used here:

- **GS**: the PS2's graphics chip. It takes triangles and sprites already placed on a 640x448 screen and fills pixels.
- **VU1**: the PS2's vertex processor. Small programs on it turn a model's points into screen points and send them to the GS.
- **Hybrid**: what runs now. The game's code, VU1 and the GS's rules are kept; only the pixel filling is done by the graphics card
  (`ps2-native-runtime/hw/hw/hwgs.cpp`), into render targets larger than the PS2's.
- **Native**: a drawing function of the game replaced by our own code that draws with the graphics card directly.
- **Draw path**: one kind of drawing with its own code in the game (models, shadows, effects, 2D, movies, rooms).
- **Target**: a picture on the graphics card that is drawn into (the frame, the depth buffer, the shadow buffer).

Sources: the private decomp's drawing code (`src/engine/drawing/`, `models_and_animation/`, `pictures_and_textures/`, `movies/`,
`text/`), `docs/research/renderer.md` (formats, the 27 VU1 programs, the three layers a renderer can hook at), the runtime's
`DESIGN.md` and `hw/README.md`, and the shadow pass test added with this note.

## 1. What must stay true at every step

1. **One frame, two renderers.** A frame mixes hybrid and native paths for months. So the native side draws into the *same* targets
   as the hybrid (same colour picture, same depth buffer, same scale), in the *same order* the game asked for.
2. **Order comes from the game's own packet stream.** The game queues its drawing as packets and sends them later. A native draw
   must take its place in that queue, not happen when the function is called. The runtime already has the hook for this: a
   register number the PS2 never uses (`HOST_3D`, 0x7F in `hw/gs/gs.h`) that our code can write into the stream. A native draw is a
   marker in the stream plus a job the render thread runs when the marker arrives.
3. **Depth must agree.** The hybrid keeps the GS's depth value (a whole number up to 2^32, stored as value / 2^32). A native path
   that writes depth must write the same numbers, or shadows, effects and the 2D drawn after it by the hybrid will cut through it
   wrongly. Each native path's projection is therefore checked against the game's own (`flPS2VIEWPROJ`, `flvecrRotTransPers`).
4. **Every piece has a switch and a fallback.** While a piece is being built it sits behind a test switch. When it ships it is a
   Display row or part of one, off under Classic (PS2) through the Original gate (`src/original.h`). A draw the native code does not
   understand (an unknown VU1 program, an unknown material flag) goes down the hybrid path and is logged once: nothing vanishes
   silently.
5. **Both graphics interfaces, both games.** Metal (Mac) and OpenGL (Windows, Linux) share `HwGs` and the `GpuDevice` interface. A
   native piece is written against `GpuDevice`, or it is Mac-only and says so. File 1 and File 2 differ in places (the shadow pass
   has two forms); each piece is checked on each game with only that game's disc.
6. **Hook functions, not addresses.** The port can swap in functions translated from the decomp (441 functions in File 1 and 689
   in File 2 at the last count, `docs/OPENOUTBREAK_STATE.md`). Native pieces replace those functions by name, so the same piece
   serves the US and EU versions when they join.

## 2. The draw paths

"Reaches the GS as" says how the path arrives today. "Verdict" says what a native version would gain over the hybrid, as far as is
known. Function names are the decomp's.

| # | Path | The game's code | Reaches the GS as | What a native version needs | Verdict |
|---|---|---|---|---|---|
| 1 | Drop shadows | `Shadow_DrawQueued`, `open_shadow_packet`, `draw_drop_shadow`, `func_00347D60` (volumes), `func_00348880` (overlay), in `engine/drawing/ingame.c` | Plain GS registers written by the CPU, no VU1. Volumes go into a 16-bit buffer of their own, then that buffer is drawn over the frame | Nothing more for sharpness (done, section 6). A later native version: volumes into a stencil buffer, which would allow soft edges and shadows that do not stack wrongly | Hybrid was already full resolution; alignment fixed. Low gain left |
| 2 | 2D: HUD, menus, text, fades, letterbox, brightness | `engine/drawing/sprite2d.c`, `fade.c`, `logo.c`, `engine/text/font.c` | Sprites built by the CPU in 640x448 screen units | Each call drawn as a rectangle in output pixels, with its texture filtered; the screen position known from the call (HUD or menu, which edge) instead of guessed | High gain: crisp text at any size, and the widescreen guesses in `hw/gs/gswide.cpp` (what is HUD, what is a full-screen picture) can go |
| 3 | Movies | `engine/movies/movie.c`, `movie_f2.c`, `engine/pictures_and_textures/ipu.c` | Decoded frames uploaded into GS memory, then one full-screen sprite | The decoded frame handed over as a texture and drawn as a layer. Room "movies" (moving textures inside rooms) are a second user of the same buffer and need their own look | Medium gain; it is the base for item 6 (modern video) |
| 4 | Models: players, partners, enemies, held items, room objects | `Model_DrawParts`, `Actor_DrawByKind`, `draw_object_model`, `RoomItem_Draw` (`ingame.c`); `flPS2ConvClayData` (`models_and_animation/mesh_packets.c`) builds the packets | VIF packets to VU1 programs (27 are used, `renderer.md` section 3.3), which light, skin and project, then GS triangles | The mesh, the bone matrices, the materials and the lights taken at `Model_DrawParts`; skinning and lighting in a shader that matches each VU1 program used; textures by identity, not by GS memory address | Highest gain and highest cost: true widescreen and 60 fps from real matrices, per-pixel lighting later. The hybrid stays as the fallback per VU1 program |
| 5 | Rooms (the 3D scenery) | `draw_room_parts`, `apply_part_render_state` (`ingame.c`) | Same packet builder and VU1 programs as models, lit per group of parts | As path 4 with the room's light groups and fog; static, so the meshes can be built once per room | Comes nearly free after path 4 |
| 6 | Effects: muzzle flashes, blood, fire, glow, light and shadow pictures, blob shadows | `Effect_Draw` (`effect_draw.c`), `Effect_DrawQueuedPicture`, `Character_DrawBlobShadow`, `draw_sorted_part`, the callback pool in `pool.c` | Model parts and sprites, sorted back to front by the game's callback pool, many with blending | The game's sort order kept exactly; each blend mode mapped; texture scroll and environment-map matrices (`set_env_map_texture_matrix`) | Medium gain, high risk of small visible differences. Last of the 3D paths |
| 7 | Frame set-up and reads | `Gs_SetupDisplay`, `Gs_ShowFrame`, `FullFade_ClearAndDraw`; `IntGsStoreImageHandler` (the game reading the picture back) | Register writes; one read-back path | Who uses the read-back must be found before the GS can be removed (`renderer.md`, gap 7). Until then the GS stays for this | Not a visible gain; it decides when GS emulation can be dropped at all |

Not yet known, and to be found before the path concerned starts: which VU1 program each material uses (path 4); whether File 2's
in-game state 2 (which runs the shadow overlay with no shadows queued) is a screen effect that needs its own handling (path 1);
what consumes the read-back (path 7).

## 3. Order of work

| Step | Piece | Why here | Size | Gate to pass before it is on by default |
|---|---|---|---|---|
| 0 | The comparison rig (section 4): two-way drawing of one frame, the picture tool, a scene list | Every later gate depends on it | Small | The rig reports zero difference for hybrid against hybrid on every scene |
| 1 | Shadows, sharp | Smallest path, no VU1, asked for by the owner | Done | Section 6's run checks |
| 2 | 2D and text | CPU-built, simple, big visible win, and it removes guesswork from widescreen | Medium | Every menu and HUD picture of both games matches the hybrid's when averaged down to the PS2's size; text is the same glyphs in the same places |
| 3 | Movies | Small, isolated, needed for the video item | Small | Frame-for-frame the same pictures as the hybrid; sound stays in step |
| 4 | The marker and the shared depth (rules 2 and 3), proven with one model drawn natively behind a test switch | The hard design question, answered on the smallest possible case before any volume of work | Medium | One character drawn natively is cut correctly by hybrid scenery, shadows and effects in the rig |
| 5 | Models, one VU1 program at a time, most-used first | The main win | Large | Per program: the rig's difference stays under the agreed limit on the scene list; unknown programs still fall back |
| 6 | Rooms | Reuses step 5 | Medium | As step 5, on a tour of every room |
| 7 | Effects | Needs steps 5 and 6 as its backdrop | Large | As step 5, on recorded fights |
| 8 | Remove GS emulation for the paths that no longer use it | Only when nothing reads the GS for them | Medium | A whole playthrough test passes with the GS path switched off for those paths |

Steps 2 and 3 do not depend on step 4, so they can run beside it.

## 4. How pictures are compared automatically

Three tools, from the cheapest to the most complete. Each later piece uses all three.

**a. A path's own test, with no game.** `ps2_shadow_pass_test` (the runtime's `runtime/tests/shadow/main.cpp`, in `ctest` as
`shadow_pass`) sends the shadow pass exactly as the game does, to the software GS and to the Metal renderer, and compares the
pictures. The software GS is the referee: it follows the PS2's rules pixel for pixel. Every path gets such a test before its code
is changed. It runs in a fifth of a second and needs no disc.

**b. Recordings of the GS's side.** `--gs-record` saves what the game sent the GS for a stretch of play; `--gs-replay` draws it
again with no game. Four recordings exist (`work/bar.gsrec`, `wild.gsrec`, `zbar.gsrec`, `train.gsrec`).
`ps2-native-runtime/tools/compare_replays.py` compares two replays by hash and pixel. This catches any change to the hybrid
itself. It cannot test a native path, because a native draw never reaches the GS.

**c. Pictures from real runs.** `tools/playtest.py` plays a scenario with no window and saves pictures (`shots/`) and a contact
sheet (`sheet.png`, all pictures on one page for a person to look over). New with this note: `tools/picture_diff.py` compares two
such folders picture by picture, says what percentage of pixels differ and where, leaves out parts named with `--ignore` (a
clock), accepts a 4x picture against a 1x one by averaging, and writes side-by-side pictures of each failure. Its exit status
makes it usable as a gate.

One problem with c: two runs of the game do not show the same frames (it skips frames differently each run), so a moving scene
differs for reasons that have nothing to do with drawing. Two answers, both part of step 0:

1. **Still scenes.** Compare tour runs (`playtest.py --kind tour`, the player standing in each room) and paused frames, where the
   picture does not change from frame to frame.
2. **Two-way drawing.** For the path under work, draw the same frame twice from the same game state, once each way, into two
   targets, and compare them inside the program. This removes the run-to-run difference completely and is the gate that counts
   for steps 4 to 7.

What "the same" means is set per piece and written down before the work starts: for a piece that should not change the picture
(movies), under 0.5% of pixels more than 8 levels apart; for a piece that sharpens it (text), the same limit after averaging down
to the PS2's size, plus a person's look at the contact sheet.

## 5. Risks

| Risk | What it would look like | What we do |
|---|---|---|
| Depth disagrees between native and hybrid draws | Characters cut through walls, shadows on the wrong side | Step 4 exists to settle this on one model before anything else is built |
| Draw order changes | Glass, fire and smoke over or under the wrong things | Native draws ride the game's own queue (rule 2); effects go last |
| A VU1 program or material we have not matched | Wrong lighting, missing parts | Per-program fallback to the hybrid, logged; the set is closed (27 programs) |
| OpenGL falls behind Metal | Windows and Linux players lose features | Rule 5; a Mac-only piece is labelled and stays optional |
| The hybrid's remaining quirks are mistaken for native bugs, or the other way round | Time lost chasing differences | The software GS is the referee in the no-game tests; the hybrid's known quirks are listed (section 6 found two) |
| Texture packs stop working | Replaced textures revert on native paths | Native paths look textures up through the same hash the packs use (`hw/hw/replace.cpp`) |
| 60 fps and the native path fight | Judder or doubled models | 60 fps (`src/sixty_fps.h`) puts the bones and the camera halfway and runs the game's own draw phase again, so a native model drawn from that phase gets the halfway pose with no extra work; to be proven at step 4 |
| Speed drops while both renderers run | Lower frame rate during the months of mixing | Measure with `--gs-replay` timing and the performance counter at each gate; a piece that is slower does not become the default |
| The work has no end | Months without a visible result | Steps 2 and 3 give visible results early; each step has its own gate and can ship alone |

## 6. The first piece: sharp shadows

**What the game does.** Once a frame it clears a 16-bit buffer to grey, draws each character's shadow volumes into it (front faces
add, back faces subtract, only where they are in front of the scene), cleans it up with two grey rectangles, and draws the buffer
over the frame as a texture that darkens it.

**What the test found.** On Metal the hybrid already drew all of this at the output resolution: at 4x the shadow's edge is drawn
at 4x, and no part of the pass falls back to the PS2-resolution software path. Two flaws remained, both in the last step. The
game's overlay is half a texel wider than the rectangle it is drawn on. On a PS2 that makes no difference. At 4x it puts the
shadow up to two pixels off where its volumes were drawn, and it lets the buffer's untouched edge texels show as a dark line two
pixels wide along the top and left of the picture (and the right, when the picture is 512 wide).

**What was built.** A Display row, "Shadow quality: Original / Sharp". Sharp makes the overlay an exact copy, sample for sample
(`HardwareSetSharpShadows` in `hw/hw/hwgs.cpp`): both flaws go, and every sample point matches the software GS. Original leaves
the drawing exactly as it was. The row starts at Original and reads as Original under Classic (PS2). It works on Metal and OpenGL
(the change is in the code they share) and does nothing at 1x.

**Checked without a game:** `shadow_pass` (both buffer layouts the game uses, 1x and 4x, Original and Sharp) and `shadow_quality`
(the row and the Original gate) in `ctest`.

**What a run must still show** (pictures to take, both games, Metal at 4x unless said):

1. A character standing on a flat floor near the right or bottom of the screen, Original then Sharp, same paused frame. Sharp:
   the shadow's edge meets the feet and sits up to two pixels further right and down than Original. Nothing else in the picture
   changes: `picture_diff.py original.png sharp.png --allow 0.5` passes, and its difference picture marks only shadow edges and
   the screen's top and left edge.
2. The top-left corner of the same two pictures, enlarged. Original: is the thin dark line there, or do the game's black borders
   cover it? Sharp: no line either way.
3. Two characters whose shadows overlap, and one character on stairs: Sharp shows no gaps, no doubled darkness, no shadow drawn
   over the character casting it.
4. 16:9 and 21:9: the shadow stays under the character at the screen's edges.
5. File 2 in a room with no character shadows on screen (its state 2 runs the overlay anyway): the picture is the same in
   Original and Sharp.
6. A movie, the pause menu, the map and the inventory with Sharp on: unchanged from Original (same `picture_diff.py` check).
7. A scenario started with Classic (PS2) On while the row says Sharp: the log does not say "sharp shadows on" during play, and it
   comes back after the scenario.
8. OpenGL (`--gs hardware`; Metal is `--gs metal`) at 4x: checks 1 and 2 again. The no-game test covers Metal only, because
   starting the OpenGL renderer opens a hidden window.
9. Frame time with Sharp on against Original in a room with four characters: no measurable change expected (same draws).
