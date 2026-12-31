# Smooth movement

The game takes 30 steps a second and keeps doing so. Between two finished steps the port draws pictures of its own, in which everything that moved
is part of the way.

## What moves, and how the port knows it again

Taken from the game's C. A **key** is what tells a thing from every other, from one step to the next.

| What | Who draws it | Key | What is mixed |
|---|---|---|---|
| Camera | `Camera_SendToRenderer`; the item screen has a fixed one | its turn among the step's cameras | place, turn, lens |
| Bodies of players, other people and enemies | `Model_DrawParts` | the character's record, the mesh | every bone |
| See-through and glowing parts, what a hand holds | `draw_sorted_part`, `draw_sorted_skinned_part`: late, from a list in order of distance | the owner's record, noted in the list's entry; the mesh | bones, or one place; the slide of a shine |
| Things with a model of their own, people of a cutscene | `draw_object_model`, `Model_DrawParts` | their record, the mesh | bones |
| Items in a room | `RoomItem_Draw` | the item's record, the mesh | place and turn |
| The room, its doors and moving parts | `draw_room_parts` | the room, the mesh | place and turn |
| Far crowds | `CrowdProp_DrawSwayGroup`, `LowZombie_DrawCrowd` | the crowd's record, the mesh, which figure of it | place, bones |
| Effects drawn by parts: blood, fire, smoke, sparks, water, glass | `Effect_DrawQueuedPart` | the part's record. Its mesh may change with each step, so the mesh is left out | place, turn, size, colour, slide |
| Effects drawn whole | `Effect_Draw` | the effect's record | the same |
| Round shadows | `Character_DrawBlobShadow` | the character's record | place, turn, size |
| Shadows in a body's shape | `Shadow_DrawQueued` | the character's record, the part of the body | the bones; the shadow's shape is worked out anew |
| Light on a mesh | with the mesh | the same light as before: the nearest to where it was | place, direction, colour, reach |
| Fog, fade colour, light from everywhere | with the mesh | the mesh | the numbers |
| Flat pieces: display, menus, fades, letters | `Sprite2D_...`, `letters.c`, `menu_pictures.c` | the texture and the part of it; equal ones by their order, only while there are as many as before | place, size, colour, slide |

A record is used again when its effect is over (`Effect_Free`, `Effect_FreePart`). From then on it counts as another thing.

In a picture that is wider than the TV's, each room is shown only as wide as its camera has been proven for. The pictures between have the width of their
step, so a cut to a camera with another width changes the width and the room in the same picture.

## What is never mixed

| What | How it is noticed |
|---|---|
| A cut of the camera, a door, a new room | the camera moves by more than 25 cm, turns by more than 4 degrees, or changes its lens by more than 5 percent in a step, or may show its room wider or narrower than the one before. One that follows somebody stays below 11 cm and 1.2 degrees; the cuts of the first scenario are all above 58 cm or 7 degrees |
| A shadow's solid that comes too near to the camera on its way | it stays where the step has it. Behind the camera it would cover the whole picture |
| What has just appeared | its key was not there a step ago. It shows from the first picture between on |
| What has gone | it is not in the new step, so it is not in the pictures between either |
| A jump | further than 150 cm in a step, or turned by more than 120 degrees. Then the whole body is left as the step has it, never only an arm |
| Bodies and effects, when the camera cuts | in a scene the bodies take another pose with each cut, and many effects face the camera |
| Another picture on the same thing | textures are the new step's. A slide that goes past the edge goes on at the other side; a step of a whole picture in a sheet is a jump |
| A cursor that goes to the next line, a light that is switched | a flat piece is only mixed when it goes on with a movement it had begun |
| Grounds, fades and covers over the whole picture, when one of them comes or goes at once | they belong together: without its black cover a ground would show its old colour on the way to black |
| Letters that change | another letter is another part of the font's texture |

## What stays at 30, and why

- **Movies.** They have a rate of their own.
- **Textures that change their picture** (a flickering sign, water made of single pictures): there is nothing between two pictures.
- **Which picture an effect shows.** Its place still moves smoothly.
- **The first step of anything that starts to slide on the screen**: it could as well be a jump.
- **Flat pictures of effects in the room** (`Effect_DrawQueuedPicture`): the port does not draw them yet at all (DRAWING.md).

## How it is made

| Step | Where |
|---|---|
| The game's functions that draw one thing tell whose turn it is. `tools/lower` adds a call at the start of each | `port/things.txt`, `drawing/things.c` |
| Beside each mesh, its matrices are noted before the camera is multiplied in | `port/drawing/meshes.c`, `drawing/mesh_list.c` |
| Things of this step are found in the one before | `drawing/pairs.c`, `mesh_between.c`, `flat_between.c`, `shadow_between.c` |
| A matrix is taken apart into size, turn and place, and goes its way | `drawing/ways.c` |
| Camera, bones and lights are multiplied together again, in the game's own order of sums | `drawing/mesh_place.c` |
| All of it becomes lists like those of a step, and is drawn like one | `drawing/between.c`, `layers.c` |

- **Turns go as turns.** A bone turns about the point that stays where it is, its joint. The game's bone matrices have their middle at the model's feet; mixing
  their places in a straight line would bend and shorten limbs.
- **The game knows nothing of it.** Its memory is only read, after a step is drawn.

## The clock

The game waits for the TV after it has drawn a step, two refreshes long. In that time the pictures between are shown, and at its end the step's own.

- **A screen of 60 Hz, or a multiple:** its refresh is the clock. **Any other** (144, 165, a changing rate), or `vsync off`: the PC's clock counts, and each
  picture shows the moment at which it will be seen.
- **The game starts with 60,** and vsync on. More only when the player asks for it, and never more than the screen shows.
- **A computer that is too slow** shows fewer pictures, evenly: instead of 120 it shows 60, then each step of the game whole, then every second step, and so on. From
  time to time it tries more again. The game never waits for the graphics card: when that still has two pictures to do, the next is left out (`platform/pace.c`).
- **Too slow** is only what the card or the processor cannot do. When other programs wake the game late, fewer pictures would not help, so nothing changes.
- **In original mode, and with `frame_rate 30`,** each step is one picture, as before.

**There is no delay to pay.** At 30 a finished step waits for the next step's beginning before it is seen. The pictures between use that wait:

| From the step that reads a key to | 30 | 60 | 120 |
|---|---|---|---|
| the first picture in which anything moves | 33 ms | 0 | 0 |
| the picture that shows the step whole | 33 ms | 17 ms | 25 ms |

The screen's own delay comes on top in each case.

## How evenly pictures come

In real time without a window, by the PC's clock, 1,200 steps in the bar on an Apple M4 that other programs kept busy (20 to 90 programs waiting for its 10
processors). Gaps are counted in refreshes of the TV, 16.68 ms, to the nearest half.

| Picture | Asked for | Shown | Gaps | The game's speed |
|---|---|---|---|---|
| 960 by 720 | 60 | 60 a second, 16.71 ms apart, at most 47 | 1.0: 1,624 of 2,404; 0.5 and 1.5: 770 | 100.0 percent |
| 1080p | 60 | 60 a second, 16.70 ms apart, at most 73 | 1.0: 1,506 of 2,407; 0.5 and 1.5: 871 | 100.0 percent |
| 4K at 150 percent, far too much for the card | 60 | every second step, evenly | 3.5 to 4.5: 586 of 604 | 100.0 percent |
| 4K at 200 percent | 60 | every second or third step | 3.5 to 4.5: 224, 5.5 to 6.5: 232, of 474 | 100.0 percent |

The gaps that are half a refresh off come from the system waking the program late. With 95 programs waiting, the runs with heavy pictures lost up to 2.7 percent of
their speed: gaps of up to 430 ms in which the program did not get to run at all. A sample of 15,312 moments of such a run found it waiting for the card in none.

To measure: `--pace STEP`, with `--size` and without `--fast`. **Not measured yet:** a real screen.

## What it costs

The same place with the look Clean, by `--time`; the card was shared with other programs, so its times are high.

| | Processor, a picture | Processor, a whole step of the game with its pictures | Graphics card, a picture |
|---|---|---|---|
| 1080p, 30 | 0.8 ms | 3.2 ms | 3.9 ms |
| 1080p, 60 | 0.8 | 4.7 | 4.1 |
| 1080p, 120 | 0.8 | 7.2 | 4.4 |
| 4K, 30 | 0.9 | 3.3 | 15.6 |
| 4K, 60 | 0.8 | 4.6 | 12.9 |
| 4K, 120 | 0.9 | 7.8 | 13.2 |

A picture may take 16.7 ms at 60 and 8.3 ms at 120. So with this
look this Mac manages 1080p at both. 4K at 60 is tight: with the card shared, pictures came 19.3 ms apart and 23 percent were late. **4K at 120 is too much for
it:** they came 19.1 ms apart. The game kept its speed in both.

## How it was proven

| What | How | Result |
|---|---|---|
| The game is untouched | the whole first scenario at 30, 60 and 120, all 32 MB of its memory compared at seven moments | the same, byte for byte |
| The way ends at the step's own picture | `--check-between`: every number given to the card in 43,262 steps, made by the way of mixing at 1 | 1.9 thousand million numbers, none differs |
| It begins at the step before | the same at 0, for all that is mixed | at most 0.000014 of the largest number apart |
| Original mode, and the original's look at 30 | pictures of five scripts beside those of the program before this work | the same, dot for dot |
| Clean at 30 | the same | up to 4 dots differ by 1 or 2 of 255. As many differ between two runs of the program before: the card's smooth edges do that |
| Nothing flies, flickers or leaves a ghost | `tools/smooth_sweep.py`: all 173,000 pictures of the whole scenario at 120, each against its neighbours; the worst looked at | below |

`tools/port.py test` repeats the first two with the short scripts. The long ones (whole, countdown, dying, below-freezing-point) take an hour, so only
`tools/port.py smooth` plays them. **It has to be run in full before every join that touches drawing, the clock or the settings.**

### What the sweep found

The first scenario, the played part of Below freezing point and the rooms of Hellfire were swept in 16:9: 72,205 steps. In 65 of them something leaves its two ends by more than
8 of 255 in a field of 16 by 16 dots, and in 67 a picture leaves its neighbours by as much. The worst 10 to 26 of each list were looked at: they are quick movement of something bright
or dark, such as a bird's wing, a falling lighter or a wall as the camera turns. Nothing showed beside a camera's width; what the sweep counts there are dark walls and fades.
The faults found:

| Seen | Cause | Now |
|---|---|---|
| A zoom stayed at 30 | a camera that stands still counted as unchanged, though its lens moved | the lens counts too |
| An arm swung up after a cut in a scene | the bodies were mixed over the cut | nothing is mixed over a cut |
| Black wedges over the whole picture | a shadow's solid went behind the camera halfway | it stays where the step has it |
| A dim coloured flash between two black steps, as four scenes began | a black cover went at once, and the ground under it was mixed from its old colour to black | covers and grounds are mixed together or not at all |

Each has a test, in `tests/moves_test.c` or `tests/between_test.c`.

**A dark strip in the step's own picture,** at 30 as well, was ours too, and older than this work. The original has none at the same moment: ten steps of the covered walk
behind the mall agree with it, 0.2 of 255 apart on average. At every size but the PS2's own, plain shapes that reach across the whole picture were drawn
out to its border. That is right for a fade, which is an upright box; a shadow's face close to the camera had its slanting corners pulled there as well. Only
upright boxes are drawn out now (`drawing/shapes.c`, tested in `tests/drawing_test.c`).
