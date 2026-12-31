# Scripts that play the game

A script is a text file, one order a line. The same reader (`platform/script.c`) plays the port and, in the tests, the original.

```
python3 -I tools/port.py play tests/scripts/start-up.txt      # the port alone; pictures go to build/pictures/
```

| Order | What it does |
|---|---|
| `wait 90D1C0=201` | goes on when the 4 bytes at this address of the game's memory have this value, both in hexadecimal. Several with commas, no spaces. `90D1C0&FF=1` looks only at the lowest byte |
| `set 301D80=1` | puts a value there, written the same way: to open what a saved game would |
| `steps 10` | lets 10 game steps pass (30 a second) |
| `press start` | presses a button for 3 steps, or `press down 1` for 1. Two at once: `press l1+cross` |
| `hold r1` | holds a button from now on, whatever else is pressed; `release` lets it go |
| `stick 0 -1 30` | pushes the left stick for 30 steps: across and down, each from -1 to 1 |
| `walk 8600 13120 40` | steers our character to this place of the room (x and z) until it is within 40. After 900 steps the script fails |
| `push 9350 13200 10` | steers towards a place for 10 steps, though a wall or a door is in the way |
| `chance 7 9000` | presses made up from the number 7, for 9,000 steps. The same number gives the same presses |
| `state knife` | writes down where the game stands: characters, enemies, items, random numbers (`platform/script_state.c`) |
| `memory knife` | writes all of the game's memory to `knife.bin`, in the folder of the pictures |
| `branch /path/way.txt` | only in the port, without pictures: stays here, and has a copy of the program play `way.txt` from here, again each time that file changes. For finding the way without starting at the menus each time |
| `picture main-menu` | keeps the picture of the step just finished, the one whose state a `wait` before it saw |
| `setting edges msaa4` | changes how the port draws from here on (docs/PICTURE.md). The original leaves it out |
| `look 90 -10` | turns the player's own camera so many degrees to the right and down. The original leaves it out |
| `keep 477314&FFFF=8FC` | writes this again at every step from here on; `keep` alone ends it. For scripts that help a character, and say so |
| `meet armed` | only in a match (`tools/two_players.py`): waits until the scripts of all its players have come to a line of this name |
| `film fight 120` | from here on writes every picture that a screen with 120 refreshes a second would show to `fight.ppms`: one PPM after another. `film end` ends it. The original leaves it out |
| `stall` | from here on this step of the game does not end. In a match it is left after 5 seconds, and the game goes back to its menus |
| `stray` | has a function of the game use memory that is not there. In a match the step is left as after `stall` |
| `follow` | the script does not end with its last line: lines that are added to the file while it plays are obeyed too. For finding a way |
| `struggle` | from here on our character shakes off whoever holds him, and the script goes on after it |
| `skip-scenes` | from here on START is pressed whenever a scene of the game plays, and the script goes on after it. Not for comparisons with the original |
| `hide-movie` | leaves movies out of the picture from here on. The original's run plays them too slowly for the same picture to come at the same step |
| `# ...` | a remark |

Buttons: `select start up down left right cross circle square triangle l1 l2 l3 r1 r2 r3`.

The scripts in `tests/scenario/` play the first scenario; `python3 -I tools/port.py scenario` compares their states with the original's, digit by
digit.

**Wait for the game's own records, not for steps:** the two programs do not load files in the same time. A script that never comes to its end
fails its test.

Sounds are compared as well: every request, and each sound that is heard alone. `voices.txt` is there
for them.
