# Light

The game's lamps, colours and darkness stay. What changes is how finely their light is worked out, and what a flash does to the room. Every part is a setting of its own
([SETTINGS.md](SETTINGS.md)); with all of them off the picture is drawn by the same shaders as before.

## What the game does

| Light | Where it is kept | On what | How |
|---|---|---|---|
| The room's lamps, on the room | painted into the corners of its meshes | the room | never changes |
| The room's lamps, on bodies | up to 64 records, `D_007123A0`, kind 1 | characters, enemies, things | the two strongest at the body's middle, worked out at the corners |
| Flashes and flames | the same records, kind 0; most also in 64 records for the room, `D_007131A0` | bodies; the room | the strongest one for each group of the room's parts, at the corners |
| A scene's lights | both, kinds 2 and 3 | both | the same |

So the list for the room never has a painted lamp in it, and nothing is lit twice. This was read in the game's code and seen in play, in the bar and in the rooms of Hellfire.

A shot's flash lasts two steps. Its reach is 4.7 metres in the first and 1.8 in the second.

## `lighting = enhanced`

- **Each dot of a body is lit by itself** (`shaders/mesh_lamps.*`), by the game's own formula.
- **All lamps count** that the game would choose from (`drawing/lamps.c`), not two. So nothing jumps when their order changes, or when a shot takes a lamp's place.
- A lamp comes and goes over the last 3 percent of its distance. The game switches it.

## `dynamic_lights = low` or `high`

- **The painted light stays as it is.** Each flash in the part's group is added for each dot.
- **Strength:** half the game's full strength at 3/7 of the flash's range, a tenth at its range, more than the game's close by. That is the square of the distance. Nothing gets more than
  1.35 times the colour of its texture.
- **Low and high** also light bodies this way while a flash shines.
- **High: shadows** (`drawing/flash_shadows.c`). The flash looks at all that is solid in six directions; what it sees is kept as distances, 512 by 512 dots each. From that comes a picture of
  the shadows as the camera sees them, at half size, only of what is visible. The flash is as large as a hand, so an edge is softer the further it falls. One flash at a time throws
  shadows, the strongest.
- **Darker than the PS2 further off.** The game brightens the whole room at a shot; here the parts far from the flash and the shadows stay nearly as they are without one. No dot gets
  darker than without a flash.
- What is nearer to the flash than 45 centimetres throws none: it is the gun and the hand.
- **At 60 and 120** a flash is there at once, and fades on the way to the next step. For that it stays in the list a step longer, without strength.

## On Vulkan

**A shader with lamps discards a dot last,** after it has read everything. Mesa's software driver (26.2.4, on an ARM processor) works on four dots at once. In `mesh_lamps.glsl` with the
discard before the lamps, it went on to read the lamps when all four were gone, through a null pointer, and the program ended. The same shader with only the discard moved to the end runs.
Vulkan's checker has nothing to say about either. Shorter shaders with an early discard do not end the program, so what else it takes is not known.

## Limits

- Parts of a room without directions in their data get no light: 1 to 10 of 120 to 250 in a room, among them glass and glows.
- Shadows come only from what the game draws in this step. A wall behind the camera that it leaves out throws none.

## What it costs

On an Apple M4, the graphics card's time for a picture in the steps of a shot in the bar, each run alone: average and slowest, in ms.

| | 1080p | 4K |
|---|---|---|
| Clean | 7.9, 11.1 | 12.4, 14.2 |
| low | 5.1, 6.7 | 18.0, 23.3 |
| high | 6.3, 9.1 | 21.3, 28.4 |

The numbers move by some ms from run to run: Clean cannot really cost more than low. At all other times only `lighting` is at work, for which no cost could be measured.
Looking for shadows was nearly all of `high` (35 and 62 at 1080p) until it had its own picture.
