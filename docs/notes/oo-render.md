# Native renderer plan and sharp shadows (24 December 2026)

Branch `oo-render`, cut from `openoutbreak-one`. Everything here is built and unit-tested. No game was run, headless or in a
window, and no recording was replayed through a game program: section 3 lists what a run still has to show.

## 1. What is on this branch

- **The plan**: `docs/research/native-renderer-plan.md`. How a native renderer replaces GS emulation one draw path at a time
  (shadows, 2D and text, movies, models, rooms, effects), what each needs, the order, the gates, the risks, and how pictures are
  compared automatically.
- **Shadow quality row** (item 2), Display tab, under Quality after Texture upscale: **Original / Sharp**. It starts at Original.
  It is added with `ModSettings::Add`, so the Original gate holds it at Original and takes it off the page under Classic (PS2).
  - `src/shadow_quality.cpp`, `.h`: the row, and once a frame `ps2_set_sharp_shadows` with the choice as it counts now.
  - `ps2-native-runtime/runtime/src/display.cpp`: `ps2_set_sharp_shadows` passes a change to the render thread and logs it
    ("graphics: sharp shadows on").
  - `ps2-native-runtime/hw/hw/hwgs.cpp`: `HardwareSetSharpShadows`. In the code Metal and OpenGL share.
  - `ps2-native-runtime/runtime/src/ui/menus.cpp`: Outbreak's Display page lists the game's "Quality" rows.
- **A test of the shadow pass with no game**: `ps2-native-runtime/runtime/tests/shadow/main.cpp` (`ctest`: `shadow_pass`, Mac
  only, skipped where there is no Metal renderer). It writes the pass's GS registers exactly as the decomp's `open_shadow_packet`,
  `func_00347D60` and `func_00348880` do, for both buffer layouts (512 wide with a 32-bit frame, 640 wide with a 16-bit frame),
  and draws them with the software GS and with Metal at 1x and 4x. Given a folder, it saves the pictures there.
- **The row's test**: `tests/shadow_quality_test.cpp` (`shadow_quality`).
- **The picture tool**: `tools/picture_diff.py` with `tests/test_picture_diff.py` (`picture_diff_tool`). Two folders or two files
  of pictures compared; a percentage and a place for each difference; `--region`, `--ignore`, `--out` for side-by-side pictures.

## 2. What the shadow test found (read this before the owner is told "shadows are now full resolution")

The brief assumed the shadow buffer was drawn at the PS2's resolution. On Metal it was not: before any change, at 4x, the test
counted 596 blocks of 4x4 pixels cut by the shadow's edge (an edge drawn at 4x), and no draw of the pass was left to the software
GS. The buffer and the overlay already ran at the output resolution.

What was wrong is smaller. The game's overlay sprite is half a pixel narrower and shorter than the texture it shows. On a PS2
every pixel still reads its own texel. At 4x, measured on the test scene:

| | Original (as before) | Sharp |
|---|---|---|
| Sample points that differ from the software GS | 93 of 229,376 at 512 wide; 91 of 286,720 at 640 wide | 0 |
| Pixels that are neither floor nor shadow, at 4x | 11,236 at 512 wide; 8,684 at 640 wide | 0 |
| Where those pixels are | A dark line two pixels wide along the top and left of the picture, and the right at 512 wide | None |
| Shadow edge | At 4x, up to two pixels left and up of where its volumes were drawn | At 4x, where its volumes were drawn |

So Sharp is a real but modest change: exact placement and no edge line. It is not the jump from blocky to smooth the item's name
suggests, because the hybrid was never blocky here. Whether the dark line shows in play is not known: the game draws black borders
at the screen's edges that may cover it.

Not measured: OpenGL (starting its renderer opens a hidden window, so the test does not), and anything in a real scene.

**The rule Sharp applies** (generic, in the renderer, no game addresses): an unfiltered sprite that draws one target over a
different target at the same scale, a texel a pixel as the GS samples it, with a blend that takes the texture from what is there
(A zero, B source, D destination). Such a sprite is drawn over the whole blocks of the pixels the GS would draw, each sample
reading the same sample of its texel's block. Other draws are untouched; at 1x nothing changes (tested).

**Default.** Original is the drawing exactly as it was, flaws included, because the rule here is that an addition starts at the
old behaviour and nobody has seen Sharp in play. If the run in section 3 is clean, making Sharp the default (with
`ModSettings::OriginalIs` keeping Classic at Original) is a one-line change and the better choice.

## 3. What a run must show

The nine checks, with the pictures to take, are in `docs/research/native-renderer-plan.md`, section 6. The first two decide the
feature: the same paused frame in Original and Sharp near the screen's right or bottom edge, and the picture's top-left corner
enlarged. `tools/picture_diff.py original.png sharp.png` should mark only shadow edges and the top and left screen edge.

Two `ctest` entries start a game for a moment (`controls_check`, `ui_text_check`: they dump the settings at the first frame). They
were not run here. `ui_text_check` is the one that proves the new row's label and description fit the settings screen in all three
menu styles; the row's own test only checks their lengths (14 and 49 characters).

## 4. What is left

- The run above, on both games, then the review pictures.
- The row is shown on the software renderer and at 1x, where it does nothing. Hiding it there needs a way for the game's side to
  ask the runtime what is drawing (there is none yet).
- Plan step 0: the two-way drawing of one frame (the comparison that does not depend on two runs showing the same frames).
- Plan step 2 onward. 2D and text is the next piece with a visible result.
- The Twinsanity port shares `hw/`; `hw/README.md` records the change for copying.
