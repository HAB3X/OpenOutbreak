# Guest games

Readers that bring other PS2 games' assets into Outbreak, starting with Resident Evil 4 (USA, SLUS-211.34). Work in progress:
nothing here is used by the game or the Studio yet.

Verified so far (2026-10-27):
- `BIO4DAT.AFS` members read with `bh_archive` (2628 members: dat, tpl, snd, bin, adx, rel...).
- An `emNN.dat` pack: u32 count, offsets at 0x10, then a 4-letter tag per entry (BIN models, TPL textures, FCV/SEQ motion).
- `re4_bin.py`: a BIN model's skeleton (16-byte bone records from 0x50: number, parent, rest offset) and its parts' vertex
  batches (DMA chains of VIF uploads: a weight table, a header with the vertex scale 1/16, V4-16 triplets of position + weight
  set, normal + strip flag, texture coordinate). em10.dat entry 551 renders as a soldier's body with a gatling gun, in
  bind pose; a few strips still come out missing.

- A BIN's part records (16 bytes, the part's data offset in the last word) run from the bones' end to the first part's
  data. A part's header (its meaning open; bone numbers among its bytes) runs to the DMA chain, whose first tag carries
  the VIF words STCYCL 4/4 and an UNPACK.
- The PS2 pack's entries are the GameCube debug build's (`include/arc/em10.h` of the decomp in ~/Downloads/re4-master,
  read as reference) numbered 4 lower. The default village Ganado (the decomp's Em10Set type 0) is body 440, head 442,
  443, hands 444-452, all textured by TPL 441: rendered complete and correctly textured.
- `re4_tpl.py`: TPL texture sets: u32 0x1000, count, table; 0x30 bytes a texture with width, height, pixel and palette
  offsets and the GS TEX0 (its PSM: 0x14, 4 bit). The pixels are as uploaded as 32 bit pixels (half the width, a quarter
  of the height) and are read back through the GS's memory layout (`gs_memory.py`, from the runtime's gsmemory.cpp); a 16
  colour palette is a 16 x 2 block of 8 colours a row. J.J.'s body (em10.dat entry 551 with the TPL after it, the part
  record's second byte the texture) renders correctly textured (`preview.py`); texture coordinates are in 1/256ths.

- `re4_catalog.py` makes `re4_enemies.json`: for the 16 Ganado packs (em10-em20, each shifted -4 from the decomp's numbers,
  checked against every model and texture named), each type's models and their textures. `re4_enemies.py` renders them:
  65 types assembled and looked at (villagers, women, Zealots and their leaders, island soldiers, J.J.); slots from 21 on
  are optional (the sack over a villager's head, the Zealots' horned helmet). em1d types 14-16 and em20 types 14-17 name
  no models of their own packs.

Not done: the bosses and other enemies (their setup isn't an emNN_set.cpp), the weight sets' bone palette (checked by animating), motion (FCV/SEQ), sounds, the item/weapon/stage
packs, and everything on Outbreak's side.
