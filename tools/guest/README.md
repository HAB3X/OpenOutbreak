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

- A part's header: flags, a byte, the count of its bone palette, the palette's bone numbers, padded to 16 bytes; the
  DMA chain follows. 118 of em10.dat's 120 models now read (heads, faces, bodies, robes, hats, weapons).
- `re4_tpl.py`: TPL texture sets: u32 0x1000, count, table; 0x30 bytes a texture with width, height, pixel and palette
  offsets and the GS TEX0 (its PSM: 0x14, 4 bit). The pixels are as uploaded as 32 bit pixels (half the width, a quarter
  of the height) and are read back through the GS's memory layout (`gs_memory.py`, from the runtime's gsmemory.cpp); a 16
  colour palette is a 16 x 2 block of 8 colours a row. J.J.'s body (em10.dat entry 551 with the TPL after it, the part
  record's second byte the texture) renders correctly textured (`preview.py`); texture coordinates are in 1/256ths.

Not done: the textures of models whose TPL isn't the next entry (hands, some faces), how a Ganado is assembled from
its parts, the weight sets' bone palette (checked by animating), motion (FCV/SEQ), sounds, the item/weapon/stage
packs, and everything on Outbreak's side.
