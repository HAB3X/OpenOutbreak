# How the picture is made

The game's own C decides what to draw. Where it used to write commands for the PS2's graphics chip, our code now takes over and draws
with the PC's graphics card. The chip is not imitated.

## The way of a picture

| Step | What happens | Where |
|---|---|---|
| 1 | The game calls its engine: "this texture", "this blend", "a picture from here to there" | the game's C |
| 2 | Our versions of the engine's lowest functions pass that on | `port/drawing/`, listed in `port/replaced.tsv` |
| 3 | The renderer writes the shapes down until the step is over | `drawing/renderer.c`, `shapes.c`, `blend.c` |
| 4 | Textures are read from the game's memory when they are first used | `drawing/textures.c`, `decode.c` |
| 5 | All shapes are drawn at the window's size | `drawing/graphics.h`, with `metal.m` or `vulkan*.c` behind it |
| 6 | At each refresh of the screen the window shows the newest picture | `platform/tv.c`, `platform/window.c` |

**The graphics layer** (`drawing/graphics.h`) has nine calls. DirectX and OpenGL each become one more file that answers them.

**There is one shader pair,** written once in GLSL (`drawing/shaders/`). `tools/shaders.py` turns it into Metal's text and Vulkan's form with
`qsb`, Qt's shader tool, which Homebrew installs with Qt. The same tool makes the DirectX and OpenGL forms: both were tried, and it converts this shader.

## Old graphics cards

`vulkan.c` is written for Vulkan 1.3. A card with less is drawn on with the calls of Vulkan 1.0, by `vulkan_older.c`; the shaders are for 1.0 anyway. This is all that is newer than 1.0:

| What | Since | On an older card |
|---|---|---|
| Drawing into a picture without describing it first (dynamic rendering) | 1.3 | The description (render pass) is made once for each kind, and a framebuffer each time |
| Barriers and batches in their newer form (synchronization2) | 1.3 | The same in the old form, with the old names of the stages |
| A use of a picture for depth alone | 1.2 | The use for depth and stencil together |
| Asking for the two features above | 1.1 | Not asked |
| A viewport that counts upwards | 1.1 | The extension `VK_KHR_maintenance1`. Without it the card is not used |

Still needed: depth in 32 bits, and a window that takes 8 bits a colour. A card without anisotropic filtering, colours for each sample or many samples draws without them, as before.

`--setting older_graphics on` draws in the old way on a new card. The program then asks for Vulkan 1.0 only, so Khronos's checker also complains about everything newer.

What was seen: one room of each game on Mesa's software driver, drawn both ways, is the same dot for dot, and the checker has nothing to say
(`python3 -I tools/compare_looks.py [--game 2] older`). No real old card has drawn it yet.

## Rules taken from the PS2

| Matter | Rule |
|---|---|
| Size | The game's picture is 512 by 448 dots. Menus count in 640 by 448; the engine squeezes them. The TV stretches the picture to 4:3 |
| Alpha | 0x80 is full. The shader hands the blend alpha / 128, never more than 1 |
| Colour sums | Whole numbers, remainder dropped. Smoothing goes in steps of 1/16, across first, then down |
| Dots | The PS2 takes a dot's colour at its upper left corner, a graphics card at its middle. Every shape moves by half a dot of the target |
| Palettes | In 256 colours, the second and third row of eight change places. In 16 they do not |
| Red | The game never stores red's lowest bit, so the finished picture loses it |
| Blends | The engine's numbers are plain factors, apart from three that do something else on the PS2 (`blend.c`) |
| Depth | Scenes use the lowest 24 bits, menus the very top. Each gets half of the range (`depth.h`) |
| Order | Shapes are drawn in the game's order. Only neighbours that look the same are joined |

## Time

The game takes 30 steps a second and asks for two refreshes a step. On a screen of 60 Hz, or a multiple of it, the screen's own refresh is the
clock: the game then runs 0.1% faster than on a TV (59.94 Hz), and no picture is dropped. On any other screen, or when the window is
hidden, the PC's clock counts 59.94 a second. Pictures between two steps, for 60, 120 or more a second: [SMOOTH.md](SMOOTH.md).

## Text

The engine's own code reads the string, finds each letter in the font and works out its place, colour and shadow. Our part begins where it
drew the letter (`port/drawing/letters.c`). A whole font becomes one texture (`drawing/letters.c`), so a page of text is a few draws. As
on the PS2, the letters of a step wait and are drawn last, over all pictures.

The next room's name, which stands down the right edge while its files load, is prepared by the game beforehand: it unpacks each
letter's dots into a place of its own, a few of them turned a quarter. Our version writes down which letter it is, and draws it from the same
texture as the others. The PS2 sends these letters past its queue, so there they come and go one step earlier than here.

## What was checked

`tools/port.py test` plays the scripts in `tests/scripts/` and compares each picture with the original's, which is played by the same
scripts. The original's code runs on the old port's runtime, and what is compared is the picture in the chip's memory. That runtime's
software renderer is the judge; no console has been compared.

- **Without a blend** the pictures are the same, dot for dot.
- **With blends** a card rounds each one to the nearest colour where the PS2 drops the remainder. So ours is never darker, and brighter by
  1 or 2 of 255 for each see-through layer: at most 6, on average 0.36 or less.
- **Vulkan against Metal:** the same limits. Vulkan has only run on a software driver (llvmpipe) in the Linux machine, with Khronos's checker on.
- **The window:** Vulkan's was run there on SDL's screenless driver. Metal's was run on a layer that belongs to no window.
- **Movies are left out** of the menus' pictures, because the original's run plays them far too slowly for the same picture to come at the
  same step. The title is compared with its movie, at movie picture 24: at most 4 of 255. The movie decoders are up to 3 apart there. The
  original's run gets no further than picture 30, so later pictures have only been looked at.

### File 1's screens before a scenario starts

None of them shows a 3D model: the characters and costumes are pictures.

| Screen | Script | State |
|---|---|---|
| Memory card message, three logos, splash, title | `start-up` | compared |
| Main menu | `main-menu` | compared, two entries |
| Main menu with its movie | | looked at only |
| SINGLE PLAY: SCENARIO or INFINITY | `single-player`, `infinity` | compared |
| Scenario choice, its turning, its list of things done | `single-player`, `unlocked` | compared, on a new card and with all five open (three of them seen) |
| Character choice, costumes, their list | `single-player`, `unlocked`, `infinity` | compared for Kevin, his neighbour and one extra character |
| Partners; difficulty up to VERY HARD | `single-player`, `unlocked` | compared |
| COLLECTION: five parts, buying, a bought picture, costume, list of movies, list of sounds, leaving | `collection`, `collection-bought` | compared |
| COLLECTION: a bought movie or sound playing | | not reached: it needs the music streams in a row (branch `sound`) |
| CHARACTER LOG: single play's five pages, network play's first | `character-log` | compared, on a new card |
| OPTIONS and its five pages | `options` | compared |
| Formatting a card, saving, loading | `save-and-load` | compared; a setting comes back from the save |
| "A game was suspended": going on with it | | not reached: it needs a save made during a scenario |
| HARD DISK INSTALL | | not reached: the entry only shows with a hard disk |
| Demonstration movies and the ending | | the port runs through them, not compared |
| Loading a scenario | | not reached: the game program is stage 4. Choosing a difficulty stops the program with a message |
| NETWORK PLAY | | not reached: stage 8. Choosing it stops the program with a message |

## Alpha above 0x80

On the PS2 it brightens past full; here it counts as full. No screen in the list uses it: every shape, texture and letter of all the scripts
was checked. The engine itself cuts the colours it is given, and the textures it loads, down to 0x80. The program says so if a shape ever has more.

## Not there yet

- **The effects' sprites** that go through the room's camera. Models, fog and shadows are in [ROOMS.md](ROOMS.md).
- **Several sizes of one texture** (mipmaps): only the largest is used.

Whatever still goes out as PS2 commands is counted. The program says so at the first one, and gives the total when it ends: 0 KB in all the scripts.
