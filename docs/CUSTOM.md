# Custom difficulty and cheats

CUSTOM stands below the game's own difficulties, and as the row Rules when you host a room. A base difficulty of the game's stays underneath. What you do not change is the
game as it was. A set of rules can be kept under a name. A suspended game keeps its rules.

| Group | Rule | What it changes |
|---|---|---|
| Enemies | Health | How much an enemy can take |
| Enemies | Damage | What their hits and bites do |
| Enemies | Number | How many zombies there are, from a quarter to twice as many |
| Enemies | Return | How soon beaten ones are back: as in the game, sooner, or never |
| Enemies | Hunted | One follows you from room to room. Only when you play offline |
| Supplies | Ammunition | How many rounds lie about |
| Supplies | Healing | What herbs and medicine give back |
| Supplies | Pockets | How much everybody can carry |
| Supplies | Map | Off: nobody has one |
| Player | Infection | How fast the virus rises |
| Player | One Life | Who goes down does not get up again |
| Player | Partner Health | How much your partners can take |
| Scenario | Time Limits | How long a countdown lasts |
| Scenario | Friendly Fire | Shots and blows hurt partners too |
| Scenario | Cheats | A key opens them in play. No points and no unlocks then |
| Randomizer | Item Shuffle | Weapons, ammunition and medicine change places |
| Randomizer | Enemy Shuffle | Who waits where |
| Randomizer | Code | One to six letters and digits. The same code deals the same game to everybody who types it |

- Results count as the base difficulty. The game does the same with its own Infinity.
- In a room the host's rules hold for everybody. At servers of the consoles there are none.
- Original Mode has none of this.

## Randomizer

Turn a shuffle on and a code of four signs is there. Left and Right deal another, Enter writes one.

- **Items.** Keys, files, tools and all that belongs to the scenario alone stay where they are, so the way through it stays open. What leans on a wall stays too.
- **Enemies.** Zombies, dogs, lickers and hunters that stand in their room from the beginning change places. Bosses stay, and so do those that a scene moves, that follow you, or that
  come in through a window.
- Nothing is added or lost: it is the scenario's own list in another order. It goes together with all other rules, and online with the host's code.

## Daily Challenge

At SCENARIO SELECT the key C opens it (X on an Xbox controller). One scenario, one character with two partners, one difficulty, three rules and one code, for
everybody on that day. They follow from the date of your computer; no server is asked. Results count as with any other rules.

## Cheats

Switch Cheats on under Scenario. In play the key left of 1 opens them; [CONTROLS.md](CONTROLS.md) says how to change it. Then a scenario brings no points, no records and no
unlocks. They are for playing offline.

Pick one from the list, or type its code. Capitals and spaces do not matter, and a part of a name is enough when only one thing fits. Tab completes a code, and Up on the first
row brings back what you typed before.

| Group | Cheat | Code | What it does |
|---|---|---|---|
| Player | God Mode | `god` | Nothing can hurt you |
| Player | Full Health | `heal` | Heals you, and stops bleeding and poison |
| Player | No Virus | `novirus` | Your infection stays at zero |
| Player | One-Hit Kills | `onehit` | Every hit kills an enemy |
| Player | Invisible to Enemies | `invisible` | Enemies do not notice you |
| Player | Walk Through Walls | `noclip` | Walls and things do not stop you |
| Items | Give Item | `give` | Into your pockets, or on the floor when they are full. `give shotgun shells 20` |
| Items | Put on Floor | `drop` | In front of you. `drop all weapons` |
| Items | Never Out of Ammo | `ammo` | Shots use up no rounds |
| Items | Weapons Don't Break | `nobreak` | Pipes, bats and the like last forever |
| Items | Fill Ammo | `fill` | All you carry is full again |
| Items | Clear Items | `clear items` | Takes away what cheats put on the floor |
| Enemies | Spawn | `spawn` | Any enemy of this game. Add a number for more, like zombie 3. `spawn zombie 3` |
| Enemies | Spawn Friend | `friend` | An enemy that fights for you. `friend thanatos` |
| Enemies | Spawn on Its Own | `stray` | An enemy that minds nobody. `stray zombie 3` |
| Enemies | Kill All Here | `kill all` | Every enemy in this room |
| Enemies | Freeze | `freeze` | Enemies stand still |
| Partners | Spawn Person | `person` | A special character stands by. `person hunk` |
| Partners | Heal All | `heal all` | You and your partners |
| Partners | Make Them Invincible | `god partners` | Nothing can hurt your partners |
| Go To | Bring Everyone Here | `bring all` | Partners in this room come to you |
| Go To | Room or Partner | `goto` | A room of this scenario, or a partner in this room. `goto cindy` |
| World | Stop the Clock | `stop clock` | Countdowns stand still |
| World | Add Minutes | `time` | To a countdown that runs. `time 5` |

### Spawn: what an enemy needs

`spawn` takes every enemy of the game that is played, in all its scenarios (`port/play/cheat_enemies.c`, `port/play/foreign_enemies.c`).

| What | Where the game has it | For an enemy the scenario has not |
|---|---|---|
| Its program | in the game's program, for all kinds at once | nothing to do |
| Its row: health, sight, speed, habits | the scenario's list, `sgl_eNNN.emd`, read as the scenario begins | the plainest row of that kind in all lists of the disc (`platform/enemy_lists.c`) |
| Model and pictures | `romdata.afs`, for all kinds. Zombies, hunters, leech men, tyrants and Thanatos copy a shared one, which a room change loads | the shared one is loaded first; the next room change lets go of it |
| Movements | the same. The game has six places for them, one for each kind in the room | 24 more places |
| Sounds | one bank for the room, of at most four kinds | made again, with the four kinds that came last |

Nine monsters that are whole on the disc but in no scenario can be had too (`left_out` in `platform/enemy_lists.c`). The first dog and, in File 2, the second
alligator do what their kinds do. The rest have no program in this game: they stand there, play their first movement and cannot be hurt.

Not in the list: Neptune, who is nowhere without water, and the last enemy of End of the Road, which sends out parts that only its scenario has.
Spawn stops at 30 enemies in a room; more bones and a second store of memory (`port/library/more_bones.c`, `more_memory.c`) hold their models.

A friend and one who minds nobody (`port/play/cheat_sides.c`) take their step while nobody else counts as being in the room. For a friend the nearest enemy
stands in the player's place, so that each kind goes for him with its own code.

The game reads these files only while a room loads. In play its work memory also holds what the pages show, so that is kept aside while files are read.
