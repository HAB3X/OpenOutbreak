# Character models on the discs (File 1 and File 2)

Written 2026-12-08 by the agent "gallery". Everything here was read from the owner's two disc images and the lead's decomp (read only); no game
data or picture is in the repository. The pictures are in `~/Documents/OpenOutbreak-review/character-gallery/` (not committed).

## What this is, in short

Both discs hold the same three kinds of character model in `NETBIO00.DAT/romdata.afs`: the eight playable characters in their costumes
(`P<c>_<k>.nbd`), the same bodies as zombies (`EP<c>_<k>.nbd`), and the NPC bodies (`N<n>.NBD`, 125 in File 1 and 128 in File 2). High-detail
versions for close-ups come as `HP`, `HN` and `HE` files. The cheat list's model ids (`src/cheats.cpp` ModelLabels) are NPC bodies:
**model id = NPC file number + 1**, so id `0003` (Conrad) is `N02.NBD`. Every model has the same skeleton size (the AHI chunk is 9,676 bytes in every P,
EP and N file), which is why a model can be put over a player's body and the player's moves still play.

Four findings matter most for making them playable:

1. **The character select already has a list of 93 NPCs in File 2 (90 in File 1)**, a table of 12-byte entries (NPC file number, five small
   stat values, a speed factor) tied bit for bit to a 128-bit unlock mask in the save. The game's online character list builds from it
   (section "The select table"). The 25 hidden characters are the entries no unlock sets, and they include Hunk and Hunk:B.
2. **File 2's title-screen button code (`func_00550AD0` calling `func_001B0300`) switches on 68 of the 93 bits (the 40 collection NPCs and 28
   more), never the 25 hidden ones.** I found no original unlock that sets a hidden bit (I did not read the collection's item data on the disc to rule out that
   an entry carries one), so a hidden character most likely needs its bit set by our own code.
3. **The cheat list leaves out 21 ids, and the data shows why**: 11 have no file at all, 3 files are broken (their material records are 4 bytes
   short), and 7 are one generic masked-soldier body copied seven times. Nothing in the list is an unfinished test model except `0007`.
4. **Nine stick-figure placeholders and 24 high-detail "orphans".** `N99`, `N107`-`N111` and (File 2 only) `N116`-`N118` are stick figures
   (the five coloured ones are in the collection group, the three File 2 ones in the title-code group). And both discs hold `HN` high-detail
   models for 24 ids (66-68, 70, 71, 74-79, 84, 85, 87-89, 91-98) that have no `N` body at all: characters that were cut before the body was made, or never
   shipped as bodies.

## How a model id becomes a file

The decomp's loader (`src/shared/main/loader.c`, `load_actor_nbd_bundle_textures_and_model_resources_candidate`) reads the actor's model field
(`unkBB4`; the cheats write it at record offset `0xBB4` in File 1 and `0xBC8` in File 2) and builds the file name:

- model field 0: the actor's own body, `PL\P%02d_%02d.NBD` (character, costume), or `PL\EP...` for the zombie body, or `PL\HP%02d.NBD` when the
  high-detail flag (`unk54D == 1`) is on;
- model field not 0: `NPC\N%02d.NBD` with the number `field - 1` (`N%d` from 10 up).

If the file is not in `romdata.afs` the read returns 0 and the loader returns without a model. The picture below each id in the contact sheets
uses this rule; it matches the cheat list's names in every case I could judge by eye (Maskman is shirtless and hooded, Bloody guy is bloody, Kurt
and Kurt:B are the two suits, Danny and Gill are the firefighters, Regan and Mary look like their names).

## Method and limits

`tools/bh_gallery.py` draws every body file from the disc with the model's own pictures (a software drawing, front and side, rest pose, flat
light) and makes contact sheets. `tools/bh_gallery_game.py` runs a game headless and muted with the cheat set to a model id. Limits to know:

- The drawing shows the rest pose only (T-pose), with no skeleton motion.
- `bh_characters.pictures` read only the first picture of a model's TEX chunk; the game's loader reads `ntex` of them (a size, then a stream,
  repeated). I fixed that in this branch (`tools/bh_characters.py`), which the gallery needed: before, every body with a second picture drew
  grey.
- A model drawn here is a model that is well formed to our reader. It is not the same as "the game loads it": see the in-game column.
- Model ids that the cheat list does not name cannot be set from the cheat row, so they could not be tried in the game.

## The model families

| Family | File names | File 1 | File 2 | What it is |
|---|---|---|---|---|
| Player | `P<c>_<k>.nbd` | 19 | 30 | the eight characters (0 Kevin, 1 Mark, 2 Jim, 3 George, 4 David, 5 Alyssa, 6 Yoko, 7 Cindy), costume k (0 is A, 1 B, 2 C). Characters 0-4 have 2 costumes in File 1 and 3 in File 2; characters 5-7 have 3 and 5 |
| Zombie | `EP<c>_<k>.nbd` | 19 | 30 | the same eight as zombies, one per costume |
| High-detail player | `HP00`-`HP07` (and `HP03_N`) | 9 | 9 | close-up bodies, one per character; `_N` is a second set of pictures |
| NPC body | `N<n>.NBD` | 125 | 128 | people, soldiers, infected, placeholders |
| High-detail NPC | `HN<n>.NBD`, `HN<n>_N.NBD` | 144 | 147 | close-up versions; 24 ids have only this, not an `N` body |
| High-detail enemy | `HE<k>_<c>.NBD` | 33 | 34 | close-ups of enemies (not characters in this document) |

Enemy bodies (`E<kind>_<class>.NBD`, 156 and 157 files) are not characters and are left out.

## The cheat list's models, File 1

Columns: size in KB, triangles of the drawing, "In the game": **list says yes** means bungholio's list offers it (so it loaded on a PS2; this document's own game run proved nothing, see "In-game runs"). Kind is from the pictures. "Select table" gives the bit of the unlock mask the
model's file number has in the table (File 1's grouping into collection, title code and hidden is File 2's, see below; File 1's own unlock source
is not found).

| Model id | Name (cheat list) | File | KB | Triangles | In the game | Kind | Select table | Discs |
|---|---|---|---|---|---|---|---|---|
| 0001 | Mac | N00.NBD | 295 | 3162 | list says yes | NPC | bit 0 | both |
| 0002 | Rodrigez | N01.NBD | 296 | 3098 | list says yes | NPC | bit 1 | both |
| 0003 | Conrad | N02.NBD | 290 | 3010 | list says yes | NPC | bit 2 | both |
| 0004 | Hunk:B | N03.NBD | 295 | 3048 | list says yes | NPC | bit 3 | both |
| 0005 | Hunk | N04.NBD | 294 | 3071 | list says yes | NPC | bit 4 | both |
| 0006 | Miguel | N05.NBD | 296 | 2895 | list says yes | NPC | bit 5 | both |
| 0007 | Unfinished character | N06.NBD | 308 | 3023 | list says yes | unfinished, ragged soldier | not in table | both |
| 0008 | U.S.S.1 | N07.NBD | 291 | 3020 | list says yes | NPC | bit 6 | both |
| 000a | Arnold | N09.NBD | 342 | 2936 | list says yes | NPC | bit 7 | both |
| 000b | Matt | N10.NBD | 273 | 2990 | list says yes | NPC | bit 8 | both |
| 000c | Billy | N11.NBD | 287 | 3121 | list says yes | NPC | bit 9 | both |
| 000d | Hursh | N12.NBD | 278 | 3301 | list says yes | NPC | bit 10 | both |
| 000e | Doctor | N13.NBD | 282 | 3313 | list says yes | NPC | not in table | both |
| 0011 | Peter | N16.NBD | 239 | 2409 | list says yes | infected or bloody | bit 11 | both |
| 0012 | Marvin | N17.NBD | 270 | 2885 | list says yes | NPC | bit 12 | both |
| 0013 | Fred | N18.NBD | 263 | 2785 | list says yes | NPC | bit 13 | both |
| 0014 | Andy | N19.NBD | 256 | 2641 | list says yes | infected or bloody | bit 14 | both |
| 0016 | Jean | N21.NBD | 255 | 2603 | list says yes | NPC | bit 15 | both |
| 0017 | Tonny | N22.NBD | 272 | 2859 | list says yes | NPC | bit 16 | both |
| 0018 | Injured cop | N23.NBD | 292 | 2964 | list says yes | infected or bloody | not in table | both (differs) |
| 0019 | Keeper1 | N24.NBD | 238 | 3159 | list says yes | NPC | bit 17 | both (differs) |
| 001a | Keeper2 | N25.NBD | 237 | 3195 | list says yes | NPC | bit 18 | both |
| 001b | Austin | N26.NBD | 281 | 2962 | list says yes | NPC | bit 19 | both |
| 001c | Clint | N27.NBD | 275 | 3102 | list says yes | NPC | bit 20 | both (differs) |
| 001d | Bone | N28.NBD | 267 | 2842 | list says yes | NPC | bit 21 | both |
| 001e | Bob | N29.NBD | 277 | 3208 | list says yes | NPC | bit 22 | both |
| 001f | Bloody guy | N30.NBD | 202 | 2018 | list says yes | infected or bloody | not in table | both |
| 0020 | Nathan | N31.NBD | 235 | 2598 | list says yes | NPC | bit 23 | both |
| 0021 | Samuel | N32.NBD | 259 | 2833 | list says yes | NPC | bit 24 | both |
| 0023 | Will | N34.NBD | 281 | 3759 | list says yes | NPC | bit 25 | both |
| 0024 | Zombie Will? | N35.NBD | 278 | 3744 | list says yes | infected or bloody | not in table | both |
| 0025 | Roger | N36.NBD | 232 | 2900 | list says yes | NPC | bit 26 | both (differs) |
| 0027 | Carter | N38.NBD | 266 | 2930 | list says yes | NPC | bit 27 | both |
| 0028 | Greg | N39.NBD | 267 | 2850 | list says yes | NPC | bit 28 | both |
| 0029 | Scholar1 | N40.NBD | 267 | 2794 | list says yes | NPC | bit 29 | both |
| 002a | Scholar2 | N41.NBD | 267 | 2794 | list says yes | NPC | bit 30 | both |
| 002b | Jake | N42.NBD | 226 | 2698 | list says yes | NPC | bit 31 | both |
| 002c | Gary | N43.NBD | 240 | 2310 | list says yes | NPC | bit 32 | both |
| 002d | Man9 | N44.NBD | 240 | 2369 | list says yes | NPC | bit 33 | both |
| 002f | Micky | N46.NBD | 253 | 3128 | list says yes | NPC | bit 34 | both |
| 0030 | Al | N47.NBD | 239 | 3043 | list says yes | NPC | bit 35 | both |
| 0031 | Maskman | N48.NBD | 221 | 2609 | list says yes | NPC | bit 36 | both (differs) |
| 0032 | Al:B | N49.NBD | 232 | 2862 | list says yes | NPC | bit 37 | both (differs) |
| 0033 | Ben | N50.NBD | 262 | 2890 | list says yes | NPC | bit 38 | both |
| 0034 | Little girl | N51.NBD | 286 | 3336 | list says yes | child | not in table | both (differs) |
| 0035 | Regan | N52.NBD | 269 | 3000 | list says yes | NPC | bit 39 | both |
| 0036 | Regan:B | N53.NBD | 267 | 2958 | list says yes | NPC | bit 40 | both |
| 0037 | Monica | N54.NBD | 275 | 2985 | list says yes | NPC | bit 41 | both |
| 0038 | Rinda | N55.NBD | 253 | 2596 | list says yes | NPC | bit 42 | both |
| 0039 | Rita | N56.NBD | 271 | 2806 | list says yes | NPC | bit 43 | both |
| 003b | Mary | N58.NBD | 276 | 3103 | list says yes | NPC | bit 44 | both |
| 003c | Kate | N59.NBD | 243 | 2593 | list says yes | NPC | bit 45 | both (differs) |
| 003f | Danny | N62.NBD | 261 | 2689 | list says yes | NPC | bit 46 | both |
| 0040 | Danny:B | N63.NBD | 275 | 2806 | list says yes | NPC | bit 47 | both |
| 0041 | Gill | N64.NBD | 262 | 2704 | list says yes | NPC | bit 48 | both |
| 0042 | Gill:B | N65.NBD | 283 | 2894 | list says yes | NPC | bit 49 | both |
| 0046 | Bald doctor | N69.NBD | 286 | 3430 | list says yes | NPC | not in table | both |
| 0049 | Cindy | N72.NBD | 393 | 3882 | list says yes | NPC | not in table | both |
| 004a | Doctor4 | N73.NBD | 235 | 2823 | list says yes | NPC | bit 50 | both (differs) |
| 0051 | Kurt | N80.NBD | 271 | 3010 | list says yes | NPC | bit 51 | both |
| 0052 | Kurt:B | N81.NBD | 270 | 3020 | list says yes | NPC | bit 52 | both |

## The cheat list's models, File 2

| Model id | Name (cheat list) | File | KB | Triangles | In the game | Kind | Select table | Discs |
|---|---|---|---|---|---|---|---|---|
| 0001 | Mac | N00.NBD | 295 | 3162 | list says yes | NPC | bit 0, hidden | both |
| 0002 | Rodrigez | N01.NBD | 296 | 3098 | list says yes | NPC | bit 1, title code | both |
| 0003 | Conrad | N02.NBD | 290 | 3010 | list says yes | NPC | bit 2, hidden | both |
| 0004 | Hunk:B | N03.NBD | 295 | 3048 | list says yes | NPC | bit 3, hidden | both |
| 0005 | Hunk | N04.NBD | 294 | 3071 | list says yes | NPC | bit 4, hidden | both |
| 0006 | Miguel | N05.NBD | 296 | 2895 | list says yes | NPC | bit 5, hidden | both |
| 0007 | Unfinished character | N06.NBD | 308 | 3023 | list says yes | unfinished, ragged soldier | not in table | both |
| 0008 | U.S.S.1 | N07.NBD | 291 | 3020 | list says yes | NPC | bit 6, collection | both |
| 000a | Arnold | N09.NBD | 342 | 2936 | list says yes | NPC | bit 7, title code | both |
| 000b | Matt | N10.NBD | 273 | 2990 | list says yes | NPC | bit 8, hidden | both |
| 000c | Billy | N11.NBD | 287 | 3121 | list says yes | NPC | bit 9, hidden | both |
| 000d | Hursh | N12.NBD | 278 | 3301 | list says yes | NPC | bit 10, collection | both |
| 000e | Doctor | N13.NBD | 282 | 3313 | list says yes | NPC | not in table | both |
| 0011 | Peter | N16.NBD | 239 | 2409 | list says yes | infected or bloody | bit 11, collection | both |
| 0012 | Marvin | N17.NBD | 270 | 2885 | list says yes | NPC | bit 12, title code | both |
| 0013 | Fred | N18.NBD | 263 | 2785 | list says yes | NPC | bit 13, title code | both |
| 0014 | Andy | N19.NBD | 256 | 2641 | list says yes | infected or bloody | bit 14, title code | both |
| 0016 | Jean | N21.NBD | 255 | 2603 | list says yes | NPC | bit 15, title code | both |
| 0017 | Tonny | N22.NBD | 272 | 2859 | list says yes | NPC | bit 16, title code | both |
| 0018 | Injured cop | N23.NBD | 239 | 3159 | list says yes | infected or bloody | not in table | both (differs) |
| 0019 | Keeper1 | N24.NBD | 240 | 3159 | list says yes | NPC | bit 17, title code | both (differs) |
| 001a | Keeper2 | N25.NBD | 237 | 3195 | list says yes | NPC | bit 18, title code | both |
| 001b | Austin | N26.NBD | 281 | 2962 | list says yes | NPC | bit 19, title code | both |
| 001c | Clint | N27.NBD | 274 | 3102 | list says yes | NPC | bit 20, hidden | both (differs) |
| 001d | Bone | N28.NBD | 267 | 2842 | list says yes | NPC | bit 21, hidden | both |
| 001e | Bob | N29.NBD | 277 | 3208 | list says yes | NPC | bit 22, collection | both |
| 001f | Bloody guy | N30.NBD | 202 | 2018 | list says yes | infected or bloody | not in table | both |
| 0020 | Nathan | N31.NBD | 235 | 2598 | list says yes | NPC | bit 23, title code | both |
| 0021 | Samuel | N32.NBD | 259 | 2833 | list says yes | NPC | bit 24, title code | both |
| 0023 | Will | N34.NBD | 281 | 3759 | list says yes | NPC | bit 25, collection | both |
| 0024 | Zombie Will? | N35.NBD | 278 | 3744 | list says yes | infected or bloody | not in table | both |
| 0025 | Roger | N36.NBD | 232 | 2900 | list says yes | NPC | bit 26, hidden | both (differs) |
| 0027 | Carter | N38.NBD | 266 | 2930 | list says yes | NPC | bit 27, title code | both |
| 0028 | Greg | N39.NBD | 267 | 2850 | list says yes | NPC | bit 28, collection | both |
| 0029 | Scholar1 | N40.NBD | 267 | 2794 | list says yes | NPC | bit 29, collection | both |
| 002a | Scholar2 | N41.NBD | 267 | 2794 | list says yes | NPC | bit 30, collection | both |
| 002b | Jake | N42.NBD | 226 | 2698 | list says yes | NPC | bit 31, hidden | both |
| 002c | Gary | N43.NBD | 240 | 2310 | list says yes | NPC | bit 32, hidden | both |
| 002d | Man9 | N44.NBD | 240 | 2369 | list says yes | NPC | bit 33, hidden | both |
| 002f | Micky | N46.NBD | 253 | 3128 | list says yes | NPC | bit 34, hidden | both |
| 0030 | Al | N47.NBD | 239 | 3043 | list says yes | NPC | bit 35, title code | both |
| 0031 | Maskman | N48.NBD | 218 | 2683 | list says yes | NPC | bit 36, title code | both (differs) |
| 0032 | Al:B | N49.NBD | 230 | 2862 | list says yes | NPC | bit 37, title code | both (differs) |
| 0033 | Ben | N50.NBD | 262 | 2890 | list says yes | NPC | bit 38, title code | both |
| 0034 | Little girl | N51.NBD | 280 | 3332 | list says yes | child | not in table | both (differs) |
| 0035 | Regan | N52.NBD | 269 | 3000 | list says yes | NPC | bit 39, title code | both |
| 0036 | Regan:B | N53.NBD | 267 | 2958 | list says yes | NPC | bit 40, title code | both |
| 0037 | Monica | N54.NBD | 275 | 2985 | list says yes | NPC | bit 41, collection | both |
| 0038 | Rinda | N55.NBD | 253 | 2596 | list says yes | NPC | bit 42, title code | both |
| 0039 | Rita | N56.NBD | 271 | 2806 | list says yes | NPC | bit 43, title code | both |
| 003b | Mary | N58.NBD | 276 | 3103 | list says yes | NPC | bit 44, hidden | both |
| 003c | Kate | N59.NBD | 244 | 2593 | list says yes | NPC | bit 45, hidden | both (differs) |
| 003f | Danny | N62.NBD | 261 | 2689 | list says yes | NPC | bit 46, collection | both |
| 0040 | Danny:B | N63.NBD | 275 | 2806 | list says yes | NPC | bit 47, collection | both |
| 0041 | Gill | N64.NBD | 262 | 2704 | list says yes | NPC | bit 48, collection | both |
| 0042 | Gill:B | N65.NBD | 283 | 2894 | list says yes | NPC | bit 49, collection | both |
| 0046 | Bald doctor | N69.NBD | 286 | 3430 | list says yes | NPC | not in table | both |
| 0049 | Cindy | N72.NBD | 393 | 3882 | list says yes | NPC | not in table | both |
| 004a | Doctor4 | N73.NBD | 234 | 2823 | list says yes | NPC | bit 50, hidden | both (differs) |
| 0051 | Kurt | N80.NBD | 271 | 3010 | list says yes | NPC | bit 51, title code | both |
| 0052 | Kurt:B | N81.NBD | 270 | 3020 | list says yes | NPC | bit 52, title code | both |

The ids `0000` (Normal, no override) and the 61 others in the cheat list all have a file on both discs. 34 NPC files differ in bytes between
the two games (N16, N20-N25, N27, N28, N36, N42-N44, N48-N51, N55, N56, N59, N72, N73, N80-N82, N86, N90, N107-N109, N111, N140, N150, N199), and
N116-N118 exist only in File 2.

## What the cheat list leaves out

The list has gaps at 21 ids between `0001` and `0052` (it ends at `0052` Kurt:B; bungholio left out "CANNOT LOAD" models and the empty `0050`). Every gap is explained by the files:

| Model ids | Files | What the data says |
|---|---|---|
| `0043`-`0045`, `0047`, `0048`, `004b`-`0050` (11) | N66-N68, N70, N71, N74-N79 | no `N` file on either disc (the loader returns without a model); each has a high-detail `HN` file |
| `000f`, `0010`, `002e` (3) | N14, N15, N45 | the files exist but a material record is 268 bytes where 272 is needed (our reader fails in the same place on all three), so they are broken or unfinished |
| `0009`, `0015`, `0022`, `0026`, `003a`, `003d`, `003e` (7) | N08, N20, N33, N37, N57, N60, N61 | one masked, bare-armed soldier body, byte for byte the same mesh in File 1 (File 2 has N20 different), drawn seven times |

The first two rows are 14 ids with no usable body. That equals the "14 empty NPC slots" of the brief, and I read the brief's number that way; I
could not find a table with 14 empty entries (see the select table).

## NPC files the cheat list does not reach (ids above 0052)

Not in the list, so not tried in the game, but each is a complete file on the disc:

- `N82`, `N83`, `N86`, `N90`: more clothed people (ids `0053`, `0054`, `0057`, `005b`).
- `N99` (id `0064`) and `N107`-`N111` (ids `006c`-`0070`), `N116`-`N118` (`0075`-`0077`, File 2 only): **stick-figure placeholders** (528
  triangles: a ball head, a line body; N99 grey; N107 red, N108 blue, N109 green, N110 gold, N111 black; N116 white, N117 pink, N118 teal with a skirt shape).
  `N107` and `N99` share one mesh, `N108` and `N110` another, `N109` and `N111` another. These look like player-colour markers.
- `N100`-`N106` (ids `0065`-`006b`): seven police officers.
- `N112`-`N115`: soldiers in masks and gear (N115 is armoured).
- `N119`-`N141`, `N150`: civilians, doctors and nurses, and their infected versions (`N131`, `N133`, `N135`, `N137`, `N139`, `N140` are the bloody ones).
- `N199`: a base body in underwear. `N200`-`N207`: **the eight playable characters' meshes** (byte-identical to `P00_00` to `P07_00`) with
  their own pictures, as NPCs.

## The select table (the NPC unlock mask)

**Where it is.** The save block (`D_00301D60`) keeps a 128-bit mask at byte `0x10` in File 2 (`0x0C` in File 1; `src/cheats.cpp`'s `SaveNpcs` is
relative to a block four bytes in, which is why it says `0x0C`). The online character list (`build_character_choices`) lists, after the eight characters and their costumes, every set bit `i` (0-127) as an NPC with
model value `table[i].id + 1`. The table is File 2's data at `0x35A080` (File 1's at `0x358F00`; the decomp names both `D_00358F00` because the
code's `lui`/`addiu` pair lands on a different address in each; I read the table from the asm data, each entry 12 bytes, ended by id 999):

    u16 npc file number | 5 bytes (stat values) | 1 byte 0 | f32 speed factor

File 2 has 93 entries (bits 0-92). File 1 has the same first 90 (entry 36's first stat byte differs: 4 in File 1, 1 in File 2); the last three
(`N116`-`N118`) are File 2's. The speed runs 0.75 to 1.5. **The first stat byte (0-7) is the character the NPC plays as**: the offline select's confirm step
(`func_00545AB0`, `src/shared/demo/title.c`, the case with `w->unkC == 8`, the extra characters' slot) copies that byte into the setup block as the
character type, and the NPC's file number plus 1 as the model. So a chosen extra character has the abilities, moves and voice of that main character
and the NPC's looks, which is exactly what the cheat row "Character model" does by hand. The other four bytes (0-6, 0 or 1, 0-6, 0-4) I did not decode.
The offline select already has the place for them: it builds a list of every set bit of the mask (`extras[]`, up to 128) when it opens, and shows it as the
wheel's ninth slot, so setting a bit is all it takes. In File 2 an extra online gate also applies: the room's record (`func_005522B0`, a 16-byte mask at offset 4 of the 0x3C-byte record) must allow the NPC.

**The three groups in File 2** (bit = table entry, then the NPC file and the cheat list's name; the masks are File 2's `D_0021C0E0` and
`D_0021C0F0`, read from the executable's data):

- **40 collection NPCs** (mask `0x72400C40 0xFF03C200 0x03FFC0FB`, the same words `src/cheats.cpp` writes in "Unlock all NPCs"; the collection
  code sets a bit for the files a collection entry's items carry, `func_0054D7E0`; I did not read which entries carry which): bit 6 N07 U.S.S.1, 10 N12 Hursh, 11 N16 Peter, 22 N29 Bob,
  25 N34 Will, 28 N39 Greg, 29 N40 Scholar1, 30 N41 Scholar2, 41 N54 Monica, 46 N62 Danny, 47 N63 Danny:B, 48 N64 Gill, 49 N65 Gill:B, 56 N90,
  57-63 N100-N106 (the police), 64 N112, 65 N113, 67-71 N119-N123, 78 N130, 79 N132, 80 N134, 81 N136, 82 N138, 83 N140, 84 N150, 85-89
  N107-N111 (the coloured stick figures).
- **28 more, set by the title screen code**: the function `func_00550AD0` watches the buttons on the title once a counter (`D_00311D34`) is past `0xC3501`,
  and a five-button code (`D_00568C10`) calls `func_001B0300`. That function ORs both masks (`D_0021C0E0` and `D_0021C0F0`) into the save, sets the
  costume bytes from `D_002493F0` (`03 03 03 03 03 0f 0f 0f`) and other flags. Its 28 bits: 1 N01 Rodrigez, 7 N09 Arnold, 12 N17 Marvin, 13 N18 Fred, 14 N19 Andy,
  15 N21 Jean, 16 N22 Tonny, 17 N24 Keeper1, 18 N25 Keeper2, 19 N26 Austin, 23 N31 Nathan, 24 N32 Samuel, 27 N38 Carter, 35 N47 Al, 36 N48 Maskman,
  37 N49 Al:B, 38 N50 Ben, 39 N52 Regan, 40 N53 Regan:B, 42 N55 Rinda, 43 N56 Rita, 51 N80 Kurt, 52 N81 Kurt:B, 54 N83, 55 N86, 90-92 N116-N118
  (the three File 2 stick figures).
- **25 hidden characters: the entries neither mask sets.** 40 + 28 + 25 = 93, the whole table. Bit, file and name: 0 N00 Mac, 2 N02 Conrad, 3 N03
  Hunk:B, 4 N04 Hunk, 5 N05 Miguel, 8 N10 Matt, 9 N11 Billy, 20 N27 Clint, 21 N28 Bone, 26 N36 Roger, 31 N42 Jake, 32 N43 Gary, 33 N44 Man9, 34 N46
  Micky, 44 N58 Mary, 45 N59 Kate, 50 N73 Doctor4, 53 N82, 66 N115, 72-77 N124-N129. These include Hunk and Hunk:B, as the brief says, and a whole set
  of main-cast looks (Mac, Conrad, Miguel, Matt, Billy). The "File 3" label is the brief's; the disc itself has no name for them.

**What I could not reproduce.** The brief says "96-bit mask" and "14 empty slots". The mask is 128 bits in the save (four words from byte `0x10`); only
bits 0-92 have entries, so 35 bits (93-127) are empty in File 2 and 38 in File 1. The brief's 14 matches the 14 ids with no usable body (above), not a count of bits.

**File 1.** The same list is built from the same bits with the first 90 entries. I found no title code, no collection function and no masks like
File 2's in File 1's executable, so which of the 90 bits File 1 ever sets is unknown. Its disc holds every body file the 90 entries name (checked: no entry's N file is missing), so a File 1 select could offer them once our own code sets the bits. Reading File 1's save-writing code is the next step there.

## In-game runs

I tried one run of File 2's first scenario (Wild Things, the zoo) headless and muted with the Cheats tab on and "Character model" set to `0003 Conrad`
(`tools/bh_gallery_game.py`). The cheat held: the player's record at `0x47C8F8` read `0x0003`, the game lived, and the picture of the start of
play is the same as the run with no model. **So the field is only read when the body is loaded; changing it at the start of play does not change the
body that is already there.** A model would have to be set before the body loads (or the body reloaded, for example by a room change); I did not
get that far. As a result no id was proven to load in the game here, and the "In the game" column says only what bungholio's list says: an id in the list loaded on a PS2.
Which ids crash is therefore still taken from the list (the ids it leaves out, above) and not from a run. The next agent that makes a model
playable has to test each model in its own build, and should set the model before play starts.

## What this means for making them playable

- An NPC is already a legal entry in the game's own online list (kind 1 with the model id and the table's stat row), so the proper path is the
  table and the mask, not new data. File 2's list builder is `build_character_choices` in `src/SLPM_656.92/netwk/class_choice.c` and File 1's is the
  shared one.
- Every body has the same skeleton size, so the player's own motions drive an NPC body: this is how the cheat row already works ("only your
  looks; the voice and moves stay"). A hidden character's "own motion set" is the motion of the main character the table's first byte names.
- Models to leave out of any select: N14, N15, N45 (broken), the seven soldier-body copies (N08, N20, N33, N37, N57, N60, N61), the stick figures
  (unless wanted as markers), and the infected variants.
- The hidden ones that exist as a full, clean body in both games and are in the table: Mac, Conrad, Hunk, Hunk:B, Miguel, Matt, Billy, Clint, Bone, Roger, Jake, Gary, Man9,
  Micky, Mary, Kate, Doctor4, N82, N115 and N124-N129. Hunk and Hunk:B (N03, N04) are masked soldiers that look like the USS bodies.
- The 24 `HN`-only models are close-up bodies with no standard body; using them as a player body would need an `N` body built from them (our
  patch tools cannot enlarge archive members: `docs/HANDOFF_TODO.md` item 11, and `tools/bh_character_patch.py`'s header), so they are not a quick win.
- One disc only: every model and bit named here exists in File 2's data; in File 1 the same names exist except N116-N118, and File 1 has no known unlock source.

## How to repeat this

    PS2_RUNTIME_DIR=... python3 tools/bh_gallery.py file2 OUTDIR            # per-model pictures, contact sheets, OUTDIR/file2-models.json
    python3 tools/bh_gallery.py --sheets file2 OUTDIR                       # sheets again, named by cheat id
    python3 tools/bh_gallery_game.py file2 OUTDIR 0003 0005                 # in-game tries (the Cheats tab and the model held)

## Every table entry (File 2; File 1 has bits 0-89 and differs only in bit 36's first byte)

Plays as is the first stat byte (0 Kevin, 1 Mark, 2 Jim, 3 George, 4 David, 5 Alyssa, 6 Yoko, 7 Cindy), then the other four, then the speed factor.

| Bit | NPC file | Model id | Name | Group | Plays as | Other stat bytes | Speed |
|---|---|---|---|---|---|---|---|
| 0 | N00 | 0001 | Mac | hidden | George | 3 0 3 4 | 1.1 |
| 1 | N01 | 0002 | Rodrigez | title code | David | 4 0 1 2 | 1.18 |
| 2 | N02 | 0003 | Conrad | hidden | Kevin | 2 0 3 3 | 1.0 |
| 3 | N03 | 0004 | Hunk:B | hidden | Kevin | 3 0 4 3 | 1.3 |
| 4 | N04 | 0005 | Hunk | hidden | Kevin | 5 0 4 2 | 1.3 |
| 5 | N05 | 0006 | Miguel | hidden | Kevin | 3 0 3 3 | 1.05 |
| 6 | N07 | 0008 | U.S.S.1 | collection | Kevin | 4 0 4 3 | 1.1 |
| 7 | N09 | 000a | Arnold | title code | Mark | 5 0 3 1 | 1.22 |
| 8 | N10 | 000b | Matt | hidden | George | 2 0 3 3 | 0.97 |
| 9 | N11 | 000c | Billy | hidden | Kevin | 3 0 4 3 | 0.82 |
| 10 | N12 | 000d | Hursh | collection | George | 3 1 4 3 | 0.9 |
| 11 | N16 | 0011 | Peter | collection | Jim | 3 0 1 2 | 1.18 |
| 12 | N17 | 0012 | Marvin | title code | Mark | 3 0 4 4 | 1.0 |
| 13 | N18 | 0013 | Fred | title code | George | 2 0 3 3 | 1.0 |
| 14 | N19 | 0014 | Andy | title code | Jim | 3 1 3 3 | 0.83 |
| 15 | N21 | 0016 | Jean | title code | Jim | 4 0 2 2 | 0.92 |
| 16 | N22 | 0017 | Tonny | title code | Mark | 4 1 4 2 | 0.91 |
| 17 | N24 | 0019 | Keeper1 | title code | George | 3 0 3 4 | 1.0 |
| 18 | N25 | 001a | Keeper2 | title code | David | 3 0 3 3 | 0.95 |
| 19 | N26 | 001b | Austin | title code | Mark | 3 0 3 3 | 0.88 |
| 20 | N27 | 001c | Clint | hidden | Mark | 4 0 2 4 | 1.1 |
| 21 | N28 | 001d | Bone | hidden | Kevin | 2 0 4 3 | 1.0 |
| 22 | N29 | 001e | Bob | collection | Mark | 5 1 4 2 | 0.98 |
| 23 | N31 | 0020 | Nathan | title code | David | 3 0 2 3 | 1.12 |
| 24 | N32 | 0021 | Samuel | title code | Jim | 4 0 3 4 | 1.18 |
| 25 | N34 | 0023 | Will | collection | Jim | 2 0 4 4 | 0.97 |
| 26 | N36 | 0025 | Roger | hidden | David | 3 0 3 3 | 1.0 |
| 27 | N38 | 0027 | Carter | title code | George | 3 0 2 2 | 0.92 |
| 28 | N39 | 0028 | Greg | collection | George | 6 0 2 3 | 0.85 |
| 29 | N40 | 0029 | Scholar1 | collection | George | 4 0 2 1 | 0.96 |
| 30 | N41 | 002a | Scholar2 | collection | George | 3 0 3 3 | 1.0 |
| 31 | N42 | 002b | Jake | hidden | George | 1 0 2 3 | 0.87 |
| 32 | N43 | 002c | Gary | hidden | George | 3 0 1 2 | 0.99 |
| 33 | N44 | 002d | Man9 | hidden | George | 4 0 3 3 | 1.0 |
| 34 | N46 | 002f | Micky | hidden | Jim | 2 0 3 2 | 0.93 |
| 35 | N47 | 0030 | Al | title code | George | 3 0 3 3 | 0.87 |
| 36 | N48 | 0031 | Maskman | title code | Mark | 5 0 4 3 | 1.38 |
| 37 | N49 | 0032 | Al:B | title code | Kevin | 2 0 2 3 | 1.14 |
| 38 | N50 | 0033 | Ben | title code | David | 3 0 3 3 | 1.07 |
| 39 | N52 | 0035 | Regan | title code | Alyssa | 3 0 2 3 | 1.0 |
| 40 | N53 | 0036 | Regan:B | title code | Yoko | 3 1 6 3 | 0.82 |
| 41 | N54 | 0037 | Monica | collection | Alyssa | 2 0 2 3 | 0.98 |
| 42 | N55 | 0038 | Rinda | title code | Cindy | 2 0 3 3 | 0.96 |
| 43 | N56 | 0039 | Rita | title code | Alyssa | 4 0 2 3 | 1.13 |
| 44 | N58 | 003b | Mary | hidden | Cindy | 3 0 1 2 | 0.97 |
| 45 | N59 | 003c | Kate | hidden | Alyssa | 3 0 3 3 | 0.89 |
| 46 | N62 | 003f | Danny | collection | Kevin | 4 0 1 2 | 1.12 |
| 47 | N63 | 0040 | Danny:B | collection | Kevin | 5 0 3 1 | 1.16 |
| 48 | N64 | 0041 | Gill | collection | Mark | 2 0 5 3 | 0.96 |
| 49 | N65 | 0042 | Gill:B | collection | Mark | 3 0 4 4 | 0.97 |
| 50 | N73 | 004a | Doctor4 | hidden | George | 4 0 3 3 | 0.92 |
| 51 | N80 | 0051 | Kurt | title code | George | 3 0 4 3 | 1.0 |
| 52 | N81 | 0052 | Kurt:B | title code | Jim | 3 1 4 3 | 0.97 |
| 53 | N82 | 0053 |  | hidden | George | 3 1 2 2 | 1.0 |
| 54 | N83 | 0054 |  | title code | George | 3 0 3 3 | 1.0 |
| 55 | N86 | 0057 |  | title code | Cindy | 5 0 4 3 | 0.83 |
| 56 | N90 | 005b |  | collection | Yoko | 4 0 6 2 | 0.94 |
| 57 | N100 | 0065 |  | collection | Kevin | 3 0 3 3 | 1.02 |
| 58 | N101 | 0066 |  | collection | George | 2 0 2 4 | 1.0 |
| 59 | N102 | 0067 |  | collection | Mark | 5 0 3 2 | 1.21 |
| 60 | N103 | 0068 |  | collection | George | 3 0 2 3 | 1.05 |
| 61 | N104 | 0069 |  | collection | Mark | 4 0 3 2 | 1.19 |
| 62 | N105 | 006a |  | collection | David | 2 0 2 3 | 1.15 |
| 63 | N106 | 006b |  | collection | George | 2 0 3 1 | 0.84 |
| 64 | N112 | 0071 |  | collection | Kevin | 5 0 2 3 | 1.18 |
| 65 | N113 | 0072 |  | collection | Kevin | 4 0 3 2 | 1.21 |
| 66 | N115 | 0074 |  | hidden | Jim | 3 1 4 3 | 1.09 |
| 67 | N119 | 0078 |  | collection | George | 4 0 1 2 | 1.11 |
| 68 | N120 | 0079 |  | collection | George | 3 0 2 4 | 0.96 |
| 69 | N121 | 007a |  | collection | George | 5 0 4 1 | 1.12 |
| 70 | N122 | 007b |  | collection | David | 4 0 3 3 | 0.97 |
| 71 | N123 | 007c |  | collection | Mark | 3 0 2 3 | 0.87 |
| 72 | N124 | 007d |  | hidden | Jim | 3 0 3 3 | 1.0 |
| 73 | N125 | 007e |  | hidden | David | 4 0 3 3 | 1.09 |
| 74 | N126 | 007f |  | hidden | Jim | 2 0 2 4 | 1.0 |
| 75 | N127 | 0080 |  | hidden | Cindy | 4 0 4 2 | 1.13 |
| 76 | N128 | 0081 |  | hidden | Alyssa | 2 0 2 3 | 1.0 |
| 77 | N129 | 0082 |  | hidden | Yoko | 3 0 6 3 | 1.0 |
| 78 | N130 | 0083 |  | collection | George | 2 0 2 2 | 0.88 |
| 79 | N132 | 0085 |  | collection | George | 3 0 4 3 | 1.0 |
| 80 | N134 | 0087 |  | collection | George | 4 0 1 4 | 1.13 |
| 81 | N136 | 0089 |  | collection | Cindy | 2 0 2 3 | 0.97 |
| 82 | N138 | 008b |  | collection | Alyssa | 4 0 6 3 | 0.84 |
| 83 | N140 | 008d |  | collection | George | 4 1 4 4 | 0.91 |
| 84 | N150 | 0097 |  | collection | Kevin | 2 0 3 3 | 0.94 |
| 85 | N107 | 006c |  | collection | Kevin | 0 1 6 0 | 1.5 |
| 86 | N108 | 006d |  | collection | George | 0 0 0 4 | 0.8 |
| 87 | N109 | 006e |  | collection | Jim | 6 0 6 4 | 1.0 |
| 88 | N110 | 006f |  | collection | Mark | 6 0 0 4 | 1.5 |
| 89 | N111 | 0070 |  | collection | David | 6 1 0 0 | 1.32 |
| 90 | N116 | 0075 |  | title code | Alyssa | 0 0 6 4 | 1.35 |
| 91 | N117 | 0076 |  | title code | Yoko | 6 1 0 2 | 1.0 |
| 92 | N118 | 0077 |  | title code | Cindy | 6 0 0 4 | 0.75 |

## Parked: where I stopped and what is left (hidden characters and NPCs on the select)

Parked by the owner's decision on 2026-12-08; pick up from here.

Done and seen working:
- File 1's offline character select already has a ninth wheel slot for NPCs: it lists every set bit of the save's 128-bit mask (words at
  `0x301D6C`) and shows the first as "MAC, NPC" after Cindy (picture taken with the row below on). Up and down step through the extras.
- `src/extra_characters.cpp`: a Gameplay row "Extra characters" (File 1 only, Original or All 90) that sets the mask's 90 bits in single play. The unlock stays in the save.
  It is built; the select shows the slot (Mac, Rodrigez, Conrad seen, pictures in `~/Documents/OpenOutbreak-review/extra-characters/`), and choosing Mac went on to
  the difficulty screen and into play without a crash. Not checked: that the player's body is Mac's, and the other 89 NPCs.

Not done:
- File 2's offline select tick (`0x553C30`, decomp `func_00553C30`) never reads the mask (no reference to `D_00301D60` in it); only the online list
  (`build_character_choices`) does. So the row is not offered in File 2. Needs the ninth slot added to File 2's select, or the NPC list put
  into the existing eight with a hook; setting the mask itself works (checked: words at `0x301D70` read all ones with the row on).
- The setup block's character type (the table's first byte) and model (file number + 1) are what the confirm step writes; test each of the 25
  hidden and 40 collection NPCs for a crash in play.
- Online rooms: the online list reads the same mask plus a per-room gate (`func_005522B0`); a room with a PS2 player keeps the original eight.
- The cheat "Character model" row only changes the field the game reads when it loads the body: setting it at the start of play changes nothing until a
  reload (see "In-game runs").
- The collection's item data on the disc (which file ids its entries carry) was not read, so "no original unlock sets a hidden bit" is not proven.

## Parked: the costume picker (carried over from the costumes worktree)

Parked by the owner's decision on 2026-12-08; the game's own costume choice stays. The code is in `src/costumes.cpp`, `src/native_ui.cpp` and
`docs/mods.md` ("Costume picker", with its own parked note); the row is off by default and not offered in File 2. Not built into a picture or tested in either game.
