# Drawing a room and its characters

On the PS2 a small **graphics program** places, lights and colours the corner points of each mesh. The game has 27 and picks one as it
loads a mesh, from the mesh's drawing settings and its form (`Vu1_SelectProgram`).

## Which programs File 1 asks for

**Thirteen.** `python3 -I tools/graphics_programs.py` reads every model the game loads from the disc, by the game's own rules: 1,346
models with 27,726 meshes. `port/graphics_programs.tsv` is the list, and `tools/port.py test` fails if the disc and the list part ways.

| Number | Source | Meshes, by what they belong to |
|---|---|---|
| 05 | `fade.vu` | room effects 3 |
| 07 | `dir3_scroll.vu` | effects 109, cutscene effects 1 |
| 08 | `scroll_flat.vu` | effects 929, cutscene effects 171 |
| 0A | `fade_scroll.vu` | room effects 23, rooms 7 |
| 0E | `fade_scroll_fog_view.vu` | room effects 94, rooms 68 |
| 10 | `lit_fog_view_bones.vu` | cutscene objects 626 |
| 12 | `lit_fade_fog_scroll_cull.vu` | items 2 |
| 13 | `lit_fade_fog_scroll_bones_cull.vu` | items 249 |
| 14 | `lit_fade_fog_scroll.vu` | what others hold 638, what characters hold 140, enemies 116, other people 18 |
| 15 | `lit_fade_fog_scroll_bones.vu` | other people 2,422, enemies 567, characters 298, cutscene objects 160 |
| 18 | `point_fade_fog_scroll_view.vu` | rooms 17,578, room effects 2,076 |
| 19 | `point_fade_scroll_view.vu` | room effects 234, rooms 57 |
| 1A | `fade_scroll_view.vu` | room effects 789, rooms 350 |

- A mesh without settings of its own takes those the game had last. 5,479 meshes are like that; the count follows the game's order.
- The choice stands for as long as the model is loaded: every loader tells the engine to keep no copy to build again.
- No model hides in another file: a search of every other file on the disc for the same form found only `de01.amo`, which the game reads
  only when its archives are switched off, and nothing switches them off.

### Could the game's code ask for others?

No. The calls in the machine code of the five offline programs were followed as well as the C:

| Step | Who does it |
|---|---|
| Uploading and starting a program | only `flExecuteClay`, for a mesh that was built with it |
| Picking a program | only `Vu1_SelectProgram`, as `flCreateClayHandle` builds a mesh |
| Building a mesh | only `load_model_parts`, from a model file; the code makes no mesh of its own |
| Changing the settings a program is picked from | eleven functions, all of them part of loading or start-up. No drawing code does |

So shadows under characters (`Character_DrawBlobShadow`), queued effects and distant crowds draw meshes that came from model files and are
in the count. The other shadows, flat shapes and text use no graphics program at all.

| Program an earlier count listed | What would have to happen | Why it cannot |
|---|---|---|
| 06, `fade_no_texture.vu` | a mesh without texture places, loaded with only the fade colour on (as `load_room_nbd_bundle` does for room effects) | every one of the 27,726 meshes has texture places |
| 0D, `fade_scroll_fog.vu` | a mesh loaded with fog, fade colour and sliding texture, but no lights and no viewport | no loader sets that, no mesh carries it, and no mesh without settings follows one that does |

A changed or added model file could still ask for either.

### The mesh that fits no program

`E14.NBD`, the model of enemy type 0x0E, asks for lighting kind 4, which no program does. `flCreateClayHandle` gives back 0 instead of a
mesh number, and `Model_DrawParts` passes over a part whose number is 0. So it is skipped, not drawn with the program loaded last. Its
settings stay behind for the next model: an enemy loaded straight after it whose first mesh has no settings would vanish too. Whether
any room does that was not checked.

## What a program is given

**A block of constants**, filled by the game's own C for each mesh and each picture (`Vu1Pkt_...` in `vu1_headers.c`), in rows of four
numbers. Which row holds what differs from program to program; the list in `drawing/mesh_programs.c` has the places.

| Part | What it is |
|---|---|
| Ambient light | the scene's light on everything, 0 to 128, with alpha in the fourth number |
| Fade colour | multiplies the finished colour, alpha too |
| Fog | the distance of full fog, and 1 / the distance over which it thickens |
| Matrix to the screen | from the mesh (with bones: from the camera's space) to the PS2's drawing area of 4,096 dots, before the division by w |
| Matrix to the view | to where the drawing box reaches from -w to w each way. The box is 2,048 dots wide and high around the middle of the 512 by 448 picture, from the nearest distance to the farthest |
| Viewport | from there to the screen; only for programs that cut |
| Texture slide | three rows: s, t and the move |
| Lights | the x, y and z of three lights side by side, already turned into the mesh's space; then the reach of the near ones; then colours |
| Bones | 32 matrices to the camera's space, then 32 of 3 rows for the way a surface faces. Only those the mesh uses are filled |

**The material** comes ahead of its corners: texture settings, then its colour and its ambient colour. Programs 05, 0A, 0E, 18, 19 and 1A
take no colour from it.

**The corners**, as strips (each new corner makes a triangle with the two before):

| Part | Programs | Notes |
|---|---|---|
| Place | all | the first two corners of a strip are marked, and make no triangle |
| Way it faces | 07, 10, 12 to 15, 18, 19 | the fourth number is 1 or -1 in turn, because a strip's triangles go round in turn |
| Colour | 05, 0A, 0E, 18, 19, 1A | 0 to 128, or 0 to 1 for 18 and 19, where the light's colour multiplies it. Alpha is always 0 to 128 |
| Place in the texture | all | |
| Bones and weights | 10, 13, 15 | a group of strips follows one bone each corner, or a mix of four |

**Rules at the edge.** Programs 0E, 10, 18, 19 and 1A cut a triangle that crosses the edge of the drawing box, colour and texture with it. All
others leave out any triangle with a corner outside the box: more than 1,024 dots from the middle of the picture, or too near the camera. 12
and 13 also leave out triangles that face away; all others draw both sides.

**Sums.** Colours and fog are worked out at the corners and go evenly across the *picture*, not across the surface. Only the texture follows
the surface. Each colour part is held to 128 before the fade colour is applied; then the remainder is dropped.

## How exact ours are

`drawing/mesh_programs.c` and `mesh_cut.c` do in plain C what the thirteen programs do. The shaders (`drawing/shaders/mesh.*`) do the same on
the card.

### The C, against the original programs

`tools/meshes.py all` takes a little over a minute; `tools/port.py test` runs 3 of its 16 parts.

| | Where it comes from |
|---|---|
| Meshes, their colours, texture places, bones and weights, materials | the disc: 916 different models with 25,369 meshes. A model that the disc holds several times counts once |
| Camera, lights, fog, fade colour, texture slide, bone matrices | **made up** by the test, the same every time. Not from play. Each mesh is drawn once: every other one with the camera inside it |
| The block of constants | worked out from those by the game's own C |
| The yardstick | the original programs' own code from the disc, run by the old port's vector processor. Not a console |

What is compared: the place of each corner on the screen with its depth, colour and alpha, place in the texture, fog, and for every triangle whether it
is kept, left out or cut, and the corners a cut makes. A corner that belongs to no kept triangle is not compared.

**With sums cut off after the last digit, as the PS2 does, nothing differs:**

| Program | Meshes | Triangles judged | of them cut | Corners compared |
|---|---|---|---|---|
| 05 | 3 | 52 | 0 | 72 |
| 07 | 91 | 1,923 | 0 | 2,318 |
| 08 | 964 | 20,773 | 0 | 29,150 |
| 0A | 30 | 551 | 0 | 552 |
| 0E | 162 | 9,936 | 388 | 14,740 |
| 10 | 132 | 59,564 | 691 | 89,452 |
| 12 | 2 | 86 | 0 | 78 |
| 13 | 249 | 23,859 | 0 | 16,116 |
| 14 | 883 | 16,612 | 0 | 18,975 |
| 15 | 2,351 | 1,291,756 | 0 | 1,685,323 |
| 18 | 19,130 | 1,836,725 | 98,245 | 2,687,760 |
| 19 | 291 | 12,670 | 1,251 | 19,063 |
| 1A | 1,081 | 22,363 | 1,992 | 37,273 |
| all | 25,369 | 3,296,870 | 102,567 | 4,600,872 |

Programs 05 and 12 are thinly tested, because the disc has so few such meshes. `drawing/meshes.c`, which turns the engine's meshes into our list
of draws, was compared in the same run: every triangle, corner, bone and constant is what the game's own C would send to the PS2.

**A PC rounds to the nearest instead.** The port runs that way, in C and on the card. In the same test this changes:

| What | Most apart | Why |
|---|---|---|
| Place of a corner | 1/16 dot, the PS2's smallest step | the last digit |
| Colour, fog | 1 of 128, 1 of 255 | the remainder is dropped, so the last digit can decide |
| Depth | 504 of 16.7 million; in program 18 once 8,765 | the last digit of a number near 16.7 million, divided; the large one probably at a new corner as below |
| New corner of a cut triangle | 101 dots, once; next 5. A colour in program 18 is once 12 of 128 off, probably at such a corner | an edge that all but lies along the edge of the box: where they cross hangs on the last digit. The triangle there is a sliver |
| Kept, cut or left out | 6 triangles of 3.3 million | a corner exactly on the edge, or a triangle seen exactly from the side |

### The shaders, in a room from real play

The script `first-scenario` plays both games into the bar, and three pictures there are compared at the same steps of play, at the PS2's
size of 512 by 448. Matrices, lights, bones and fog are the game's own. The programs in that picture are 08, 13, 15, 18, 19 and 1A. No other
came up in the 3,200 steps after it, with nobody at the controls.

Which scripts pass a film or a loading in the middle of play, and which of them need the program frames lined up after it, is in
`tests/scenario/README.md` under "The leech man's second".

| | Average error of 255 | Dots off by more than 6 |
|---|---|---|
| Metal against the original | 0.21 to 0.22 | 5 to 9 of 229,376 |
| Vulkan (a software driver) against the original | 0.30 to 0.31 | 9 to 13 |
| Vulkan against Metal | 0.12 | 0 |

- **What is left** is 1 or 2 of 255. Red: the PS2 keeps its lowest bit out of every see-through layer, ours drops it once at the end. And black layers, with which
  the game darkens a room, come out up to half a step too bright, because a card takes no colour below 0.
- **The colour between two corners** keeps its fraction until the texture's is multiplied in. Cutting it off first, as ours did until 30 December, made every
  layer up to 1 too dark, and steam has many. This was measured on pictures of 25 cameras, not read in any code.
- **At the PS2's size** corners go in its steps of 1/16 dot. At any other size they do not, so nothing trembles.
- **The last digit of a corner shows most on a narrow surface.** In The hive's canal (`tests/scenario/close-to-the-queen-leech.txt`) a wall five dots wide has a
  rough brick texture: 47 of its dots are off by more than 6. In a trial all corners went through our C with their sums cut off as the PS2 does, and all 47 were
  gone. The stray dots in the leech man's pictures fell from 25 to 31 down to 12 to 16. The port rounds, as a card does.
- **The same trial on all 158 kept pictures** (30 December), each against the original's:

  | Corners | Dots off by more than 6 | Average error of 255 | Pictures with fewer such dots, as many, more |
  |---|---|---|---|
  | as the port draws them | 702 | 0.1401 | |
  | through our C, rounded | 753 | 0.1402 | 7, 137, 14 |
  | through our C, cut off | 511 | 0.1399 | 36, 120, 2 |

  The two that get worse are `rooms/room-11` (17 to 26 dots) and `rooms/room-12` (7 to 22). The way through the C brings some stray dots of its own, as the second
  line shows, and why is not known; so the last line is not what a card with cut-off sums would draw. The port stays as it is: at most 100 dots of
  229,376 are at stake in a picture, some pictures would get worse, and every corner would go through the processor.
- **Open: single black dots** that only the original has, in the last room of Below Freezing Point (`tests/scenario/below-freezing-point.txt`, picture
  `g-comes`). The one at 277, 41, where a thin dark gap begins between the train's roof and the sky, is gone with cut-off sums
  too. Two stay: 408, 177 lies on the dark line above the red and white bar, 440, 175 beside a yellow post. An edge runs through each, but the original's
  black is nowhere near in ours. Moving every corner by 0.002 to 0.03 of a step before it
  is cut to the sixteenth, either way, does not bring them back, and makes the rest of the picture worse.
- **Triangles that cross the drawing box** are cut by our C, not by the card, because cards do not agree on the colours of a cut.

### The shaders, with meshes of the disc

**This is how 05, 07, 0A, 0E, 10, 12 and 14 were proven: not in a picture of real play.** `tests/shader_test.m` has the Mac's graphics card do the
shader's sums for the same meshes, and the same made-up camera, lights, fog and bones, as the table of the C above. Its answers are compared with our C,
which gives what the original programs give. All thirteen programs were done, every mesh:

| | Most apart, over 3,296,870 triangles |
|---|---|
| Place | 0.03 dots |
| Colour | 1 of 128 |
| Fog | 0.002 of 255 |
| Depth | 213 of 16.7 million |
| Kept, cut or left out | 5 triangles, seen exactly from the side or with a corner exactly on the edge |

- Light and fog left wrong on purpose were noticed in every program that has them.
- **Not covered by this:** the second half of the work, the colour of each dot. It is one shader for all programs, and the bar shows it. The shader's sums
  have been checked on the card of an Apple M4 only; Vulkan has the same source.

### The shadows characters throw

Each light of a room says how each sort of character throws a shadow: from the shape of its body, as a round blob, or not at all. The bar asks for
blobs. `port/drawing/shadows.c` draws the shapes, written from the engine's own C in `ingame.c`; `drawing/shadows.c` is the PC's side. The
script `shadows` changes the bar's setting to body shapes **in both games**, so this is not a moment that comes in play.

| | Average error of 255 | Dots off by more than 6 |
|---|---|---|
| Metal against the original | 0.20 to 0.26 | 7 to 11 of 229,376 |
| Vulkan against the original | 0.28 to 0.34 | 8 to 11 |
| Metal with the shadows left out on purpose | not measured again | 521 to 787: the test notices |

- **One small difference is left on purpose.** The original's shadow code lets the PS2 store red's lowest bit in everything drawn after it. Ours still
  drops it: 1 of 255 in red.
- The six routines of Sony's vector library that the shadows use were compared with the original's code on made-up numbers: no difference.
  `sceVu0DropShadowMatrix` cannot be run on its own by that test, so only the pictures speak for it.

**Shadows that reach past the picture** belong to somebody beside the camera. Plain shapes over the whole picture are drawn out to its border, so that a fade leaves no
seam; at sizes other than the PS2's that once caught these shadows too. In the owner's room (Outbreak, room 8, camera 1) black lines and a black band ran over the
floor for a third of a second while a zombie swayed there. The original shows nothing at the same 30 steps, nor do we now: only upright boxes are drawn
out (`drawing/shapes.c`). `tests/scripts/shadow-before-camera.txt` plays that moment.

### How long a picture takes

In the bar, from about 340 steps of play on, on an Apple M4 that was busy with other work, so the times vary. No window. The game makes 30 pictures a second:
each may take 33 ms.

| Ours | Dots | Graphics card, average | at most | Processor, whole step of the game | of it the drawing |
|---|---|---|---|---|---|
| PS2's size | 512 by 448 | 0.9 to 1.2 ms | 6 | 2.0 to 3.5 ms | 0.3 to 0.4 ms |
| 1080p | 1440 by 1080 | 2.0 to 3.1 ms | 10 | 1.8 to 3.5 ms | 0.2 to 0.4 ms |
| 4K | 2880 by 2160 | 5.6 to 6.0 ms | 13 | 2.2 to 3.7 ms | 0.3 to 0.5 ms |

The old port's Metal renderer, with four seconds of the same scene. It only draws at whole multiples of the PS2's size:

| Old port | Dots | Graphics card | Processor, only its copy of the PS2's graphics chip |
|---|---|---|---|
| 1 times | 512 by 448 | 0.5 to 1.1 ms | 2.6 to 3.0 ms |
| 3 times | 1536 by 1344 | 1.8 to 2.1 ms | 2.6 to 3.0 ms |
| 5 times | 2560 by 2240 | 5.1 to 5.5 ms | 4.9 to 5.3 ms |

- **On the graphics card the two are about as fast.** Dot for dot ours is no faster, and at 1080p perhaps slower.
- **The conditions are not equal.** Ours waits for the card after each picture; the old port keeps it full, and a full card runs at a higher speed.
- **On the processor** our whole step of the game, drawing included, takes about what the old port needs for its copy of the graphics chip alone. The game
  itself and the vector processor come on top there, and were not timed.

To time ours: `--size 1920x1080 --time STEP` with a script.

### Every room of the five scenarios

`tools/rooms.py` enters each room as a door does and takes **one picture** through each of its cameras. The sheets go to `build/rooms/`. All were looked at, on
30 December. That is not yet the whole of what a player sees: 694 of the 1,000 cameras move with the player, and glide a sixth of the way in each step. The
picture is taken 6 steps after the player was put into the zone, so some of these cameras were still on their way in from outside it, at a place that no
player may ever get to see. The washroom's (room 4 of Outbreak, camera 0) was one. `tools/wide_rooms.py` puts each camera at once where the game
wants it, with the player in the middle and in the corners of its zone.

| Scenario | Cameras drawn | Left out |
|---|---|---|
| Outbreak | 169 | |
| Below freezing point | 168 | |
| The hive | 150 | |
| Hellfire | 152 | |
| Decisions, decisions | 345 | room 73, 16 cameras: a leftover. Like rooms 13 and 99 it has files but no script, so no player gets there; put there by force, the original stops too |

- **Compared with the original:** 48 of these cameras, each at that one place, which is the same in both programs. All show the same, down to the black and half-empty pictures: those are cameras for cutscenes. Camera 0 of
  room 74 in the last scenario is upside down in both; it shows a tree, a lamp and a notice board in front of a building.
- **Not covered:** events of a room, and what only shows after some time in it.

### Wide pictures: Outbreak

`tools/wide_rooms.py` looks through every camera in 21:9, with the player in the middle and in the corners of the camera's zone, and paints magenta where nothing
is drawn. A picture only counts when the game itself says that it is this room and this camera: the first sweep had some of another room, and left out the
camera that shows the bar at the start. `port/drawing/wide_cameras.h` has what was decided for each, with a word of reason: of 169 cameras 119 show 21:9,
18 at least 16:9, 22 something between 4:3 and 16:9, 6 no more than a TV, and 4 have no row and stay as on a TV as well.

**At a door** the game looks at the person from close by, with a camera that has no number. Such views show 21:9, in every room but one, where a wall ends.
**Scenes** have cameras of their own, which go by a clock: `port/drawing/wide_scenes.h` has a width for each shot of the scenes that were played. The sweep sees
neither. So the program notes in its log each view that nobody has decided, and `tools/port.py scenario` fails when a played scenario shows one.

The game does not notice a wide picture: the whole scenario, played in 4:3 and in 16:9,
gives the same 58 states, and at eight moments all of its memory is the same.

**What is missing beside the narrower cameras,** should somebody build it one day (room and camera; how wide it is shown now, for a height of 1):

| Camera | Shown | What is missing |
|---|---|---|
| 3-0 | 1.65 | right: the wall behind the mirror ends |
| 4-0 | 4:3 | upper left: a lamp's holder; the parts that would help stand in front of the lens from other places |
| 5-0 | 1.52 | right: the wall and the ceiling behind the corner of the corridor |
| 6-4 | 4:3 | right: the wall behind the shutters |
| 7-1 | 4:3 | upper left: the wall and the ceiling behind the open door |
| 8-0 | 4:3 | lower right: the ground outside the window |
| 8-2 | 4:3 | right: the garden's end, its wall and what is behind it |
| 10-1 | 1.46 | left, in 21:9: the wall ends |
| 11-12 | 1.44 | lower left: a small piece of floor behind the boxes |
| 14-2 | 1.38 | left: a small piece of the street below, behind the fence |
| 14-3 | 4:3 | left and lower right: the street and the houses below the roof |
| 14-4 | 1.40 | right: the wall behind the fence, and the roof's floor |
| 14-12 | 1.59 | lower left: the house below the roof |
| 14-13 | 1.44 | right, in 21:9: a small piece behind the pillar |
| 18-4 | 1.75 | upper right: a gap over the wall |
| 19-2 | 1.41 | left: the sky, and a gap in the fence |
| 20-1, both variants | 1.76 | right: the inside of the arch |
| 20-0, variant 2 | 1.74 | right: a gap in the wall, behind the fire |
| 21-2, variant 1 | 1.46 | upper right: the ceiling over the wall |
| 22-3 | 1.53 | left: a strip between the house and the wall |
| 22-6 | 1.38 | left: cracks between the street and the kerb |
| 22-7 | 1.67 | upper right: the sky behind the fence |
| 23-3 | 1.61 | left: the house; right: the sky over the wall |
| 24-0 and 24-4 | 1.67 | lower right: the wall's corner |
| 24-3 | 1.65 | lower right: the ground behind the wall |
| 25-3 | 1.69 | left: a gap in the arch |

### Wide pictures: The hive

Of 150 cameras 117 show 21:9, 6 at least 16:9, 9 something between 4:3 and 16:9, 4 no more than a TV, and 14 have no row.

| Camera | Shown | What is missing |
|---|---|---|
| 6-1 | 1.57 | a small gap, not from every place |
| 6-2 | 1.55 | a small gap, not from every place |
| 8-7 | 4:3 | right: a strip between two walls |
| 9-0 | 1.63 | upper right: a small piece over the counter |
| 9-2 | 1.36 | upper right: the wall over the counter |
| 11-2, both variants | 1.55 | left: the wall under the shelves |
| 22-1 | 1.41 | a small gap, not from every place |
| 22-2 | 4:3 | upper right: the wall over the stairs |
| 25-1 | 1.64 | left: a strip beside the wall |
| 28-0 | 4:3 | left: the floor behind the wall; right: the ceiling |
| 28-1 | 4:3 | left: a gap between the wall and the floor |
| 34-2 | 1.38 | left: the sky and the street beside the roof |

### Wide pictures: Hellfire

Of 152 cameras 142 show 21:9, 2 at least 16:9, 4 something between 4:3 and 16:9, 1 no more than a TV, and 3 have no row.

| Camera | Shown | What is missing |
|---|---|---|
| 29-0 | 4:3 | right: the ground and the wall outside the window |
| 29-10 | 1.67 | lower right: the ground outside |
| 32-4 | 1.43 | lower right: the wall |
| 33-0 | 1.39 | right: the wall beside the switchboard |
| 33-1 | 1.44 | upper left: a gap over the switchboard |

### Wide pictures: Decisions, decisions

Of 345 cameras 304 show 21:9, 10 at least 16:9, 7 something between 4:3 and 16:9, 4 no more than a TV, and 20 have no row.

| Camera | Shown | What is missing |
|---|---|---|
| 50-0 | 4:3 | left and right: the walls of the tunnel |
| 57-0 | 4:3 | right: the wall behind the one in front of the camera |
| 62-0 | 4:3 | right: the shaft behind the red girders |
| 70-1, both variants | 1.67 | left: a small piece of ground behind the wall |
| 72-12 | 1.48 | right: what is behind the lorry |
| 72-19 | 1.40 | right: the street behind the gate |
| 84-3 | 1.46 | left: a crack in the wall |
| 85-2 | 1.41 | left: the wall beside the shutter |
| 97-0 | 1.66 | left: a strip behind the pillar |
| 98-4 | 4:3 | left: the floor behind the desk |

### Wide pictures: Below freezing point

Of 168 cameras 152 show 21:9, 5 at least 16:9, 5 something between 4:3 and 16:9, 1 no more than a TV, and 5 have no row.

| Camera | Shown | What is missing |
|---|---|---|
| 1-1 | 1.72 | left: a strip in the wall |
| 9-9 | 1.38 | left: a strip between the wall and the desk |
| 20-1 | 4:3 | right: the wall and what is behind it |
| 32-2 | 1.67 | right: the ground behind the ramp |
| 32-3 | 1.76 | left: a small piece between the shed and the ramp |
| 32-9 | 1.70 | right: the ground beside the ramp |

### Wide pictures: Flashback

Only the 112 views that `tests/scenario/file2/flashback.txt` shows were decided. 93 show 21:9, 8 at least 16:9, 8 something between 4:3 and 16:9, and 3 no more than a TV.

| Camera | Shown | What is missing |
|---|---|---|
| 1-0 | 4:3 | left: the wood beside the cabin ends |
| 4-0 | 2.29 | left: a strip of the wood |
| 4-1 | 1.52 | right: the wood behind the fallen tree ends |
| 4-2 | 1.97 | right: the rock under the bridge ends |
| 4-3 | 2.17 | right: the wood ends |
| 5-0 | 1.58 | right: no trees behind the slope |
| 6-4 | 1.49 | right: a strip of floor below the stairs |
| 6-5 | 1.86 | right: the floor ends |
| 6-6 | 1.88 | right: the wall beside the window ends |
| 7-0 | 1.58 | right: a crack between the floor and the wall |
| 8-0 | 1.74 | right: the wall behind the barricade |
| 8-1 | 4:3 | left: the wall beside the camera |
| 8-2 | 4:3 | right: the wall beside the cupboard |
| 15-2 | 1.88 | right: a hole above the root |
| 19-0 | 1.38 | left: a hole in the ceiling |
| 20-0 | 1.98 | right: the wall behind the pillar; cracks as on a TV |
| 20-2 | 1.49 | right: the floor behind the wall in front of the camera |
| 21-3 | 1.57 | left: the wall ends |
| 25-1 | 1.94 | right: a gap beside the wall |

### Wide pictures: End of the Road

Only the 156 views that `tests/scenario/file2/end-of-the-road.txt` shows were decided, and the opening scene, which is whole at 21:9. 147 show 21:9, 2 at least 16:9, and 7 something between 4:3 and 16:9.

| Camera | Shown | What is missing |
|---|---|---|
| 15-1 | 1.88 | right: a window with nothing behind it |
| 45-6 | 1.70 | left: the wall ends |
| 52-1 | 1.43 | right: only black behind the edge of the tunnel |
| 54-3 | 1.60 | right: only black behind the wall |
| 55-0 | 1.68 | right: the wall ends |
| 55-2 | 1.40 | left: nothing under the arch |
| 55-4 | 1.68 | right: the wall ends |
| 58-0 | 2.00 | left: the inside of a box |
| 60-5 | 1.56 | right: the wall ends |

### Every character, other person and enemy

`tools/models.py` puts them one after another on the same spot of the owner's room (room 8 of Outbreak) and makes sheets of them in `build/models/`: our eight
characters in all their clothes (19), the 125 other people, and the enemies in 151 forms, among them things such as crates and typewriters. The game puts them
there itself, from its own lists, so the original can do the same: with `--beside-original`. All sheets were looked through on 30 December: nobody is in pieces,
has holes or wears a wrong picture. `tests/scripts/models.txt` is a sample of 18, which each test compares with the original.

That room does not prove all of them. Some kinds do not show there, and need the room they belong to. Their rooms are those of the game's own lists in play
(`gEnemySets`), at the difficulty the tests use:

| Kind | Lives in | Seen there |
|---|---|---|
| 11 crowd, 25 zombies of low detail | Outbreak, room 25 (the street) | yes |
| 16 alpha hunter | Below freezing point, rooms 24, 25, 27 and 28 | yes, half see-through |
| 1A shark | Decisions, decisions, room 71 (the harbour) | yes, its fin |
| 1D G mutant | Below freezing point, room 32 | yes. In the owner's room it stops the program, and the original too |
| 1E, not named yet | Below freezing point, room 32, with the G mutant | not yet |
| 1B leech man | The hive, rooms 9 and 10 | not yet: nothing shows just after coming in |
| 2B Thanatos | Decisions, decisions, rooms 72, 74, 78 and 80 | not yet, as before |
| 38 rusted rods | The hive, room 33 | not yet, as before |
| 3B severed arms | Outbreak, room 3 (the washroom) | not yet, as before |
| 18, 29, 32 and the second form of 03 | in no list; in Hellfire at none of the four difficulties | |

Ten of these rooms were visited in both programs, 26 pictures, those with "not yet" as well. At most 52 dots are more than 6 apart, but for three pictures: two with a
line of speech, English in ours, and one with the G mutant's spray, where the original is 8 to 12 darker in red (its lowest bit, lost in each of many layers).
What is "not yet" seen needs somebody to play there until it comes.

The closer models for scenes (files `H...`) and those in `EP...` are not among the sheets.

### Looks like a fault, is none

- **Teal-green and brown-red spots in a character's shadow** (same room, by the desk). The original has the same spots in the same places: with our character
  put there by a script in both programs, 23 dots of 229,376 are more than 6 apart. A shadow takes the same amount from red, green and blue, 26 of 255 in this room. The
  dark floor has no more than that and becomes black. What is brighter keeps a rest, and of its strongest colour the most: green from the bright papers, red from some
  boards. As the shadow moves over them, the spots change.

- **Zombies without a shadow, one that is blurred and hovers, and kinds that do not show** in the sheets of `tools/models.py`: zombies 40 to 52, 57 and 58 have no
  shadow; zombie 56 is the flat one for crowds far away; kinds 11 and 03-01 leave the spot empty or nearly so. The original shows the same, with 33 to 39 dots of 229,376 more than 6
  apart, 33 of them in the room itself. Both beside each other: `python3 -I tools/models.py --beside-original enemy-01-4 enemy-01-5 enemy-03 enemy-11`, which
  writes `build/models/both-enemy-....png`.
- **Other people without a head** (20, 33, 37, 57, 60 and 61, all the same body) **and stick figures** (99, 107 and 109 to 111). The sample has 20 and 99: the original shows the same.
- **Somebody beside a shooter turns darker for two steps,** while the room gets brighter. Read in the game's code, not seen in the original: a person is lit by the
  two strongest lights only (`select_top_two_eligible_lights`), and the shot takes the place of a lamp.

### Two faults of program 10

They are not copied:

- After a corner between bones it does not note the place in the texture, so a triangle cut at the edge of the box gets a wrong piece of texture. The
  test makes the fault on purpose and then finds no difference.
- It loses the fourth bone of a corner. No mesh on the disc that it draws has a fourth bone, so this never shows.
