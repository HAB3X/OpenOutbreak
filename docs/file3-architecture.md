# File 3: the engine and game layer

File 3 is one program that holds every scenario and character of Resident Evil Outbreak File 1 and File 2, and behaves like the original game unless
the player changes something. This page says how it is built so that anything new (a scenario of either game, a restored cut one, a character,
a rule) is a line of data and a small loader, not a special case in the engine. Status of each piece is marked **done**, **partly** or **planned**;
the build note (`~/Documents/OpenOutbreak-review/file3-build/note.md`) carries the current state.

## The shape

```
  config/file3.toml            the registry: sources, scenarios (later: characters, costumes, per-difference choices)
        |
        +--> tools/bh_file3_registry.py   reads it; writes build/file3_registry.h (C++ tables) for the engine
        +--> tools/bh_file3_data.py       reads it; builds the runtime patch (disc bytes) from the player's two discs
                                          (never shipped, built on the player's computer)
  src/file3.h, src/file3.cpp   the engine layer: Registry, lookups, and the hooks into File 2's program
  src/file2.cpp                File 2's program; compiled a second time with FILE3=1 it is biohazard-file3
```

**Base engine.** File 2's program (the later game: more ops, more rooms, the same engine family). Measured in `docs/research/file3-feasibility.md`:
rooms, collision, cameras, models and pictures of File 1 run in it unchanged; the differences are scripts, enemies, text and menus.

**Sources.** Each scenario has a source game (`file1` or `file2`). The source decides which files, which script handlers and which enemy kinds it uses.
File 2 is the engine, so a File 2 scenario is the game as it was; a File 1 scenario runs on File 1's own behaviour where that differs.

## The registry (config/file3.toml)  — done for scenarios

One list, read by both the data builder and the engine, so the order of File 1's scenario archives in File 2's NETBIO00.DAT (which becomes the
archives' ids in the engine) is written down once. A scenario row: its number (no two scenarios of the two games share one), its source, its English
title. File 1's scenario archives are added after File 2's 27 members, two each (`r<NNN>.afs`, `r<NNN>_h.bin`), in registry order.

The game finds a container member by a table of 27 names inside File 2's executable (position = id). `file3_archive_lookup` (an override of
the lookup, `config/file2.toml` `0x1a91f0`) asks the game first and the registry second, so File 1's archives are found with no change to the game's table.
In File 2's own program the registry is empty and the hook hands straight on: File 2 is unchanged.

## Data loaders (tools/bh_file3_data.py)  — partly

One converter per file kind, each `source game bytes -> File 2 bytes`, applied while a scenario's archive is built:

| file | what differs | state |
|---|---|---|
| rooms, collision, light, fog, models, pictures | nothing (the ground height rule was converted for `bh_cross_room`) | works as is |
| `pit_s<NNN>.dat` | File 2 reads a scenario's item, document, door, map and load texts from one pack of five (`MOMO`); File 1 has them as five files | **done** (`pit_pack`) |
| `r<NNN>.evb` (event script) | the header's scene tables: File 2's loader (`game_0066b860`) reads slot 8 a list, slots 9 to 11 three groups (a pair, then a list), slot 12 a table of values, slots 13 to 15 three lists; File 1's file has the values in slot 13 and an empty list in 12, and slot 9 a plain list. Read as File 2's, File 1's slot 13 was copied on past its end (no 0xFFFF in it) over the game's memory, the mode byte among it, and the scenario ended at once (the feasibility run's "mode 7" fatal) | **done** (`event_file`, tests) |
| `sgl_e<NNN>.emd`, `e<NNN>.emd` (enemy placements) | File 1: four copies of a room's enemies, the mode byte the copy's number; File 2: one copy, the byte a mask | **done** (`enemy_file`, tests) |
| `r<NNN>.sto` (object placements) | version 2, 16 byte records, the type in a second file `obj<NNN>.dat`; File 2: version 3, 20 byte records with the type folded in | planned |
| `r<NNN>.evb`, `.npc`, `.rtp`, `.epp`, `dm*.bin` | same shape; op handlers and kind numbers differ (see below) | checked one by one |

Adding a new kind of file is one function in the converter table; the builder never special-cases a scenario.

## Behaviour that differs: the per-source tables  — planned

Each is data keyed by the scenario's source, never an `if (scenario == N)`:

1. **Script op handlers.** The interpreter reads a handler table (File 2: 0x74CCE0, 8 bytes per op). File 1 differs in 7 handlers that really changed
   (0x62, 0x135, 0x131, 0x156, 0x49, 0x158, 0x16) and in the actor status-bit numbering (0x80 to 0x30, 0x120 to 0x140). A source has an op table; entering a
   scenario installs its entries into the game's table. File 1's handlers come from the port's converted functions where they exist, otherwise from
   `tools/bh_transplant.py` (File 1's machine code carried into File 2's memory); both sit behind the same entry, so a ported one replaces a carried one.
2. **Enemy kinds.** A kind's routine is looked up by kind (never by index: the indices differ between the games). A source has a kind table; the 8 File 1 only
   kinds are carried the same way.
3. **Text.** The pit loader hook (`load_scene_text_packs`) takes a scenario's texts from its pack: the pack for a File 1 scenario is built at data time.
4. **Per-difference choices** (controls, AI, damage, cameras, doors, difficulty tables, saving rules): one settings tab, one row per difference, value
   `Per scenario | File 1 | File 2`; each row selects which source's table the engine consults. Default `Per scenario` = original behaviour.

## Characters and costumes — planned

The same eight characters (PL00 to PL07) exist in both games; their costume models are mostly byte for byte the same. The registry lists each character with
its costumes per game and its partners; the select screens read the registry.

## The select: the game's own, with every mission (the plan since the owner's correction of 2026-12-09)

The owner wants the game's own single play level select (its cards, frame, fonts, arrows and the way it scrolls) listing every mission of both games, not File 3 panels of our own. So the select is the **game's screen
extended**: its list of missions (the state's list of scenario numbers and its card count) is longer, each added mission has its card picture and description, and the character, partner and difficulty screens after it are
the game's own, unchanged. File 3's own panels (`src/file3_select.cpp`, `src/ui_kit.*`) are set aside: the room browser stays as an extra, opened from a row, never the way in. "Modern UI" applies only where the game has no screen.
What extending needs (found by experiment, see the build note): the list and count words of the select's state, the card picture each mission shows, and its description.

## UI

File 3's own screens (scenario select, character select, room browser, title, game rules) are drawn with one set of elements in `src/ui_kit.*`
(planned), in a modern look, keyboard, mouse and controller, one line of text, no wrapping, right click does nothing.

## Adding a scenario later

1. A row in `config/file3.toml` (number, source, name).
2. Its archive is built by `tools/bh_file3_data.py` from the source disc (nothing else to write when its file kinds already have converters).
3. If it needs a behaviour that no table has yet, add the entry to the source's op or kind table (data), and the converter for any new file kind.

## What is File 3's own code, what is carried, what is missing (2026-12-09)

| piece | state |
|---|---|
| registry, archive lookup, stage choice, start room, rooms list, Game rules tab, title banner | File 3's own code (`src/file3*.cpp`, `config/file3.toml`, `tools/bh_file3_registry.py`) |
| scenario select, room browser, UI elements | File 3's own code (`src/file3_select.cpp`, `src/ui_kit.*`); drawn with the game's solid box and font; keyboard, mouse, pad |
| event file and enemy file conversion, pit text packs | File 3's own tools (`tools/bh_file3_convert.py`, `tools/bh_file3_data.py`), tested |
| enemy AI of File 1 only kinds 10, 17, 26, 37, 38, 52 | **carried machine code** (`tools/bh_transplant.py build file1 file2`), behind the enemy stand-in hook so a ported function can replace it |
| enemy kinds 9 and 27 | missing: the carry tool stops at a function it does not know; their enemies stand still |
| script ops | File 2's handlers run File 1's scripts; the 7 handlers that really differ are File 2's, not File 1's (needs the decompilation's File 1 C: `needs-functions.md` F1) |
| `.sto` room objects of File 1 scenarios | missing (File 2 refuses version 2; conversion needs the object type rows: F2) |
| title | File 3's own banner over the game's logo (the logo shows faintly through: it is part of the title picture), one name `OPENOUTBREAK`; the background art is File 2's (File 1's title movie is on File 1's disc only) |
| character, costume and partner selects | the game's own, as they are |
| save layout | File 3 runs as its own program ("OpenOutbreak File 3"), so its memory card files are its own; File 1's and File 2's progress flags are not combined |
| multiplayer | not done: the online flow is being built on its own branch (online5); File 3 is File 2's program, so that flow plugs in when it lands |

Nothing of the private decompilation or its converted tree is in this repository (`tools/release_check.py`).
