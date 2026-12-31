# Settings of the picture

How the port draws better than a PS2. The game starts with the look Clean. In original mode (`--original`) all of this is off, whatever was chosen.

| Setting | Values | What it does |
|---|---|---|
| `resolution` | `native`, `1920x1080` and so on | The size at which the room and what is in it are drawn. The largest picture of the shape that fits into it. Letters, menus and fades always have the screen's own |
| `textures` | `original`, `sharp` | `sharp`: smoothed for the angle at which a surface is seen (up to 16 looks), and read from smaller copies of the texture in the distance; not wires, gratings and fences |
| `edges` | `off`, `smaa`, `msaa2`, `msaa4`, `msaa8` | Smooth edges. MSAA draws several samples of each dot; SMAA finds the edges in the finished picture. A card without `msaa8`, such as an Apple M4, uses `msaa4` and says so |
| `shadows` | `original`, `sharp`, `soft` | Of characters. `sharp`: the corners are no longer cut off to 1/16 of a PS2 dot. `soft`: mixed over 3.5 PS2 dots |
| `shape` | `4:3`, `16:9`, `16:10`, `21:9`, `window` | A wider picture shows more at the sides. Menus and letters stay in the middle. `window`: as wide as the window. A room is shown only as far as its camera has been proven to show no end of its set. **None has been yet**, so for now that is 4:3 |
| `films` | `original`, `fill` | `fill`: in a picture wider than 4:3, a film with black above and below grows evenly until it is as wide as the picture or its black is used up |
| `frame_rate` | `30`, `60`, `120`, `screen`, `free` | Pictures a second. The game keeps its 30 steps; pictures between two steps show the way (SMOOTH.md). `screen`: as often as the screen refreshes, whether 60, 144, 165 or a changing rate. Never more than that, whatever is asked for |
| `vsync` | `off`, `on`, `adaptive` | Whether a picture waits for the screen's refresh. Off: it may be torn where two meet. `adaptive`: only a picture that comes late does not wait |
| `lighting` | `original`, `enhanced` | The light of bodies worked out for each dot, from all lamps that the game chooses two of ([LIGHT.md](LIGHT.md)) |
| `dynamic_lights` | `off`, `low`, `high` | Flashes and flames light the room for each dot, strongest near them. `high`: all that is solid throws a shadow in it |
| `look` | `original`, `clean`, `modern` | Sets all of them. Clean: native, sharp, msaa4, sharp, window, fill, 60 pictures, on. Original: 30 pictures, on. Modern: clean, soft shadows, enhanced, high |

- **For the player:** `settings.txt`, and `--setting NAME VALUE` for one run: [SETTINGS.md](SETTINGS.md). **In a test script:** `setting NAME VALUE`, at any moment of play.
- **A test has to say which look it wants.** The program refuses a script or a list of events that names none (`--setting look original` for a comparison
  with the original), so that no test compares the wrong look without anybody noticing.
- The next picture has a change. `drawing/picture_settings.h` is the only place that knows them; a menu for them comes later.

## How it is drawn

`drawing/layers.c` draws a step's list. With the original's settings, all of it in one go. Otherwise the room is a layer of its own: every draw up to the
last one that is not a flat piece in front of everything (the game puts those at depth 1). Then come the smooth edges, the change of size, and the flat
pieces on top. A list is not changed by drawing it, so one step can be drawn twice.

## For the eyes, and the finished picture

`drawing/seeing.h` knows these settings. No look sets them, and in original mode they are as they start. With all of them as they start no further work is done: the picture is the same to the
last bit.

- **Finished picture** (`drawing/finish.c`, one filter over everything, menus too): sharpening, contrast, saturation, gamma, Color Filter, television, in this order. Contrast turns round a dark
  tone, 0.22, because the game is dark. On the curved screen the mouse goes the same way as the picture (`finish_place`).
- **Color Filter:** what an eye without one kind of cone loses of a colour is added to the parts it does see (matrices of Machado, Oliveira and Fernandes, 2009). That is not enough for
  CAUTION and DANGER, so the health display has colours of its own meanwhile (`port/menus/health_colors.c`): blue, yellow, white for the red-green filters; green, white, red for blue-yellow.
- **Less Flashing** (`drawing/calm.c`): in each of 8 by 6 parts of the room the light may rise by 3 % of white a step, and falls at once. A shot in the bar goes from 17 to 24 of 255 in place of
  63. Only the brightness is held back, so nothing of an older picture is seen. A plain white box over the whole screen becomes grey.
- **Interface Size:** messages, questions and speech grow from the edge they are near (`drawing/larger.c`), PAUSE and OPTIONS with its pages from above (`pages/larger_pages.c`). The inventory,
  the map, the menus before a scenario, CONTROLS and the online pages fill the screen already: 8 % more is all that would fit, so they stay.
- **High Contrast** (`drawing/contrast.c`) is for the game's letters and ours; words that are part of a picture have none.
- **Screenshot** (F12, `pages/screenshot.c`): a PNG as large as the window, in `Pictures/OpenOutbreak` of the player's folder. In a test with `--pictures`, there.

## In a picture wider than 4:3

**Pages without a room stay as on a TV,** and beside them is black. Behind OPTIONS and its pages and the collection runs a film, and the picture behind SAVE/LOAD and
the character log does not repeat exactly, so nothing could go on at the sides without being made up. **A room is shown as wide as its camera has been decided
for** in `port/drawing/wide_cameras.h`, and a scene in `wide_scenes.h`; without a row there, as on a TV. So the black at the sides can come and go with a
cut, but never within a shot, nor for the time that somebody goes through a door. All five scenarios are decided;
`docs/ROOMS.md` lists what is missing beside the narrower cameras. A camera may show parts of the room that its list leaves out, by their numbers. Never the
whole list: the washroom's camera stands behind the mirror wall, which is left out so that one can see the room. The game knows nothing of opened parts: all
that the engine writes when it draws one is put back (`port/drawing/room.c`).

In play, the game counts in a screen of 640 by 448. Where each of its flat layers goes was settled by the function that draws it, not by its look:

| Layer | Drawn by | In a wide picture |
|---|---|---|
| Fades, brightness, film bars, the results' ground, clearing | `fade.c`, `Sprite2D_FillScreenRect` | A plain upright box over the whole width fills the whole picture by itself (`drawing/shapes.c`) |
| The map's red cross | `map_screen_draw.c` | The level line runs from side to side |
| The menus' backdrop, and the band behind the heartbeat | `append_background_sprite` | Its pattern goes on at both sides, at the same size (`FROM_SIDE_TO_SIDE`) |
| The menus' black frame | `draw_menu_border` | Only in a picture as narrow as the TV's: it hides what a TV cuts off |
| The lines beside the map's heading | `draw_screen_texture`, which knows such lines by a few dots of texture drawn out up to the screen's edge | They are drawn out to the edge of the wide picture (`UP_TO_THE_SIDE`) |
| The fade over a part of the screen, letters, boxes, icons, the map's rooms, the timer | the rest | They stay in the middle |
| Logos, the title and other whole pictures, films that fill 4:3 | `logo.c`, `title.c`, `results_f1.c`, `movie.c` | They stay in the middle for now |
| Films with black above and below | `movie.c` | They grow: see below |

All callers of the flat drawing functions were gone through, and none of them lays anything else over the whole screen in play, such as red for an injury or a
flash. Effects that are drawn as meshes were not gone through. `tests/events/wide-menus.txt` opens the inventory, the map and the pause menu in
16:9, and `test_wide_menus` compares the light beside the middle with that in it.
`wide-play.txt` plays from the menus into the bar in a window of 16:9, and `test_wide_play` looks for black at its sides.

### Films

187 of the disc's 201 films have 320 lines and the opening has 368, where the screen has 448. The black above and below is not in them: it is empty screen. In a
wider picture they grow evenly (`drawing/films.c`): in 16:9 a scene is 1.33 times as large and fills the width; in 21:9 it is 1.4 times as large, fills the height, and
has black only at the sides. No row is cut away, and nothing is stretched.

- **Captions keep their size** and their distance to the film's lower edge. What stands near the upper edge goes up in the same way. All of it goes only as far as
  the screen does.
- **The game's own bars:** in some scenes it lays black over the empty lines as well. They draw back with the film's edge.
- **Films that stay:** the title, the demonstrations and the ending fill 4:3; the film of 416 lines lies behind the menus where a scenario is chosen.
- **Scenes that the game draws itself,** such as the letter to George, are no films, though they have bars too: `wide_scenes.h`.
- **At both ends** nothing moves: a film ends with a cut, and what follows has its own size at once.
- `tests/films.tsv` has every film with its size and the first and last row that is ever lit, measured over all 217,082 pictures. All films that grow are lit from edge to
  edge but 15, and those are only the makers' own cards ("dm0500A"), left on the disc for scenes made in another way. `tools/movies.py all` measures them anew.

## What went wrong on the way, and why it does not now

| Seen | Cause | Now |
|---|---|---|
| The whole room a little soft | The change of size mixed dots even when the size stayed the same | At the same size nothing is mixed |
| A row of bright dots in hair, with MSAA | A triangle that covers part of a dot read its texture outside itself | It reads inside |
| The first column of a room without its tint, with MSAA | A piece over the whole picture began half a dot inside | It reaches past the border |
| Black rims around leaves, with `sharp` | Clear dots of a texture are black, and were mixed in | They take the colour beside them and stay clear |
| Wires and fences broken or gone in the distance, with `sharp` | The game draws them only where the texture is fully solid; in a smaller copy a thin wire is mixed with the gap beside it, and is that nowhere | They are read from the texture itself, by the game's rule, at each sample. Giving them a share of each dot was tried: calmer, but they hid the neon sign that is drawn after them |
| A neighbour's colour from a shared texture, with `sharp` | Smaller copies mix dots that lie together | Each part of a texture keeps away from its edge (`texture_parts.c`) |
| The room shone through the first line of a bar at the top | Only boxes from top to bottom reached past the border, by the half dot that a card needs | Every box that spans the picture reaches past each border it touches |

## What it costs

In the bar on an Apple M4 that was busy with other work, in 4:3; the average time of the graphics card for a picture, and how much more that is. Runs differ by
1 ms or so, and by more for the short times. A picture may take 33 ms. The processor's time did not change measurably.

| | 1080p (1440 by 1080) | 4K (2880 by 2160) |
|---|---|---|
| Original | 2.3 ms | 6.2 ms |
| `textures sharp` | 2.5 | 5.0 (within what runs differ) |
| `edges smaa` | 4.1 (+1.8) | 7.1 (+0.9) |
| `edges msaa2` | 4.8 (+2.5) | 8.9 (+2.7) |
| `edges msaa4` | 4.6 (+2.3) | 13.2 (+7.0) |
| `shadows soft` | 3.4 (+1.1) | 6.2 (none seen: the bar has blobs, only the empty pass is there) |
| twice the screen's resolution | 6.6 (+4.3) | 24.8 (+18.6) |
| half the screen's resolution | 1.6 | 2.7 |
| `look clean` | 3.3 (+1.0) | 8.9 (+2.7) |

## MSAA 4 or SMAA in Clean

**MSAA 4.** On outlines the two look alike. Thin things, such as the rings of the bar's stools, stay whole with MSAA, where SMAA can only smooth what was drawn with
gaps. SMAA costs about half as much at 4K when each is the only setting on, and is the better choice for a weak card.

## Honest remarks

- **`textures sharp`** does not add detail. The PS2 has no smaller copies, so far floors and hair sparkle; this calms them.
- **`shadows sharp`** can hardly be told from `original`: ours are drawn at the screen's own size already. The large difference is to a PS2.
- Round blobs are pictures the game lays on the floor. `textures sharp` smooths them; `shadows` changes only the shapes of bodies.
- SMAA is by Jorge Jimenez and others, MIT licence: `third_party/smaa`.
