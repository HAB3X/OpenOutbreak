# Mods

**Texture packs work for both games. Characters are laid aside** (30 December 2026): `TakesCharacters` in `launcher/src/mod_adder.h` is off, so none is taken in and no page speaks of
them. What is known of them is below; unfinished work is in the branch `mods-later`.

A player drops a mod on the launcher; the game shows it. `launcher/src/mod_adder.cpp` takes it in, `platform/mods.c` reads the list that the launcher writes
for each start (`--mods`), and original mode has none.

## Texture packs

Packs made for an emulator name each picture by three numbers, such as `142144552c852d89-7523386adf5529bb-00005dd4.dds`:

| Part | What it is |
|---|---|
| first | the sum (XXH3, 64 bits) of the texture's dots as they lie in the PS2's picture memory: blocks of 256 bytes, the blocks in rows |
| second | the same sum of its 256 or 16 colours, four bytes each in the order of their numbers, with alpha from 0 to 128 |
| third | its form: 6 bits for 8 or 4 bits a dot, then 4 bits each for width and height as powers of two, then 1 |

Nobody's program was read for this. The orders were tried over the discs until the sums were the same as in the names of two packs. 240 names were at hand; the dots
of 224 are on the disc they were made for, and there both sums fit every time. Seven more are on the other game's disc.

- The game works out the name of a texture when it is sent and looks it up (`drawing/texture_name.c`, `mod_textures.c`). Only textures of 8 and 4 bits have names here.
- A picture is read by a thread of its own. Until it is there the disc's texture is drawn, so no step waits. At most 24 MB go to the card while one picture is made, and past
  1.5 GB new ones come without their largest copy.
- DDS files as DXT1, DXT5 or plain. **PNG files are packed as DXT5 when the mod is added** (`drawing/pack_picture.c`), with their smaller copies: a quarter of the memory, and the game knows one
  form. PNG files of more than 8,192 dots a side, or with a side that is no multiple of 4, are left out. A Mac's card reads the first two as they are; Vulkan gets them unpacked for now.
- **An alpha of 128 or more is solid.** Packs hold both 128 and 255 for it, often in one picture; taking the highest value for solid would make 69 of 223 pictures half clear.
- Wires, gratings and fences are read without smaller copies, as with the disc's own ([PICTURE.md](PICTURE.md)). Pictures with our English words stay ours.

A pack belongs to the games whose discs have its textures; each game gets the names for all its packs. When nothing fits, the folder in the pack with a disc's number, such as
`SLPM-65692/replacements`, tells which disc is missing.

A pack is refused, in one sentence, when it is damaged, not finished downloading, for a disc that is not there, of more than 60,000 files, or larger than the space that is free. Single pictures
that are damaged or have more than 400 MB are left out, and the page says how many textures fit.

Looked at in play on 31 December 2026, with 240 sample pictures of two packs: in File 1 the bar's cellar, washroom, toilets and staircase, in File 2 four rooms of Wild Things. They stand in the
right place, with clean edges, and do not flicker. Vulkan on Linux, drawn by the processor, shows the cellar as Metal does. The samples have nothing for a person's body, so that has not been seen.

## Characters

An `.nbd` file takes the place of a character's on the disc. The game trusts every number in it, so the launcher checks them all first (`model_check.cpp`): sizes and places in the file,
textures, each corner's number, bone and material. All player characters of both discs pass.

- Its file name says little: most are renamed. **Its skeleton says whom it was made from**; the player can choose another. All people have the
  same 36 bones. Cindy's first outfit has seven more, for her dress, which the game moves in every frame; a model without them is lent them (`platform/mods.c`), or its face
  would be torn across the room.
- The skeletons of all 19 outfits of File 1 are the same in File 2, so characters made for File 2 can be worn in File 1.
- A player's character has a body of its own for its shadow, in a section that other people's files lack, and most mods lack it too: 63 of the 65 at hand. They get the one of the outfit
  they replace (`platform/mods.c`).
- Some makers' tools leave out the end of a packed texture, and the game would read on past it. Such a file is packed anew as it is added.

## Archives

The Mac's own `tar` reads ZIP, 7Z and RAR. It is started with a list of arguments, never through a shell, and is asked only for pictures and models by name: no
programs, no links, no path that leads out of the folder. More bytes than the archive promised stop it. All goes into a new folder that is moved in place only when it is whole.

## File 2: what is known of the twelve names without a texture

Of the 132 names at hand from File 2's pack, 120 are on its disc. File 2 is not in the port yet, so the rest waits for that.

| Names that begin with | The picture shows | Known |
|---|---|---|
| `156258461c91cf11`, `11860d34c23ee535`, `14292231f6ade3b2` | two walls, a brick wall | They are on File 1's disc: `r001_609`, `r001_601` and `r006_940.sld` |
| `14d32a73031525a6`, `12bedc8bc41f118b`, `1066dfca93672d26`, `144f6f3d86b5da6b`, `1890c67b47257be`, `13d5b51a7324f2` | an item each, 64 by 64 dots, with stripes at the right and below | The stripes are what lay in the PS2's memory before: the game puts a smaller picture into a larger place. So the dots come together only in play. Five share one palette |
| `143fea8356d3f889`, `15d670d82dac0069`, `10f67725b5e69a6f` | "End Of The Road", the title, the event checklist | Not found. Five menu files of File 2 (`demo_com`, `result`, `select`, `netwk` and `prize.tex`) could not be read whole by the script that looked; they may be there |

## Open

- Windows and Linux: which program or library reads the archives there.
- Textures of 32 bits.
- Other files of the disc than textures and characters; how far each game's own online play allows other models.
