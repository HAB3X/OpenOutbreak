# File 2 in the port

How File 2 differs from File 1 for the port, how one code base serves both, and how far File 2 is. Written 30 December 2026.

**In short:** File 2 has the same engine and the same kinds of program, at other addresses. All its 7,821 functions that the port compiles have C. It is built as a
program of its own and plays its first scenario, Wild Things, from the menus to the save. There its state is the original's.

## Where it stands

| Part | State | Compared with the original |
|---|---|---|
| Start-up: the memory card's check, three notices, the opening film, the title | plays; START ends the film | 9 pictures, and the memory at 2 moments |
| Menus from NEW GAME to the difficulty | play | 5 pictures |
| Wild Things, the first room: the scene, then Kevin walks to a green herb and takes it | plays | the state at 6 moments, 804 lines, digit by digit; 4 pictures |
| Underbelly with Kevin, from the menus to the save. His health is set back in the fights | plays (`tests/scenario/file2/underbelly.txt`) | the state at 27 moments, 4,261 lines, digit by digit, and the saved files but for the time; no pictures |
| Desperate Times with Kevin, from the menus to the save: 27:46, two of three survive. His health is set back often | plays (`tests/scenario/file2/desperate-times.txt`) | the state at 28 moments, 4,469 lines, digit by digit, and the six saved files but for the time; no pictures |
| Sound | asked for: music, speech, effects | the 84 requests of the start-up are the same, in the same order; what is heard was not compared |
| Wild Things whole, with Kevin on NORMAL: 21 minutes, all animals, the escape, the results, the save | plays | the state at 91 moments, 11,435 lines, digit by digit; the 6 saved files are the same but for the time |
| The training ground with Kevin, seven minutes, all its lessons, and back to the scenarios | plays | the state at 39 moments, 890 lines, digit by digit. It has no results and no save |
| Flashback, from the menus to the save, with Kevin on normal | plays | the state at 89 moments, 12,872 lines, digit by digit; the six saved files |
| End of the Road, from the menus to the save by the helicopter, with Kevin on normal. His health is filled up once, before a mine | plays | the state at 104 moments, 21,826 lines, digit by digit; the six saved files |
| The short modes with Kevin on NORMAL, from the menus to the save: Elimination 1, 2 and 3, Showdown 1, 2 and 3 | play; the scripts take the health of most enemies by order, and set the marks that the COLLECTION's shop sets. In Showdown 3 they also give Kevin his health and rounds back | the state at 58 moments, 6,137 lines, digit by digit |
| Buying Elimination 1 in the COLLECTION with points, saving, and starting it | works; points and the offer were given by order | not compared |
| The other scenarios, characters and difficulties | not in this list | |
| Our own menus: PAUSE, OPTIONS with all its pages, EXIT, Skip Intro, Original Mode; key signs and English words in the pictures of the menus | as in File 1 | in original mode the disc's own come |
| The mouse and keys in the menus before a scenario, the inventory, the map and the files | as in File 1; `tests/events/file2/` plays them | |
| The mouse in the collection, with the wheel to make a picture larger, and in the character log | as in File 1 | |
| English | all lines of the disc, in `english/file2/` ([ENGLISH.md](ENGLISH.md)). Seen on the screen: start-up, menus, the first rooms of Wild Things and of the training, inventory, map, a file, spoken lines, the collection, the character log, saving, the captions of a scene. Not yet: the results, the names while a door loads | |
| DATA CONVERT: what is unlocked in one game's collection, taken over into the other | both ways. File 1's save is found in `file1/saves` beside `file2/saves` and can only be read; before the one write into it all of File 1's saves are copied into `file1/backups` (`platform/card_folder.c`) | |
| A wide picture | decided for 238 cameras of Wild Things, 141 of Underbelly, 135 of Desperate Times, 59 of the training ground, 307 of the short modes, all 112 views of the way through Flashback, and all 156 of the way through End of the Road ([ROOMS.md](ROOMS.md)); all others stay in 4:3 until they are | |
| NETWORK PLAY: rooms of our own, for two to four players | the pages of File 1 with File 2's eleven scenarios, and a match through a server that speaks the Japanese way. Wild Things was started by two and by four, all the other big ones, Elimination 1 and Showdown 1 by two, each up to the first room ([ONLINE.md](ONLINE.md)) | the original's match was never seen beside it |

**Pictures:** those of the title and the menus are at most 6 of 255 off, 0.08 on average. Of the four in play 9 to 22 of 229,376 dots are further off than that. All were traced: they
lie at edges (`tools/pictures.py`). The average is 0.27 to 0.52, nearly all of it 1 or 2 of 255, most in red. Three are over the usual limit of 0.4 and have limits of their own, with the reason, in
`tools/pictures.py`.

**Mended for both games:** the turning item in the inventory showed its far side through its near one. The menu's own lists switch the depth test off, and the game's clearing of the
screen switches it on again. Ours did not (`Sprite2D_FillScreenRect` in `port/drawing/sprites.c`).

**Mended for both games, found in Wild Things:** a small whole number that a function is given is now cut to size by the function itself, as on the PS2 (`tools/lower/lower.cpp`).
Before, a kick could throw a character out of the room.

**How the whole of Wild Things is compared:** `python3 -I tools/port.py --game 2 scenario wild-things-whole`. The original needs about a quarter of an hour for it, and only with the old
port's fast copy (`OLD_PORT` names its folder). The script helps itself once: it sets the elephant's health to 2,000 just before the last blow, in both programs.

**Mended for File 2 alone:** names that are addresses, such as `D_00720238`, had the address of the network programs, which load into the same place as the game's program and are never there
with it (`tools/gamecode.py`). And whoever touched several walls at once was pushed as in File 1, though File 2 finds something else on the stack there (`port/corrections.tsv`).
The same was so for the partners' choice of a door: File 1's answer sent a partner of Wild Things another way.

**Numbers that were never set:** where the game's C uses one, the original has what the processor's register or the stack held. File 2's machine code was read at every such place of
`port/corrections.tsv` that both games share, and at the five in its own C. Where it differs from File 1 the row is marked `[1]` or `[2]`. Of the five, three have a row now
(`step` in `licker_take_hit_f2.c` and `enemy_hit_answers_f2.c`, `started` in `thanatos_walk_steps_f2.c`). Two do no harm: `d` in `enemy_target_checks_f2.c` is only missing for a kind
of character that nobody asks about, and `m` in `player_28_f2.c` only for enemies other than the two that call it.

`python3 -I tools/port.py --game 2 test mac-arm64` makes these comparisons again. The scripts are in `tests/scripts/file2/` and `tests/scenario/file2/`.

## Its programs

The boot program is `SLPM_656.92`. The others have numbers for names, in the folder `BIN`. No program has C++ constructors, as in File 1.

| Program | File 1: file, address | File 2: file, address |
|---|---|---|
| submain | `PROG/SUBMAIN.BIN`, 00340000 | `BIN/0.DAT`, 00343000 |
| demo, game, netwk | `PROG/DEMO.BIN` and so on, 00540000 | `BIN/1.DAT`, `2.DAT`, `3.DAT`, 00543000 |
| netdnas, nethttp | 006C0000 | `BIN/4.DAT`, `5.DAT`, 006AF000 |
| insdnas (installs the disc check) | none | `BIN/6.DAT`, 006AF000 |
| single, netaq | 00820000 | `BIN/8.DAT`, `9.DAT`, 007D2000 |

Inside its first 32 bytes each file names itself (`submain.bin`), so the port recognises them in the same way.
File 2 has two big archives, `NETBIO00.DAT` and `NETBIO01.DAT`, and five more, `BIN/01.DAT` to `05.DAT`. File 1 has `NETBIO02.DAT` for its movies.

## Its functions

The five offline programs. Sony's, CRI's and the other libraries are left out: 3,577 functions of main, which our side answers for as in File 1.
"The same C" compares the text after the version switches have been settled. The records behind it can still be larger in File 2; the compiler takes care of that.

| Program | Functions | The same C as File 1 | File 1's name, other C | Only File 2's name |
|---|---|---|---|---|
| main | 1,712 | 1,375 | 123 | 214 |
| submain | 190 | 117 | 26 | 47 |
| demo | 311 | 28 | 22 | 261 |
| game | 5,261 | 1,699 | 1,206 | 2,355 |
| single | 347 | 237 | 74 | 36 |
| All | 7,821 | 3,456 | 1,451 | 2,913 |

A function with only a File 2 name is not always new: some do what one of File 1's does. The title and its menus (demo) differ most.
One function of game, `Zone_PlaceActorAtLift`, is in none of the columns: it is there in C, in an old form that the count does not read.

## What the port adds, and whether it fits

Counted before any code was written.

| List | Rows | Fits as it is | To be checked: File 2's function is written differently | File 2's list lacks the name |
|---|---|---|---|---|
| `replaced.tsv` | 129 names | 112 | 12 | 5 |
| `wrapped.tsv` | 42 names | 16 | 15 | 11 |
| `answers.c`, plain answers | 51 | 51 | nil | nil |
| Our functions in place of a library's or the PS2's | 105 | 104 | nil | 1 (`sceMc2Init`) |

"Fits" is by name and text. What the scripts reach has been compared with the original since, by pictures and state; the rest has not.

- **Replaced, to be checked:** `flPS2SinCosFast`, which File 2 has in two parts, `upload_and_draw_movie_frame`, four functions of shadows, and six that draw the
  inventory, files and map.
- **Replaced, name missing:** `RotateX`, `RotateY` and `RotateZ`, which are there inside other functions; `DrawList_SendFrame`, which has only an address for a name;
  and `copy_controller_to_menu_input`.
- **PS2 instructions** in functions the port has no version of: only the second part of the sine, `flPS2SinCosFastTail`. The nine others are the same nine as in File 1.
- **Wrapped, name missing:** still open are one page of the collection, the scenario's description and the voice request. The others were found: `port/names.tsv`.
- **Our C in `port/`:** all of it compiles for File 2. The files whose names end in `_f1.c` are about screens that File 2 has not, or draws otherwise.

| `corrections.tsv` | Rows |
|---|---|
| In a file of both games | 54 |
| In a library | 3 |
| In a file of File 1 alone: File 2's own version does not have that text | 12 |
| The same, and File 2's version has the text too | 1 |
| In a file of File 1 alone, with no such file for File 2 | 13 |

File 2's own files need corrections too: the rows that begin with `[2]`.

**Two rules that File 1 never needed** (`tools/gamecode.py` keeps both):

1. A file of both games can hold a function that File 2 does not use, or has in a file of its own. The decompilation lists these in `*.shared_skip.txt`. The port must leave them out.
2. A name such as `D_0024AC1C` is an address. In a file of both games it can be File 1's address, so for File 2 only its own lists may say where it is. After the version switches are settled only four such names are left, and
   the lists have three of them. The fourth is in a function that File 2 does not use.

## One code base, two programs

**Decision:** the same sources make two programs, `outbreak` for File 1 and `outbreak2` for File 2. Each looks at the disc it is given. If the disc is the other game's, it starts the other program with
the same options, so the player never has to choose.

- 4,900 of File 2's functions have the name of one of File 1's, and many read records of another size. In one program every name would need a second form and every call from our side a choice.
- File 1's game code stays the same, byte for byte, which was tested: of its 1,229 compiled files one changed, `menus.c`, because two functions of ours moved into a file of
  their own.
- What a game's memory holds, and where, is fixed when the program is built, as now.
- The cost: the game code is there twice on the player's disk, and going from one game to the other starts a new program.

What differs has one home:

| What | Where |
|---|---|
| Boot file, programs, addresses, the original's settings | `tools/games.py` |
| Which rows of the lists in `port/` are for one game | `[1]` or `[2]` at the start of the row. The files named are File 1's; File 2's are found by the function's name |
| Names that File 2's lists do not have | `port/names.tsv` |
| Where our side finds the game's records, and how long they are | written for each game by `tools/places.py`, from the decompilation's lists and headers |
| Which picture of `select.tex` and `demo_com.tex` our pages and signs are cut from | `port/pictures.tsv`; File 2 packs each picture of such a file by itself (`drawing/disc_pictures.c`) |
| The words and signs in the menus' pictures | `english/file2/pictures.toml`; the pictures that are the same on both discs stay in File 1's list |
| Our C for one game alone | a file whose name ends in `_f1.c` or `_f2.c`, as in the decompilation; a few lines in a file of both stand under `VERSION_F2` |
