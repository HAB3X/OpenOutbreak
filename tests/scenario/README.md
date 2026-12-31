# The scenarios, played by scripts

`python3 -I tools/port.py scenario whole` plays the first scenario on foot, from the menus to its end and the save. It says PASS, or after which
moment it stopped and why. Without a name every script here is played.

Each script is played twice with the same presses: by the port and by the original (`tests/original`). At each `state NAME` both write down
where the game stands, and every digit must be the same: characters, enemies, items, the virus gauge, the room, the random numbers. Pictures and
the saved game are compared as well.

| Script | What it plays |
| --- | --- |
| `whole.txt` | bar, roofs, street, canal, detonator, results, save |
| `bar.txt` | both toilets, the fight in the bar, bites, a herb, the pause menu |
| `dying.txt` | nothing done against the zombies |
| `countdown.txt` | the three minutes on the roof run out |
| `rooms.txt` | the 17 rooms behind a door, by the game's own change of room |
| `very-hard.txt` | the same rooms on VERY HARD, ten seconds in each |
| `mark.txt` | Mark's own handgun, and his guard with both arms |
| `jim.txt` | Jim's coin |
| `george.txt` | George mixes a capsule from a green herb |
| `david.txt` | David throws a wrench |
| `alyssa.txt` | Alyssa picks the lock on the roof |
| `cindy.txt` | Cindy, hurt, uses a herb out of her herb case |
| `yoko.txt` | Yoko's knapsack |
| `stick.txt` | the left stick all round the circle |
| `below-freezing-point.txt` | the second scenario, from the menus to the save |
| `below-freezing-point-very-hard.txt` | its opening and three rooms on VERY HARD, with made-up presses |
| `the-hive.txt` | the third scenario, from the menus to the save |
| `close-to-the-g-mutant.txt` | the last enemy of Below Freezing Point, and the small ones that cling, with Kevin too close |
| `close-to-the-leech-man.txt` | how The Hive's leech man strikes, holds and throws |
| `close-to-the-queen-leech.txt` | how The Hive's queen leech spits, calls the rusted rods down, and strikes |
| `hellfire.txt` | the burning hotel: ledge, safe, switchboard, jewel, the Suspended, results, save |
| `suspended.txt` | the Suspended with Kevin too close: how it holds, throws and strikes |
| `decisions-decisions.txt` | the university: clock, cords, stuffed deer, lift, exhaust tower, storage rooms, the machine for Daylight, Thanatos four times, results, save |
| `file2/flashback.txt` | File 2's hospital in the woods: cabin, forest, axe man, three parts of the plant, the giant plant, results, save |

The original needs about 15 minutes for `whole.txt` and 6 each for `countdown.txt` and `dying.txt`. The full test (`tools/port.py test`)
plays those three in the port, and compares them only when the original's answers are there; otherwise it says NOT COMPARED. Its answers are kept in `build/scenario/original` until the script or that program changes;
the port takes a quarter of a minute.

**What is lined up.** Movies last as long as their own headers say, because the original's outside run plays them too slowly
(`tests/original/movie_clock.cpp`). A save's head holds the time it was made, so its time and its sum are left out.

**The leech man's second.** The game counts its program frames from the start, and a leech man is heard at every 30th (`game/sound/sound.c`).
Each sound takes four random numbers, so everything that takes one after him hangs on that count. A film ends by the screen's refreshes, and
loading uses up a different number of those on each side, as it does from console to console. After a film in the middle of play the two counts
can be a frame apart, and that is no fault of the port.

- `the-hive.txt` puts the count to the same number on both sides after the film with the doctor. Up to there the count is the game's own, so a real
  difference before the film still shows. Its later films need no such order: it is equal to the save without. A loading between two rooms has
  not parted the counts yet: they stayed level through the four rooms before the film.
- `bar.txt`, `below-freezing-point.txt`, `close-to-the-g-mutant.txt`, `close-to-the-queen-leech.txt`, `countdown.txt`, `dying.txt`,
  `very-hard.txt` and `whole.txt` pass films in play too. They do not agree by luck: nothing else in File 1's play goes by that count, and no
  leech man is there.
- `close-to-the-leech-man.txt` has him, but passes no film once play has begun.
- A new script needs the same order after each film in play once a leech man can be near, in Decisions, decisions as well. Without him it needs none.

**What is helped.** `george.txt` starts beside the herb, `cindy.txt` is hurt by order, and `alyssa.txt` has the roof to herself. `countdown.txt`, `very-hard.txt` and `file2/flashback.txt` fill our character's health up, and say so. `whole.txt` does not. It lives by where each
zombie stands: a change that moves one of them by a step can end it in the last street, and then it needs a new way there, not a mended port.
Whether the port is at fault shows in the comparison, which stops being equal before that.

**To find a new way:** the order `branch` (`tests/scripts/README.md`) keeps the port at a place and lets a copy try orders from there.
