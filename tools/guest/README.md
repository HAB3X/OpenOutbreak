# Guest games

Readers that bring other PS2 games' assets into Outbreak, starting with Resident Evil 4 (USA, SLUS-211.34). Work in progress:
the Studio doesn't use any of it yet.

Verified so far (2026-10-27):
- `BIO4DAT.AFS` members read with `bh_archive` (2628 members: dat, tpl, snd, bin, adx, rel...).
- An `emNN.dat` pack: u32 count, offsets at 0x10, then a 4-letter tag per entry (BIN models, TPL textures, FCV/SEQ motion).
- `re4_bin.py`: a BIN model's skeleton (16-byte bone records from 0x50: number, parent, rest offset) and its parts' vertex
  batches (DMA chains of VIF uploads: a weight table, a header with the vertex scale 1/16, V4-16 triplets of position + weight
  set, normal + strip flag, texture coordinate). em10.dat entry 551 renders as a soldier's body with a gatling gun, in
  bind pose. The strip flag is the GS's ADC bit and comes in pairs, the first two vertices of a strip: read so, 106542 of
  106762 triangles of the 385 Ganado models face the way their normals do (read as a restart at every flagged vertex, a
  triangle was lost at each join: the gap between the trousers' legs, holes in the back of the head).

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
  checked against every model and texture named), each type's models, each with its slot's role and texture as the
  decomp's em10.cpp uses the motion table (every Ganado pack runs cEm10's code): by default the body (slot 1), the head
  (2), the relaxed hands (6, 11) and a robe or the merchant's coat (16, 19); 3 and 4 are the lost-head stump and the
  parasite head, 7-10 and 12-15 the other hand grips, 18 and 20 the merchant's open coat and goods, 21 on accessories put
  on by the enemy's flags (the sack, hoods). Types 2, 10, 13, 22 and 24 have no separate head or hands. `re4_enemies.py`
  renders them: 65 types assembled and looked at (villagers, women, the merchant, Zealots and their leaders, island
  soldiers, J.J., the claw types). (Before, every slot below 21 was drawn: the hands' eight grips on top of each other,
  and the Zealots' parasite head, lying on its side, stuck out of their hoods in the game.)

- `outbreak_character.py` builds a costume model (.nbd) from a guest model on a costume's skeleton: the Ganado (em10 type
  0) as Kevin (P00_00.nbd), in File 1's bar, is drawn whole and textured and moves with Kevin's animations (Classic and
  Modern camera; the Modern camera's close shot fades him as it fades Kevin). What the game needs, each found in the game:
  - a mesh's type 3 strips are the ones whose every vertex hangs on one and the same bone, type 4 all others (both discs:
    44267 type 3 strips, every one one bone; 43816 type 4, none). All strips as type 3 drew the model invisible.
  - the costume's meshes keep their places: the guest is the first mesh (a material per texture, as Kevin's body carries
    two) and the template's other meshes are placeholders. Kevin's body split into two meshes lost the half put second,
    and his legs moved from the fourth mesh to the fifth weren't drawn.
  - the AMO's type 2 descriptor is kept as it is: its bytes aren't mesh or material counts.
  - vertices hang only on bones the costume's own vertices use: Kevin never uses bone 20 (his neck), and heads given to
    it were drawn tipped back.
  - vertices hang on the nearest bone's segment (blended with the next when it's nearly as near): Kevin's body weighed so
    looked as with his own weights (the bar, standing; other motions not compared).
  - a vertex RE4 repeats where strips meet is one vertex, and the textures share 256x256 pages: every type fits Kevin's
    slot (the villager went from 3288 vertices to 1898).
  - a held weapon hangs whole on the hand bone nearest its grip (Kevin's 19), placed as the decomp puts it in the hand
    (`re4_enemies.held`, em10.cpp's per-weapon offset and turn, Rz*Ry*Rx).
- `re4_costumes.py` builds every type, and named looks (Dr Salvador: em10 type 4 with the sack and the chainsaw), as
  launcher character mods, a folder each with the model named as the costume it replaces. All 66 fit Kevin's slot.

- RE4's own skinning (`re4_bin.read`, each vertex's [(bone, weight)]): a part header's 4th byte counts the bones its
  vertices hang on, listed from its 5th byte; a batch's weight table holds pairs of quadwords (the bones' matrix
  addresses, 4 words a matrix, numbering that list, and the count; then the weights) and a vertex's 4th position word
  picks its pair. All 161163 vertices of the 385 Ganado models: weights summing to 1, every bone in its part's list. A
  posed villager (an elbow, a knee, the head turned) bends cleanly.
- `re4_motion.py`: the FCV motions (layout from the decomp's motion.cpp, reference only; little-endian on PS2): a joint
  kind, a part and three axis key streams in one of ten key layouts, Hermite curves between keys. All 277 of em10.dat
  decode. The legs are IK chains (kind 0x10/0x20 at the hip: hip, knee, ankle; the ankle's keys are its place and turn
  in model space): `posed` bends them as ik.cpp's ikCalc does. Rendered: idle, walks, a stagger, crouches and leaps look
  as RE4's do; without the IK the feet flew up behind.
- `re4_objects.py`: the room objects ("etc" models). Every room pack (165 `rNNN.dat`) has an ETM entry, the room's etc
  archive. It is laid out as EtcModel.cpp reads it: u32 count, files from 0x20, each a 0x40 byte header with the size and
  the name at 0x20. Its `etIIVV.bin` models are BINs, II the decomp's ETCMODEL_ID. Each of the 121 BIN names has one
  content on the whole disc. A model's texture is a TPL of the archive or, for the boxes, barrels, pots and some doors, the
  TPL of an effect model registered by an `.eff` of the archive. The source of each is taken from the decomp's
  Et*_init functions (eff_sys.cpp's effect file header). `re4_objects.json` catalogues 114 of them. Left out: 7 one-triangle
  window placeholders. Included without a decomp function: two iron doors added on the PS2 (et68, et69), textured by their
  own-named TPL. All 114 rendered and looked at: crates, barrels, the drum, pots, lanterns, the armour, the statue, the gas
  cylinder, cabinets and shelves, ladders, and doors and windows with their broken parts. A TPL record's u16 at +6 says
  whether its pixels are swizzled (2 or 3) or plain (0, 1). 37 textures flagged 0 or 1 were looked at both ways: plain was
  right in every one, swizzled was noise. The 8-bit ones were checked the same way.
- `outbreak_object.py` makes one into an object of an Outbreak room model. Its geometry becomes a new mesh on a new bone
  (bh_model.add_object, as the Studio's Library objects are added), with a material per texture (the mesh's type 5/6
  arrays). Each texture becomes a new picture of the scenario's pack, painted over one of its own 4-bit square pictures.
  Sizes are RE4's millimetres / 10. In File 1's bar (the Studio's build, `new_objects` with `re4`), a barrel (et1100), a
  medium crate (et0200), the armour (et3000, 5 textures), a lantern (et1000) and a pot (et2f00) were added. The barrel,
  crate and armour were seen drawn and textured, at the size RE4 gives them next to Kevin; the lantern and pot stood out
  of the shots' views. The game ran on as the player was moved and the camera changed. The Studio's Library lists them
  (its Resident Evil 4 tab, drawn from /api/re4/model); one put down there was drawn in the game where it was placed.
- Scenery (`re4_objects.scenery`, `re4_bin`'s static layout). A room's SMD entry places its scenery models as the decomp's
  cSmd says. A placement is 64 bytes on the PS2: position, angles and scale as four floats each, then the BIN and TPL numbers.
  This was checked on all 160 version 0x40 SMDs (18957 placements). r100's 283 placements put back together make its village:
  a house with its porch and chimney, sheds, trees, fences. The scenery BINs carry no weight table, and their vertices are
  position + strip word, texture coordinate and colour (re4_bin's docstring has the counts). The 385 Ganado models read
  exactly as before: the same bytes, 106542 triangles facing their normals, 161163 weights summing to 1, and the same 65-type
  sheet. 10 of r100's pieces, named by looking, are in the catalogue: the village house, a shed, a barn, the stone gateway,
  three fences, two trees and a typewriter. A broken fence, the gateway and the typewriter were drawn in File 1's bar.
  4 rooms' SMDs (r313, r314, r322, r323) are of other versions and aren't read.

- **RE4 enemies as Outbreak enemies** (`outbreak_enemy.py`, `re4_as_enemy.py`): the Ganado on his own RE4 skeleton (37
  nodes, laid out as an Outbreak enemy's for nodes 0-21) with RE4's own weights, in File 1's zombies' place. RE4's motions
  are baked into the zombie's action slots (each zombie action's motion found in the bar, its RE4 kind from the decomp's
  em10.cpp routine names, stretched to the slot's length). Found on the way, each tested in the game:
  - the game moves an enemy by its motion's node 1 forward place, not its hips: RE4's motions travel nowhere (its code
    moves its enemies), so the travel is the planted foot's; without it the Ganados stood still in every action;
  - a motion's head says float (1) or whole-number (2) keys;
  - a zombie model has one texture page, the game keeping room for no more: textures past it drew from other pictures
    (the font); the Ganado's three are halved onto one;
  - upper body motions are cut to 13 tracks.
  In the bar the Ganados come in walking RE4's walk, grab Kevin and bite, are knocked down and get up. Not done: the other
  RE4 enemies (the same tool, a type at a time), RE4's own AI (Outbreak's zombie AI drives them), all of RE4's motions
  (24 kinds stand in for the zombie's 112).

Not done: the bosses and other enemies (their setup isn't an emNN_set.cpp), SEQ tables (motion speed), which motion is which, sounds, the other weapons and the item/stage packs, hoods and other accessories as looks;
on Outbreak's side, the Studio side, and enemies (an Outbreak enemy skeleton instead of a costume's, so they can be
fought).
