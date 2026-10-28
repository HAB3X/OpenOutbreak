# Outbreak Studio: what you can do

**Build** (the first view) is Studio's own live 3D drawing of the level, lit and fogged as the game lights its rooms; no pictures or video of the game are shown in place of it (the game runs only when you press Play or Test). It is the whole editor in one place: fly with W A S D and right-drag, click anything to pick it, drag it (arrows slide it along x or z, the green arrow lifts, the ring turns, the diamond resizes; Ctrl+D copies, Del removes), and put props down from the **Library** (B) or the **Add** menu. **Rooms** (top left) and **This room** (rules, clearing the room) open the side lists, which stay out of the way until asked for. The **?** button repeats the tour; the arrow beside undo lists every step.

Start it with `./studio.sh` (File 2, scenario 40 opens first; the scenario menu at the top switches). **Camera views** shows the room as the player sees it: through the room's own fixed cameras, with the game's baked light (step through a room's cameras with the arrows, or `,` and `.`; picking something switches to a camera that shows it). **Plan** (from above) is for overview and awkward spots.

| You want to | Do this | Checked in the game |
|---|---|---|
| Put down a door, exit, item, enemy, camera, examine spot, ladder, zone | **Add** (bottom), click on the floor | yes |
| Set where the player starts | Add > Player start | yes |
| Change an enemy's health, kind, difficulty; remove one | click it; the trash button removes it | yes |
| Change what an item is and how many | click it | yes |
| Block people with walls | Add > Wall (two clicks per wall; the tick shows the open side) | yes |
| Make a raised or lowered place to stand | Add > Floor (two corners), set its height | yes (the player's height follows) |
| Move, turn, stretch, hide or **copy** the room's own objects (more scenery) | **Objects** tool, click one, the copy button in its panel | yes (copies of the zoo sign drew beside the original) |
| Start a level, a door that opens on a spot (measured in both games: the door's lock value reads 201 at the start, 65535 once someone has stood on the spot, and stays), a door that opens with an item (the item half not yet checked in the game), a group of enemies | **Add > Ready-made pieces** (Start a level here empties the room and lays a floor round the player start; the door piece needs a door picked first, then a click on the spot) | rules measured one by one; the combination not yet run in the game |
| Find a table, shelf, chair or any prop and place it | **Library** (bottom bar, or `B`): scroll the pictures of every object in the scenario, filter by size or room, click one, then click in the room as often as you like (it snaps to the grid and to the sides of what stands nearby; R turns it); Esc stops. Names are given by looking: File 1's first scenario and File 2's 40, 15, 20 and 26 have them for the recognisable props (the rest show as unnamed shapes); the Test button (T) starts the game in the room you're in | yes (File 1 bar: four bar stools added at 3x size stood on the floor with their pictures, no crash) |
| Put down a Resident Evil 4 object (crates, barrels, pots, lanterns, the armour, doors, windows: 114) | **Library > Resident Evil 4**: pick one, then click in the room as with the scenario's own. Its textures become new pictures of the scenario when you build. Doors and windows are used as in RE4: the action key beside a door opens it, and the action key facing a window within a metre of it jumps over its sill, and holding the action key against a shelf, box, the armour or a statue pushes it until it meets a wall; a crank is turned with the action key (pressed fast, faster) and, once turned all the way, sets the flag you give it in the inspector, for the room's Rules; a floor switch (r212's plates) is pressed while someone or a pushed shelf or statue stands on it, and once every floor switch of the room with the same flag is pressed together, that flag is set for good; a lever (Switch) is pulled down and pushed up with the action key, its flag set while it's down, or set for good with "Springs back" (the men play Leon's own motions and the women Ada's; a window is put 100 cm over the floor you click). Needs the RE4 disc (USA) named in `local.json` as `"re4"` | yes (File 1 bar: a barrel placed in the Studio was drawn in the game where it was put, textured; the build put five others there too, the armour's five textures among them) |
| Bring in your own model (.obj) and paint a picture with your own image | **Add > Your own model**, then pick/paint a picture in the panel; the room's pictures are shared by everything that uses them | yes (a textured cube; every picture of a room repainted) |
| Make a puzzle | click the room's empty space: **Rules**: set a flag, lock a door, set an examine message, show/hide an object, set a counter; each can be always, only if a flag is on/off, while someone is inside one of the room's **script zones** (Add > Script zone, for a flag), or once an **item is taken** (its pickup trigger's flag) | yes in both games (zone -> flag -> counter measured) |
| Choose where the game begins | click a room > **Begin the game here** | yes (File 2's zoo; the other File 2 scenarios use the same records) |
| Start a level of your own in a room slot | click the room > **Clear this room**: no objects, enemies, items, walls or ground (doors stay); then **Add > Floor**, **Add > Wall**, **Add > Your own model** | yes (a cleared zoo room with a floor laid ran, the player walked on it) |
| Move, turn, resize with handles | select a thing in Build or Camera views: the green arrow lifts it, the yellow ring turns an object, the blue diamond resizes it; arrow keys nudge, R turns, `-` `=` resize | lift checked by script only |
| Look around freely | **Build** tab, or press W A S D / right-drag in Camera views. You fly through the level: Q E down and up, Shift fast, the wheel forward and back. The room you are in (the one whose floor is nearest below you) is drawn and is the room you edit; fly through a door and the next room takes over. (The game holds one room at a time and each room carries its own copies of the buildings around it, so drawing them together made them fight; Plan shows every room) | yes (File 1 bar) |
| Try it | **Play** (from the start, or from this room); **Save the patch file** keeps the result |  |

Everything is undoable (⌘Z) and saved as you go (`work/studio/`).

## What it can't do yet (measured, not guessed)

- **Pictures are the room's own pictures repainted** (the same size and number of colours), not new ones added; the pictures of a room are mostly atlases.
- **Start room** only where the scenario's event file has the opening start records (File 2's scenarios 15, 20, 21, 22, 23, 26, 27, 29, 30 and 40; File 1's start isn't in them, so File 1 has no start choice).
- **New room numbers**: a room can be cleared and built in, but a room with a number the scenario does not have is not built (the game stores its room index ahead of the room data).


## Bringing things from other levels

- **Library → level picker** (top of the Library): any scenario of either game. Its rooms load (a few seconds each the first time), their objects show as
  usual, and the one you put down brings its pictures into this scenario when you Play or Build.
- **Library → Enemies**: every enemy model on the disc. Any kind can be put in any scenario: the new enemy takes its kind's own settings from a scenario
  that has one. Kinds that wait in their own scenarios (the dogs) wait here too. Kinds marked "events only" never stand in a level, so they can't be made.
- **Library → Enemies, after Outbreak's: Resident Evil 4's** (File 1, with your RE4 disc named in local.json): RE4's Ganados, each kind once, Dr
  Salvador, and the village Ganado with each of the village's weapons (a pitchfork, a hatchet, a sickle, a bucket, a torch, some
  dynamite: it swings, thrusts or burns with it, throws the hatchet, sickle, bucket and dynamite, and drops it when it falls). One goes down as a zombie with that body and RE4's Ganado for a brain. Any zombie's inspector has **Body and brain**: its own model or an
  RE4 body, Outbreak's zombie or RE4's Ganado for a brain, and on Outbreak's brain whether it dies as RE4's Ganados do. The build gives each different
  choice a zombie class nobody else uses (one with a model slot of its own: the classes the game shares a model between can't carry one), makes the RE4
  body into that class's model, and writes the brains and RE4's motions to the RE4 pack folder (~/Library/Application Support/Biohazard Outbreak
  Launcher/Packs/re4, or $BH_RE4_PACK), where the game reads them; the build's report names each class. Measured in the bar: an em10 villager and a
  zombie of the bar's own given the Ganado's brain both came in with the others, walked at Kevin and grabbed and held him as RE4's Ganados do. In the
  editor an RE4 body is still drawn as its class's zombie. tools/bh_enemy_brains.py has the details.
- **RE4's wooden boxes and barrels** (Library > Resident Evil 4) break as RE4's do: shots and the knife, no kick. The build makes
  each an enemy where you put it.
  - Shoot a barrel ready forward (R2 / Q): the aim never picks one.
  - A wooden box is lower than ready-forward shots fly. The aim picks one only when there's no enemy to aim at, and the
    partners leave boxes (and the snakes in them) alone.
  - A snake put in a box (an enemy with the Snake body and RE4 set 0, at the box's place) springs out when the box breaks.
  - Each may drop an RE4 item (the object's "item": RE4's item id and count; 0x1001 RE4's random drop by what the player is
    short of, 0x1002 the same but never nothing). It's laid where the box stood. Money and the grenades aren't dropped yet.
- **Crow**, **Bat** and **Snake** are among the Resident Evil 4 bodies too (File 1), each with its own brain.
  - A crow takes off when the player comes near and circles high over him. It belongs outdoors: Outbreak's rooms have no
    ceilings, so indoors it flies up through the roof.
  - Bats fly about him and come back while others live.
  - A snake waits in its box (RE4's set 0, the default) and springs out to bite once the box is opened. Until RE4's breakable
    crates exist, nothing opens it but its RE4 flag 1, which opens it from the start: without it the snake waits for good.
    Any other set (say 2) makes it a free snake.
  - The set and flag are the enemy edit's re4_set and re4_flag.
- **The Spider** (RE4's small crawling spider, two colours: types 0 and 1) crawls about the floor, or with RE4 set 1 on the wall it
  faces. Walking over it squashes it, and any hit kills it.
- **The Cow** (RE4's village cattle, two hides: types 0 and 1) stands chewing and lowing. Hurt it enough and it butts whoever
  stands by its head.
- **The Armadura** (RE4's suit of armour with a Plaga in it) is among the Resident Evil 4 bodies (File 1): types 0 and 1 the light
  armour, 2 and 3 the dark one (1 and 3 with the second weapon). It swings and kicks; shoot its head and the Plaga bursts out
  (the light armour's spits and bites, the dark one's bites the player's head off). RE4 set 1 makes it stand still as armour
  until its RE4 flag 1.
- **The Novistador** (RE4's camouflaged insect) is among the Resident Evil 4 bodies (File 1), with its own brain.
  - It's unseen while it stalks, but for a glimpse now and then, and shows itself to attack.
  - It slashes, spits poison, leaps to knock the player down or onto his face (mash to tear it off), and bites his head
    off when he's weak.
  - It climbs walls, walks the ceiling and drops onto the player. A room's ceiling comes from its model where the camera sees
    it; where the model has none, give the room a "ceiling" height (in the room's units: the bar's is about 360 over its
    floor), or it finds no ceiling there.
  - RE4 set 3 starts it hunting already, set 2 hangs it from the ceiling over its place until the player comes near, set 5
    walks it along walls and ceilings for good (RE4's own test); any other set waits crouched until it finds him.
  - The winged one is the body "Novistador" type 4 (em2d:4) with RE4 set 1: it flies, dives onto the player and goes down at
    one shot.
- **The Colmillos** (RE4's wolf-dogs) are among the Resident Evil 4 bodies (File 1).
  - The brain comes with the body: it hunts, leaps onto the player, bites while he mashes, and lashes with its parasites, the
    parasites not drawn yet.
  - Measured in the bar: three dogs hunted Kevin, bit him and killed him.
