# Resident Evil 4's weapons, and Outbreak's

The owner's goal: every RE4 weapon working inside Outbreak, the way it works in RE4. This file has what is known on both
sides, with the evidence. RE4 is the PS2 disc (USA, SLUS-211.34); the GameCube decomp in ~/Downloads/re4-master is read
as reference only (its code is not copied; the numbers here are the PS2 disc's own unless a line says otherwise).

## RE4: the catalog

`tools/guest/re4_weapons.py RE4_ISO OUT.json [RENDER_DIR]` reads every weapon item from the disc;
`tools/guest/re4_weapons.json` is its output (43 weapon items, 38 with a model). Each record: the item number and its
English name, the weapon number and type the game's code goes by, the ammunition item, the weapon pack (`wepNN.dat`:
models, textures, motions), code (`wepNN.rel`) and sound bank (`wepNN.snd`), the model's entries, the upgrade levels
(firepower, fire interval and reload in frames at 30 a second, capacity), the exclusive upgrade, the damage against a
Ganado at each firepower level, penetration, the head-hit rules and the aim sway.

### Where each number is (PS2 executable SLUS_211.34, loaded at 0x100000)

Every table was first found by the decomp's values and then confirmed by the PS2 code that reads it.

| Table | Address | Read by (PS2) | Decomp |
|---|---|---|---|
| Weapon rows: item, weapon number, type, ammo item, capacity per capacity level (22 bytes, 43 rows) | 0x3A99C0 | WeaponId2WeaponNo's loop 0x1203A8; the row count (43) at 0x2F01F4 | item.cpp:78 |
| Upgrade level counts: firepower, firing speed, reload, capacity (6 bytes, 30 rows) | 0x3A9D78 | loop at 0x121160 (bound 30) | item.cpp:124 |
| Firepower: the damage rate by level, [49][7] floats | 0x321750 | GetWepDmVal 0x1BD04C | em_dm_val.cpp:64 |
| Shotguns beyond 6 m: [3][7] floats (weapons 7, 8, 0x21) | 0x321CB0 | GetWepDmVal 0x1BD0A4 | em_dm_val.cpp:114 |
| Base damage against the Ganados: [49] ints | 0x320DF0 | GetWepDmVal's lookup (0x1BCCB8 on) | em_dm_val.cpp:9 |
| Reload: motion frames by reload level, [49][3] floats | 0x3BF338 | getReloadRatio 0x11A128 | pl_class.cpp:64 |
| Fire interval: the fire motion's shot frame by firing-speed level, [49][5] floats | 0x3BF7D8 | getSpeedRatio 0x11A098 | pl_class.cpp:160 |
| Leon's weapon files: BIO4DAT.AFS member numbers of each weapon number's pack and code, [49] | 0x328E58 | (the rows are the files ReadWepData loads) | read.cpp:727 |

GetWepDmVal (0x1BCC80) takes weapon numbers below 49 (`sltiu 0x31`; the GameCube's 0x2E) and clamps the firepower
level to 7, as the decomp's does. The PS2 values are not the GameCube's: the Red9 is 1.6 to 3.7 (exclusive 6.5) here,
1.4 to 3.5 (5.0) there; the Matilda 1.5 to 2.5 (1.0 to 2.0); the Handcannon 30 to 60 (99.9) where the GameCube row has
100; the rifle's exclusive 30 (18). So only the disc's tables are used.

- Names: Core.dat's entry 17 (an MDT of six languages, the second English) has the item names by item number. The font's
  codes were read off the item descriptions in ss_item.dat: 0x80 space, 0x83-0x8C digits, 0xA7-0xC0 A-Z, 0xC1-0xDA a-z,
  0x90 + (the mixed herbs: "Mixed Herbs (G+R)"), 0x91 -, 0x92 /, 0x94 comma, 0x95 full stop, 0x98/0x99 brackets.
- The weapon number picks the pack: ReadWepData (decomp read.cpp:819-858) sends the grenades and eggs to one module
  (0x13) and the stock, scope and special variants to their own (Red9 with stock 0x12, TMP with stock 0x14, the rifles'
  scopes 0x15/0x18 and 0x1F/0x20, the mine thrower's scope 0x19, the infinite launcher 0x1E). The PS2 file table has
  exactly those rows filled (wep18, wep20, wep21, wep24, wep25, wep31, wep32, wep46).
- Models: the entry the decomp's weapon object loads (its init: objMauser.cpp:46-56 and so on, cited in
  `model_entries`), 4 lower on PS2 as in the enemy packs, each checked to be a BIN and its texture a TPL. All 38 were
  drawn from the side and looked at: each is the weapon its name says (the silencer, the stocks and the scopes on the
  right ones; the eggs and grenades from the player's pack pl00.dat). The decomp's comments name some modules wrongly
  (wep02.cpp calls weapon 2 the Punisher; the disc's names and the weapon rows say weapon 2 is the Handgun, 1 the
  Punisher), so the names here are the disc's.
- Sounds: every firearm has a `wepNN.snd` bank. Its layout (eight 0x20BEB6CA words, then 0x20 byte records) isn't
  decoded yet.

### The weapons (level 1 to the last level; frames at 30 a second)

| Item | Name | No. | Firepower | Damage vs Ganado | Fire interval | Reload | Capacity | Exclusive |
|---|---|---|---|---|---|---|---|---|
| 0x23 | Handgun | 2 | 1.0-2.0 | 150-300 | 14/12/10 | 52/44/26 | 10-25 | head x10 1 in 2 |
| 0x21 | Punisher | 1 | 0.9-1.9 | 135-285 | 14/12/10 | 51/44/25 | 10-28 | penetrates 5 |
| 0x25 | Red9 | 3 | 1.6-3.7 | 240-555 | 16/14/12 | 71/66/50 | 8-22 | firepower 6.5 |
| 0x26 | Red9 w/ Stock | 3 (type 2) | as the Red9 | | | | | |
| 0x27 | Blacktail | 4 | 1.6-3.2 | 240-480 | 14/12/8 | 51/44/25 | 15-35 | firepower 4.5 |
| 0x03 | Matilda | 0x11 | 1.5-2.5 | 225-375 | 14 | 52/44/26 | 15-30 | capacity 100 |
| 0x29 | Broken Butterfly | 5 | 13-28 | 1950-4200 | 21 | 110/90/70 | 6-12 | firepower 50 |
| 0x2A | Killer7 | 6 | 25/30/35 | 3750-5250 | 21 | 55/46/28 | 7/10/14 | |
| 0x37 | Handcannon | 0xF | 30-60 | 4500-9000 | 35 | 110/86/55 | 3-10 | firepower 99.9, infinite |
| 0x2C | Shotgun | 7 | 4.0-8.0 | 600-1200 | 46 | 91/73/50 | 6-18 | |
| 0x2D | Striker | 8 | 6.0-12.0 | 900-1800 | 33 | 90/72/50 | 12-28 | capacity 100 |
| 0x94 | Riot Gun | 0x21 | 5.0-8.0 | 750-1200 | 46 | 91/73/50 | 7-17 | firepower 10 |
| 0x2E | Rifle | 9 | 4.0-12.0 | 600-1800 | 82 | 120/97/70 | 5-18 | firepower 30 |
| 0x2F | Rifle (semi-auto) | 0xA | 7.0-15.0 | 1050-2250 | 55 | 70/57/40 | 10-24 | |
| 0x30 | TMP | 0xB | 0.4-1.2 | 84-252 (base 210) | 3 | 71/58/35 | 30-250 | firepower 1.8 |
| 0x34 | Chicago Typewriter | 0xC | 10 | 1500 | 3 | 85 | 20-50 | infinite |
| 0x36 | Mine Thrower | 0xE | 1.0 | (the mine's own) | 40 | 103/77 | 5/7/10 | |
| 0x35 | Rocket Launcher | 0xD | | 9999 | 72 | | 1 | |
| 0x38 | Combat Knife | 0x10 | | 200 | 31 | | | |
| 0x01 | Hand Grenade | 0x13 | | 2500 | | | | |

The JSON has the rest (silenced and scoped variants, the Custom TMP, Ada's and the mercenaries' items, the
Incendiary and Flash Grenades, the eggs, the P.R.L. 412 and the Bowgun). Notes on the table's own facts:
- Item 0x28's name is "Blacktail w/ Silencer", but its weapon row is weapon 0x2E type 1, as the P.R.L. 412 (0x41):
  wep51.dat, infinite. Neither is in the decomp (the PS2 added them), so their models aren't named yet.
- The Killer7 has 3 firepower levels in the level table (25, 30, 35).
- Damage vs Ganado is the base damage times the firepower rate. The PS2's base (Dmg_tbl_em10) is 150 for every firearm
  but the TMP's 210 (the GameCube's 150), the knife 200 (100), the rocket 9999, the hand grenade 2500, the P.R.L. 412 250;
  the Ganado variants and armour then scale it (em10SetDmVal, below).

### Rules in RE4's code (the GameCube decomp; the PS2 code not yet compared)

- **Penetration** (PlWepHitCheck2, pl_wep.cpp:213-286): one shot hits up to this many enemies along its line: the Punisher
  2 (5 above firepower level 6), the Broken Butterfly and Killer7 3, the rifles and the Handcannon 5, the knife and blasts
  20, the rest 1. The blast weapons (0x12-0x14, 0x16, 0x17, 0x29, 0x2D) hit a sphere instead of a line.
- **Head hits** on Ganados (em10SetDmVal, em10.cpp:25880-25990): x1.2, the rifles x5. Every firearm then has a 1 in 12
  chance of x10 (a critical: the head bursts; not the knife, grenades, the mine thrower and a few others); the Handgun
  above firepower level 5 (its exclusive) a 1 in 2 chance; the shotguns within 6 m (36,000,000 squared units) a 1 in 3.
- **Shotgun falloff** (GetWepDmVal, em_dm_val.cpp:124): beyond 6 m the shotguns use their own lower rates (the Shotgun
  1.4-3.0 instead of 4.0-8.0).
- **Ganado variants and armour** (em10SetDmVal): Zealots x0.556, soldiers x0.455, J.J. x0.667; armour /4 (the armoured
  types /8 or /32); a hit on an exposed parasite x2.
- **Aim sway** (cObjWep::setAbility; pl_wep.h:78): the aim drifts within 5.73 degrees up and down and 2.86 across; the
  Red9 with stock and the Matilda 1.146 and 0.572 (objMauser.cpp:54, objVp70.cpp:61); the TMP 7.0 and 2.1 without the
  stock, a fifth of 5.73 and 2.86 with it (objMachinegun.cpp:69-88). The PS2 code's values aren't read yet (the
  constants aren't plain floats in the .rel files: they're built by instructions).
- **Laser sight** (cObjWep::drawLaserSight, objWep.cpp:213-286): drawn from the muzzle to what the aim line hits while
  aiming, with a dot on an enemy; a hit closer than 0.5 m draws nothing.
- **Fire interval and reload**: the fire motion allows the next shot at its shot frame (pl_handgun.cpp:400 checks the
  shot frame less 2); the reload motion runs for the reload frames. Both are the merchant's FIRING SPEED and RELOAD SPEED
  numbers (item.cpp getSpeedRatio, getReloadRatio: frames / 30).

## Outbreak's weapons (File 1, read in the running game)

Found with the recompiled game headless (tools/ai_scenario.py's runs into J's Bar, the --control FIFO's peek, poke and RAM
dumps, a PS2_TRACE_ENTER build's $PS2_TRACE_ARGS and live watches, and `--log iop` for the disc reads). Addresses are File 1's
(GAME.BIN is loaded at 0x540000, SINGLE.BIN at 0x820000).

- **An item** is a record at 0x3967D0 + 0x3C x n: +1 the room (0 carried), +6 the kind, +0x24 the rounds, +0x2B its class. A
  character's item in hand is +0xC7C (u8, an item number; 0 none), its pack the 9 bytes from +0xC84 (four slots, its own
  item, four in it): at the bar's start Kevin's .45 Auto is his own item (+0xC88 = 0x51), not in hand; Equip in the status
  screen puts it in +0xC7C.
- **Item classes** come from the scenario's item0NN.dat (r001.afs's item001.dat from 0x38 holds exactly the game's table at
  0x716980; 0x18 bytes a class): +0 flags (1 a weapon; 0x2000/0x4000/0x8000 one that fires), +4 u16 (the icon? 0x81 the
  HANDGUN's), +8 the magazine (the HANDGUN 15, Kevin's .45 7, Mark's 15), +0xE and +0xF two weapon numbers, +0x12 the item
  kind. 0x584790 returns +0xE, 0x584800 +0xF. The weapon in hand's number is the character's +0xCA8: Kevin with his .45 7
  (his class has 7 in both), Mark (a partner) with his handgun 0x33, his class's +0xF (+0xE is 1). Item kinds 0 HANDGUN, 4
  the magnum revolver (class 0x25, weapon 5), 0x190 Kevin's .45 (class 0x12), 0x191 Mark's handgun (class 0x13).
- **The weapon number** keys everything else:
  - equipping loads `data/rom/motion/weapon/wpNN.wmd` (0x682750, called by 0x1D6C30 with 0x584790's number; NN decimal)
    and the sound bank `weaponNN.snd` of adxsnd.afs (0x1D6EF0; a missing bank is skipped). The wmd files hold float key
    curves (the gun's parts' motion: its slide and hammer); only 16 numbers have one.
  - a shot makes an attack (0x5A9960: the owner, the number, table 0) from the fire code (0x5524C0), which reads the
    weapon's **parameters**: 0x6E5940 + 0x44 x number (0x40 of them; +0 flags, 0x837 the handguns'; +6 the number; the rest,
    floats and offsets, open);
  - the **attack record**: 0x6E7C90 + 0x20 x number (70): +0x12 its type (3 a firearm, 1 melee, 6 an explosion, 0 a push),
    +0x13 its number, +0x14 and +0x10 (100/180/250 and 0-2 for the guns; their meaning open);
  - the **damage** (0x578300, called by the hit routines at 0x54A2F8 and on with the target, the attacker, the record and a
    multiplier): numbers 0-127: base[number] (s16 at 0x700090: the HANDGUN 1 140, Kevin's 7 450, the magnum 5 1000, Mark's
    partner gun 0x33 130) x the enemy kind's percentage / 100 (the enemy's +3 picks a table from the pointers at 0x707390;
    in it [number][distance], 4 bytes each, the distance under 200, under 600 or beyond: File 1's zombies, kind 1: the
    HANDGUN 100, 80, 60, Kevin's .45 100, 90, 80); Mark (character type 1) x1.5 for numbers 0x22, 0x23, 0x26, 0x27, 0x29,
    0x2A, 0x35-0x37; then x the attacker's +0xBC4 (1.0; the damage cheat's multiplier) x the hit's own multiplier (one
    Red9 hit did 480, twice 240: Outbreak's critical); clamped to a s16. The multiplier is 0x636990's (the attacker, the
  attack): a critical, 2.0, with the weapon parameters' +0xC as a percent chance (the HANDGUN 3, Kevin's .45 2, Mark's partner
  gun 5) plus the attacker's +0xBB0, or always with its +0xBA4 bit 0x800; 1.0 otherwise. It doesn't depend on where the hit
  lands. Numbers 200 and up are fixed (the
    record's +2), 128-199 none. 0x60F0C0 takes it off the enemy's hit points (+0x544 -= +0x138).
- **The model** of a weapon is the object of the scenario's OBJSnn.NBD (r001.afs's OBJS01.NBD: 58 objects, each a root
  bone with its mesh in the same order) whose root bone's id (+68 of its record) is the item kind: the same object lies on
  the floor and is held. Seen: OBJS01's mesh 0 (id 0) scaled to 0.3 shrank the bar's HANDGUN on the counter; mesh 41 (id
  400, 0x190) scaled 3x made Kevin's .45 in his hands three times the size. An object hangs on its root's three child
  bones (the HANDGUN: 238 vertices on the first, the frame; 181 and 48 on the others).
- **Firing** is semi-automatic: the attack held fires once. Tapped every 2 frames, the HANDGUN's motion fires every 15.9
  frames on average (24 shots; the frame counter at 0x23BA98, +62 in 2.07 s), so 15 or 16 frames.
- **Reloading** loose rounds (Handgun Rounds, kind 0xFA) loads one round each 10 frames while R (L1) is held: 6, 7 at
  frame 12, 8 at frame 22, the motion (+0x54F 0x1C) over at frame 52; R tapped loads one. Each round goes through 0x583450
  (the weapon item, the ammunition item, at most how many: it takes the least of that, the room under the class's magazine
  and the ammunition, and drops an emptied ammunition item), called by 0x583140 from the reload step 0x5C4270 (found by the
  function entry counts of a reload against those of standing still).
- **The aim step** 0x555210 (a character, once a frame while aimed) starts an attack (0x5562F0) on the pad's new press 0x20
  (+0xF78; +0xF80 holds what's held). The game's frame counter is 0x23BA98.
- Enemies in the bar are records 45 on of 0x3FFCA0 (0xD90 bytes; 0x425EF0 on): hit points +0x544, kind +3.

## RE4's weapons in Outbreak: the Red9 (File 1)

`tools/guest/re4_weapons_outbreak.py RE4_ISO OUT.patch build/english-file1.patch` makes the Outbreak scenario's HANDGUN
(class 0x24, kind 0) the Red9, through the data above:

- the model: OBJS01's object 0 (floor and hand) is the Red9 (wep03.dat entry 2, its texture a new TEX picture in the format
  of the one the HANDGUN shows), scaled from RE4's millimetres to centimetres, its grip (the middle of the lowest quarter)
  where the HANDGUN's was, all of it on the frame's bone. OBJS01 grows from 819,904 to 888,448 bytes, so NETBIO00.DAT is laid
  again at the end of the disc (bh_studio_build.compose, the English patch carried inside);
- the class: magazine 8 (the Red9's level 1), weapon number 8 in both +0xE and +0xF. 8 is a number no class of File 1's five
  scenarios uses, a firearm's record, and has wp08.wmd and weapon08.snd;
- weapon 8 in GAME.BIN: the HANDGUN's record, parameters and percentages, base damage 240 (RE4: 150 x the Red9's level 1
  firepower 1.6 against a Ganado), every enemy kind's nearest-distance percentage at every distance (RE4's handguns don't
  lose damage with distance; Outbreak's HANDGUN loses 20% beyond 200 and 40% beyond 600);
- every placed HANDGUN loaded with 8 (its quantity in each variant's table that makes it the HANDGUN);
- its name and description, RE4's ("Red9", "A powerful 9mm handgun.", read from ss_item.dat's descriptions by item
  number), in romdata.afs's itmsg.dat records 8 and 0x88 (the HANDGUN's: the status screen showed their English patch text
  for the bar's HANDGUN), the file given whole with the English patch's text in it (compose lays a later patch's bytes only
  where an earlier one left the disc's);
- in every scenario with the HANDGUN (class 0x24 of kind 0: scenarios 1, 2, 28 and 41; 35 has none), since the messages
  are all scenarios'.

The name and description were seen in the status screen ("Red9", "Ammo 8", "A powerful 9mm handgun."). Decisions,
Decisions (scenario 41) started and played with the patch: its class 0x24 read magazine 8 and weapon 8 in the game's
table, its eight HANDGUNs loaded with 8 (the model there not looked at). The icon is still the HANDGUN's: itemicon.img
(romdata.afs, 271,616 bytes, no header; a 256 colour palette at its end) isn't read yet.

Seen in the game (headless, J's Bar, Kevin, the "Enemies can't touch you" cheat on so the zombies don't grab him; no
other change):
- the Red9 lies on the bar's counter where the HANDGUN was, textured;
- Kevin picks it up, the status screen says Ammo 8, Equip puts it in his hand (+0xC7C 3, +0xCA8 8), aiming holds the Red9;
- each hit on a zombie (kind 1) took 240 hit points at any distance (800 to 560, 700 to 460); one hit took 480 (Outbreak's
  own critical); the rounds went 8, 7, 6, ...;
- fired as fast as tapping allows: 15.9 frames a shot (RE4's Red9 at level 1: 16);
- reloaded from Handgun Rounds: Outbreak's way, a round each 10 frames while held (RE4's: the magazine in 71 frames).

The patch also gives the RE4 weapon no Outbreak critical (its parameters' +0xC 0): RE4 has no chance of a critical on
any hit, only on head hits.

### RE4's rules the data can't hold (src/guest_weapons.cpp)

Native overrides (config/file1.toml, src/file1.cpp) of the characters' update (0x6383E0), a character's control step
(0x637C60: the characters' update calls it right after copying the pad into the record with 0x1AFC60; it replaced the
aim step 0x555210 as the gate's place, as the firing and an automatic weapon's repeat read the pad outside the aim step)
and the rounds loaded (0x583450), acting only for a weapon number of the table there (8, the Red9: shot frames 16 and reload 71,
the PS2's PlShotFrameTbl and PlReloadSpeedTbl at level 1) and only in single play; every other weapon runs the game's own.
`BH_WEAPONS_LOG=1` logs each attack let through or held back and each reload.

- **The fire gate**: an attack press reaches the aim step only 16 frames after the last one let through. Seen (taps every
  1.5 frames): every press at +15, where Outbreak's own motion would fire again, held back; attacks let through 18 frames
  apart (the taps reach the game every 3 frames at best).
- **The reload**: a reload's first round loads the whole magazine (R tapped once: 3 to 8 at frame 12, 5 rounds out of the
  Handgun Rounds, 12 to 7), and no attack is let through until 71 frames after the reload began (the motion seen at frame
  5582: presses held back to 5651, the first let through at 5654).
- Kevin's own .45 with the same build and no RE4 patch: fires as before, nothing logged.
- **One shot a press** for every RE4 weapon but the TMP: after a press the attack is hidden until it's let go. Hiding it
  only while held made the game take it coming back as new presses (the Red9 held 2 s fired 4 rounds); latched, the Red9
  held 2 s fires one round, the RE4 rifle on the assault rifle's automatic data one (Outbreak's assault rifle fires while
  held), the Matilda one burst of 3. The TMP (automatic) is let through every 3 frames while held (logged), but Outbreak's
  automatic motion fires 5 rounds in 46 frames: the gate can't make it faster.
- With the gate in the control step: the Red9 tapped every 1.5 frames fires every 18 frames (the taps reach the game every
  3); the rifle every 82.5 (its 82).

- **Head hits**: an enemy's hit spheres are a table of 20 byte entries at its +0x1D8 (offset x, y, z, radius, then the
  bone byte at +16), their count at +0x1E0, their places this frame at +0x1DC (12 bytes each). The hit routines (0x54A040's
  loop and its copies) keep the sphere nearest the shot (its number on the stack at +0xCC) and store it at the enemy's
  +0x13E after adding the damage to +0x138; the enemy's update takes +0x138 off its hit points later (0x60F0C0, a0 the
  enemy, a1 the attacker). A zombie's (kind 1) three spheres: bone 0x15 (radius 25, about 137 up: the head), 10 (radius 32,
  the chest), 3 (radius 30, the legs). So the override of 0x60F0C0 (chained before the one-hit cheat's in src/file1.cpp)
  gives an RE4 weapon's hit on a zombie's head sphere RE4's head rule: x1.2 (rifles x5), a 1 in 12 chance of x10, the
  shotguns within 6 m (600 centimetres) a 1 in 3 chance of x10 too (em10SetDmVal, em10.cpp:25919-25978). Seen with the
  Red9, 36 shots aimed high at zombies kept alive (their hit points put back each shot): 21 head hits, 19 of 240 made 288
  and 2 criticals of 2400 (expected 1.75); body hits stayed 240. The random numbers are the override's own (a seeded
  mt19937: runs stay the same for the same input).

Not done:
- head rules for enemies other than zombies (their head spheres' bones not read yet), RE4's other enemy-dependent rules
  (the Ganado variants and armour have no Outbreak counterpart);
- penetration (1 for the Red9, as Outbreak's HANDGUN seems to hit one enemy: not checked), aim sway (Outbreak's aim locks
  on), RE4's reload can be cancelled (Left Shift) after its magazine is in, where RE4's can't;
- the icon is still the HANDGUN's; the sound is weapon08.snd (Outbreak's, not RE4's: RE4's banks aren't
  decoded); the upgrade levels (the merchant's) have no Outbreak counterpart;
- only File 1; the launcher doesn't build the patch yet.

### Decisions (the owner's, 2026-10-27)

- RE4's handguns (and every RE4 weapon but the shotguns) lose no damage with distance: the weapon's percentage against an
  enemy kind is Outbreak's nearest-distance one at every distance.
- Outbreak's per-enemy resistance is kept: the percentages are the Outbreak weapon's it replaces.
- RE4's raw damage numbers (against a Ganado) are used against Outbreak's hit points (zombies 700-800), unscaled.

### More RE4 weapons in File 1 (2026-10-27)

`re4_weapons_outbreak.py`'s WEAPONS list, each made in every scenario whose item classes have the Outbreak weapon, each
seen in J's Bar (the test put the weapon at the HANDGUN's place on the counter and its ammunition by Kevin's start: the
bar's items 3 and 2 given another kind in every variant's table):

| RE4 weapon | In place of (class, kind, weapon) | Weapon number | Scenarios | Seen |
|---|---|---|---|---|
| Red9 | HANDGUN (0x24, 0, 1) | 8 | 1, 2, 28, 41 | above |
| Shotgun | Shotgun (0x26, 11, 0xC) | 0x13 | 1, 2, 35 | "Shotgun", Ammo 6, RE4's first description line (its second doesn't fit Outbreak's 60 bytes); RE4's pump shotgun in Kevin's hands; 900 a hit close up (600 x Outbreak's 150% for zombies under 6 m); shots let through 47-48 frames apart (the gate 46); Shotgun Rounds (kind 0xFE) load the magazine at once (2 to 6 at frame 12), nothing fired until 91 frames from the reload's start |
| Broken Butterfly | Magnum Revolver (0x25, 4, 5) | 0xE | 1, 2 | "Broken Butterfly", Ammo 6, "A very powerful .45 magnum revolver."; the revolver in his hand; 1950 a hit; Magnum Revolver Rounds (0xFC) load 1 to 6 at frame 42, fire from 110 frames on; shots 23-26 frames apart: Outbreak's magnum motion is slower than RE4's 21 frames, which the gate can't shorten |

| Matilda | Burst Handgun (The Hive's 0x25, 8, 9) | 0x11 | 28 | "Matilda", Ammo 15, "A 9mm handgun with Burst-Fire capability."; three rounds a press (15, 12, 9: Outbreak's burst handgun's motion, as RE4's Matilda fires); held, seen from the front |
| TMP | submachine gun (The Hive's 0x26, 10, 0xB) | 0x15 | 28 | "TMP", Ammo 30, "A fully-automatic machine pistol. Fires custom 9mm's."; held fire 7 rounds in 46 frames (Outbreak's automatic motion; RE4's TMP 3 frames a shot); held, not clearly seen |

The Hive was tested by its own items 1-3 put at Kevin's start (room 8) as the two weapons and Handgun Rounds; no enemy came
in reach there, so the Matilda's and TMP's damage (225 and 84, set in GAME.BIN as above) wasn't seen in a hit. The class
of a kind is found by the item file's class count now (+0x1C of item0NN.dat: the bar 0x49, Hellfire (r002) 0x3E,
The Hive and Below Freezing Point (r035) 0x41, Decisions, Decisions 0x43): the classes differ by scenario (The Hive's 0x25 is the burst
handgun, the bar's the magnum revolver).

- The shotguns' distances: RE4's 6 m (GetWepDmVal) is Outbreak's third distance (beyond 600), so the RE4 shotgun keeps the
  near percentage to 6 m and beyond it the near one x RE4's far rate over its near rate (the Shotgun's 1.4 / 4.0: 52% for
  zombies, whose near one for Outbreak's shotgun is 150). Each distance's flag (the percentages' second halfword) is kept.
- Weapon numbers 0x13, 0xE, 0x11 and 0x15 have no wpNN.wmd (only 16 numbers have one); equipping them works, so the loader
  passes a missing file. Numbers no class uses (over each item file's real class count): 0, 3, 6, 0xA, 0xD, 0x10, 0x12, 0x17,
  0x19, 0x26, 0x28, 0x2D, 0x2F-0x31, 0x39-0x3B; up to 0x2E (46) a weaponNN.snd exists to copy the sounds over.
- An Outbreak weapon's messages are the item kind's: the HANDGUN's 8, the Shotgun's 0x12 (kind 11), the Magnum Revolver's
  0xC (kind 4), each seen in the status screen. Kinds and messages aren't the same numbers past the handguns (kind 10, the
  submachine gun in OBJS28, is message 9: seen, the TMP's text in its records 0x11 and 0x91; kind 8, the burst handgun,
  message 8: seen). The table between them isn't found yet; each weapon's is checked in the status screen. Ammunition: kind 0xFA Handgun Rounds, 0xFC Magnum Revolver Rounds, 0xFE Shotgun Rounds.
- The other Outbreak firearms are in other scenarios' OBJS models only (scenario 28: the burst handgun, kind 8, and the
  submachine gun, 10; 41: the assault rifle, 14, the rocket launcher, 20, a large handgun, 32; 35: handguns of kinds 1 and
  3; the grenade launchers, 25, 27 and 23): the next RE4 weapons (TMP, rifle, rocket launcher, Matilda, Punisher, Blacktail,
  Killer7) need those scenarios to test in. Kevin's and Mark's own handguns (kinds 400, 401) are characters' own items.
- Sounds: the bank loaded with a weapon in hand is adxsnd.afs's weaponNN.snd of its number, so each RE4 weapon's number is
  given a copy of the bank of the Outbreak weapon it replaces (RE4's banks aren't decoded): NETBIO01.DAT is laid again too.
  Seen: equipping the RE4 Shotgun read 30 sectors (weapon12.snd's size, the Outbreak Shotgun's) from the moved adxsnd.afs,
  where weapon19.snd has 32; not heard (headless).
- The Shotgun's falloff seen: 900 a hit close up, 312 beyond 6 m (600 x 52%).

### Below Freezing Point and Decisions, Decisions (2026-10-27)

| RE4 weapon | In place of (kind, weapon) | Weapon number | Scenario | Seen |
|---|---|---|---|---|
| Punisher | Handgun SG (1, 2) | 0x12 | Below Freezing Point (r035) | "Punisher", Ammo 8 after 2 shots of 10, "This 9mm handgun will blast a hole through two enemies!"; a shot a press |
| Killer7 | Magnum Handgun (3, 4) | 0x10 | Below Freezing Point | "Killer7", Ammo 7, "A very stable yet powerful .45 magnum."; fired 7 to 6 |
| Rocket Launcher | rocket launcher (20, 0x14, an explosion's record) | 0x17 | Decisions, Decisions (r041) | equipped (weapon 0x17), held, fired 1 to 0 |
| Rifle | assault rifle (14, 0xF) | 0x19 | Decisions, Decisions | equipped, a shot a press, 82.5 frames apart tapped, held fires one |

Tested with the scenario's items 1-3 put at Kevin's start (Below Freezing Point's start room 1 at 6811, -3700, 9032; Decisions'
room 80 at 4770, 0, 8766) as the weapons and Handgun Rounds. No enemy was in reach, so their damage per hit (135, 3750,
9999, 600 as set in GAME.BIN) wasn't seen; the models in the hand weren't seen clearly (dark rooms, Kevin turned away).
In Below Freezing Point the player's record is still the first (the character select's first, Kevin).

## New item kinds (research, File 1)

The owner wants every RE4 weapon, so new item kinds rather than only replacements. What a kind is tabled by, each found
in the running game:

- **Kinds are numbered by category**: GAME.BIN's table at 0x6FE4E0 has (first kind, count) per category, u16 pairs:
  firearms 0 (33 kinds: 0-32), melee 100 (20), 150 (10: thrown), magazines 200 (12), rounds 250 (14), ... (9 categories;
  the herbs 300, the characters' own items 400 and the event items 10000 on). The status screen (0x6ADFA0 on) finds an
  item's category by it and keeps the kind's number in it.
- **Item messages** (romdata.afs's itmsg.dat): four bytes, the 4th the entry count (116), and 128 four-byte entries from +4, then the names, 0x40
  bytes each from 0x204, and each name's description 0x80 records later. The status screen (0x6AE040's loop) searches the
  entries of the item's category, entry indexes from the byte table at 0x6FE508 (firearms 0-23, melee 24-43, 44-47, 48-59,
  60-73, 74-92, 93-110, 111-126), for the one whose 4th byte is the kind's number in its category; the entry's index i is
  the name record (0x204 + 0x40 i). Seen: Kevin's .45 (kind 400: category 6, number 0) is entry 93, its name read from
  0xB9AB04 (the trace's find on that record while the status screen showed it). Entries 116-127 are unused; every
  firearm entry (0-23) is used.
- **Firearm kinds no message names** (so no class, model or item of any scenario can be one): 9, 0xC, 0xF, 0x10, 0x11,
  0x12, 0x15, 0x16, 0x1E. They're the room for new RE4 firearms (Blacktail, Chicago Typewriter, Handcannon, Riot Gun,
  Mine Thrower, Striker, the semi-auto rifle...), 9 of them; the melee category has 20 kinds for the knife.
- **Item classes**: the scenario's item0NN.dat holds [3, the class count, ...] at 0x18 with the sub-tables' offsets, the
  class rows from 0x38. The loader (0x561E40) copies the rows into GAME.BIN's 0x716980 and a 4-byte per-class table into
  0x716770 (memcpy of count x 0x18 and count x 4); the start-up (0x561698, 0x5616AC) clears 0x716980 for 3096 bytes and
  0x716770 for 516: room for 129 classes, where the scenarios have 0x3E-0x49. So a scenario's classes can grow by about 60:
  the item file grows (bh_vdisc, as bh_items.grown grows its items; Decisions, Decisions' own item file is 11,360 bytes
  where the bar's is 6,848, so the size isn't a limit there).
- **The model** is an object of the scenario's OBJSnn.NBD whose root bone's id is the kind: a new kind's model is a new
  object (bh_model.Model.add_object, as the Studio adds objects to rooms) with its root bone's id set to it.

So a new RE4 firearm needs: a class row (copied from the weapon it plays like, its kind, magazine and weapon number), its
OBJS object, a message entry and records in the firearm range (the range table at 0x6FE508 moved on by one for every later
category, every later entry and record moved down: itmsg.dat rewritten), its icon (itemicon.img: not read yet) and items
of it placed.

### New item kinds built (tools/guest/re4_weapons_kinds.py, 2026-10-27)

**Nothing reads item messages by a fixed index.** In the trace build every read of the itmsg buffer (gp-0x5CB0's pointer,
0xB99F40 in the bar) was found while the status screen, picking up and the pick-up message ran: the readers are 0x6ACC60
(the pick-up message), 0x6ACF70 and the status screen's 0x6ADF64, 0x6AE024 and 0x6AE0A8, each searching its category's
range for the kind's number; the pointer itself is read by those and the loader (0x6AB5F0-0x6AB810) only. File 1 has no
item box. Saving and loading a file weren't traced (they keep kinds, not messages, as far as the save's layout shows).
So an entry inserted at the end of its category's range, with the later entries, records and range bytes moved on by one,
is found by every reader: in the game the six new firearm entries are 24-29 and the knife's 50 (the melee range moved to
30-50), the count 123.

**The model needs the object list too.** A new object (a copy of the like kind's bones and mesh, root id the new kind)
wasn't drawn until it was in the AHI's first node (flags 0x80000000: one word per object, its root bone's number): the
game's model id list (count 0x3ACBF0, ids from 0x3ACBF4, built at 0x1D6230) takes the objects' count from that node
(0x1A2090) and each root from it (0x1A20C0), and 0x342450 finds an item's model by searching that list. With the node
grown the list has 63 ids in the bar (9, 0xC, 0xF, 0x11 and 0x78 the new ones), the Blacktail's floor object gets model 58
(+0x242) and the knife's 62, and each new model is drawn on the floor and in the hand.

**The knife is turned.** RE4 keeps its knife standing in Leon's hand (handle to tip along (-0.4, 0, 0.92)); Outbreak's
Kitchen Knife lies along -x like a gun, its edge down. Both lie flat to y (Outbreak's blade 0 thick, its handle 1.4; RE4's
1.2 and 2.1), so the RE4 knife is turned about y until handle-to-tip runs along the Kitchen Knife's, and its handle's
quarter put on the Kitchen Knife's (`"hold": "blade"`). RE4's size is kept (47 cm against the Kitchen Knife's 33).

| RE4 weapon | kind | like | weapon | scenarios | magazine | seen in the game |
|---|---|---|---|---|---|---|
| Blacktail | 9 | 0 (Handgun) | 0xA | 1, 2, 28, 41 | 15 | floor, hand, name, magazine; 240 a hit, head 288; reload loads the whole magazine |
| Striker | 0xC | 11 (Shotgun) | 3 | 1, 2, 35 | 12 | hand, name/description; 1350 a hit, critical 13500 |
| Riot Gun | 0xF | 11 | 6 | 1, 2, 35 | 7 | hand; 1125 a hit |
| Rifle (semi-auto) | 0x10 | 14 (assault rifle) | 0xD | 41 | 10 | 1050 a body hit (weapon number on the Blacktail's class); its own scenario not entered |
| Handcannon | 0x11 | 4 (Magnum Revolver) | 0x26 | 1, 2 | 3 | hand; 5400 a head hit |
| Chicago Typewriter | 0x12 | 10 (submachine gun) | 0x28 | 28 | 20 | hand in The Hive (weapon 0x28); 1500 a hit, head 1800 |
| Combat Knife | 120 (melee, the category made 21) | 102 (Kitchen Knife) | 0x2D | 1, 2, 28 | - | hand (held and ready), name, description; 240 a head hit |

The Striker's 1350 and the Riot Gun's 1125 are 1.5 times RE4's 900 and 750, one factor for both: it fits the zombie
percentage of the shotgun's rows they copy (Outbreak's per-enemy rates, kept by the owner's decision), not yet traced to
the table. The damage checks used test items placed in the bar and, for weapons without an item
there, the weapon number poked into the Blacktail's class; a hit by an RE4 weapon is logged with BH_WEAPONS_LOG=1.

**In the Studio**: the Library's "RE4 weapons" lists the weapons an item of the scenario can be (tools/bh_studio.py
`/api/re4/weapons`, re4_weapons_outbreak.placeable: those made in it), each with a picture drawn from the RE4 disc; one picked
is put down loaded by clicking in a room (an item with "re4", the weapon's number). A build with such an item makes the
weapons (re4_weapons_outbreak.made) and the scenario's item changes inside the item files they grow, without the items laid
beside the like kinds. Seen: a Blacktail and a Combat Knife put in the bar by the Studio's build, picked up by Kevin
(Blacktail, Ammo 15, on the status screen), with an item changed in the same build.

### Icons (tools/guest/re4_weapons_icons.py, src/guest_weapons.cpp)

romdata.afs's itemicon.img is 117 icons of 48 x 48 palette indexes (rows of 48), then two palettes of 256 RGBA colours
kept in the GS's CSM1 order (the second and third eighths of every 32 swapped: the game's icons are smoother read so,
112,883 against 131,984 summed neighbour differences an icon). An item message's entry names its icon: byte 0 the palette
(0 for weapons, 1 from the herbs on), byte 1 the icon.

How the game uses it (traced in File 1's bar, the status screen opened twice):
- 0x6A5BA0 loads the file at the icon heap (0x306620's pointer, 0xBB11C0) when the status screen first opens (0x49C00C
  then says it is loaded) and calls the setup, 0x6A5CB0 (a1 the file), each time it opens; then file.img's setup
  (0x6A5F20) at the end the first returns.
- The setup fills the table at 0x720AA0 (+0xC the count, +0x10 an icon's bytes 0x900, +0x18 the first icon, +0x1C the
  palettes) with the count 117 an immediate (0x6A5CEC), so the palettes are read after 117 icons; it writes the palettes'
  GS packets after them (0x5D00 bytes) and returns the end of those, where file.img goes.
- An icon's bytes are found only by 0x6A71B0 (the table + 0x18 + the icon x +0x10), called by the uploader 0x6A71D0. No
  other code reads the base, the size or the count (the code reading +0x18 elsewhere reads it of other tables).
- The same table is used for other pictures in play (0x6A6710/0x6A69F0 set it to a 1024 x 256 picture with three palettes
  before the status screen), so it isn't the item icons' alone.
- Raising the count in GAME.BIN does nothing: the code is recompiled (seen: the table kept 0x75 and every icon went blank).

**What was changed.** The engine now holds more icons than 117:
- The file keeps the game's 117 icons and palettes where they were, and after the palettes come a 0x40 byte head ("RE4I",
  the count) and the RE4 icons, numbered from 117.
- `GuestWeapons::IconSetup` (an override of 0x6A5CB0) keeps the extra icons aside before the game's setup runs (its packets
  would write over them), lays them at the end it returns and returns the end past them, so file.img goes after. When the
  setup runs again without the file being loaded again, it lays the icons it kept again.
- `GuestWeapons::IconAddress` (an override of 0x6A71B0) gives an icon from 117 on from there.
- Every RE4 weapon has an icon of its own (117-132). The game's own icons are as they were.

Seen on the status screen, opened twice: Blacktail, Striker, Riot Gun, Handcannon, then Red9 and Combat Knife; Kevin's .45
(icon 93, palette 1) as before. Each icon is the RE4 model rendered from the side (re4_weapons.render), cut from its
background, 44 pixels on its longest side, on the old icon's background colour, each pixel the palette's nearest colour.

### The Mine Thrower (src/guest_weapons.cpp ShotFrame; tools/guest/re4_weapons_outbreak.py)

**RE4's rules** (decomp game/emmine.cpp, wep14/objMine.cpp; reference only):
- the dart flies at 1500 a frame and sticks to the room or to the enemy part it hits;
- stuck, it beeps at an interval that shrinks from 17 frames to 5 and goes off 150 frames later; in flight it goes off after
  210 frames;
- it also goes off at once when the enemy it rides on dies, or when another weapon's hit (not the knife, fire or flash) sets
  it off: the blast of one mine sets off the others in its reach here;
- the blast is the grenade's damage type 0x13 (PlWepHitCheck2), 2500 to a Ganado (Dmg_tbl_em10[0x2D]), radius 2000 / 4000 /
  6000 by firepower level;
- RE4's mine has no "enemy comes near" trigger, so none here.

**Outbreak's side** (traced in the bar):
- 0x5521B0 (the fire code) makes a shot from the pool 0x551E30: +4 its kind (0xF the launchers' rounds), +5 its weapon
  number, +8 its state (0 new, 1 flying, 2 hit, 3 over), +0xC frames left in flight, +0x12 its life, +0x28 its owner, +0x38
  its place, +0x44 the place before, +0xF0 its speed, +0x116 set on a hit (+0x117 2 an enemy, 0xFF the room);
- 0x552940 runs each shot's routine by its kind; the launchers' rounds' is 0x553FD0, which on a hit makes the round's
  explosion through 0x5A9960 (the shot, the explosion's attack number) and its effect 0x680260;
- an explosion's attack (record type 6, attack shape 0x14 of the table at 0x6EBFA0: a sphere of radius 200) is swept over
  the enemies by 0x5AA9B0 / 0x54AB30 and hurts each through 0x578300 and 0x60F0C0 as a shot does;
- Outbreak's rounds find the walls and the enemies but not the floor.

**What was built.** The Mine Thrower is item kind 0x15 (a firearm, the category's last named-free kind), weapon number 0x2F, a
copy of the grenade launcher's class and data. Its shot is a launcher round that `GuestWeapons::ShotFrame` (an override of
0x552940) runs as RE4's mine:
- made: RE4's speed (150 here) and 210 frames of flight;
- flying: the round's own routine flies it; a hit sticks it; going below the floor its owner stands on sticks it to the floor;
- stuck: it keeps its shot (no life left to run out), rides the enemy it hit (the one nearest, kept against the enemy's
  facing), beeps with RE4's sound (pl00.snd block 1, 5; the RE4 pack's), goes off after 150 frames or when its enemy dies;
- going off: the blast attack 0x6C (a copy of the explosive round's 0x64, the grenade blast, with RE4's 2500) made by the
  shot, the rocket's explosion effect, the rounds' hit sound, and the other stuck mines in reach set off;
- drawn: an object as a floor item's (0x560E80) of the Mine-Darts kind, RE4's dart model, turned along its flight, its
  update made an empty routine; given back when the mine goes off.

The blast's reach is Outbreak's grenade blast's, 200 (RE4's 2000 at the first firepower level, where RE4's weapons are here).
A hit by the blast reads as RE4's 0x2D through `GuestWeapons::Re4WeaponOf` (the dart's own hit as 0xE); the head rule is not
applied to the blast. No `weapon47.snd` exists (the banks stop at 46), so it has none of Outbreak's weapon sounds.

**Mine-Darts** (RE4's item 0x46) are rounds kind 0x108 (the rounds category made 15), RE4's dart model, five a box, RE4's name
and description. They load the Mine Thrower as a handgun's rounds load it (combination (0x108, 0x15, 1)): R reloads, the
status screen's Combine loads. An item record's +0x28 is set when the item is carried: the reload and the combinations check
it (a test that puts items in the pack by hand must set it).

`with_class` now gives a new class its own combinations (a class's +4 is the halfword index of its first in 0x7177A0, +6 how
many; the loader copies the file's there, room for 0x1C0 halfwords, the bar using 234).

Seen in the bar (evidence: mine_wall, mine_floor, mine_zombie, mine_dart_stuck, mine_darts_floor, mine_thrower_loaded):
- **into the wall:** stuck, gone off 150 frames later, the zombies put at it hit for 2500 each, read as RE4's 0x2D;
- **onto the floor:** stuck at the floor's height, gone off 150 frames later, three zombies hit for 2500;
- **into a zombie:** stuck on it, carried with it as it walked, gone off 150 frames later, two zombies hit for 2500;
- the dart drawn stuck; Mine-Darts on the floor; the status screen's names, ammunition and descriptions; reload by R and by
  Combine.

Two limits of Outbreak's lifted after (2026-10-27):
- **Several mines out at once.** A stuck mine first kept its shot alive, and the launcher made no new shot while its last was
  alive (an attack let through 76 frames after a mine stuck made none). A mine is now ours alone once it sticks: a copy of
  its shot kept, the shot given back (its routine's state 3), our mines stepped each frame from the characters' update; when
  it goes off a fresh shot from the pool (0x551E30, a0 1: cleared, linked) is made of the copy at its place to make the
  blast.
- **RE4's fire rate.** A launcher fires once and then lowers and reloads, about 260 frames before the next shot (Outbreak's own
  gas launcher the same: one shot in 300 frames of trying), where RE4's Mine Thrower fires every 40. Its class is held and
  fired as the shotgun's (+0xC, +0xD, +0x10 the shotgun class's 1, 1, 2 where the launchers' are 1, 9, 3), its weapon data
  still the launcher's (the parameters' flag 0x100000 makes its shot a launcher round): it fires every 46 frames or so.

Then seen in the bar:
- a mine on a zombie went off 34 frames after it stuck, half a second after the zombie's hit points were set to 0;
- two mines stuck 139 frames apart went off on the same frame, when the first's fuse ran out (the chain).

While a scene plays the characters' update stops and so do the mines (RE4 removes its mines when an event starts).

### RE4's ammunition (tools/guest/re4_weapons_outbreak.py AMMO; src/guest_weapons.cpp, 2026-10-27)

Each RE4 ammunition is an item kind of its own after the Mine-Darts, made like Handgun Rounds (0xFA, which every File 1
scenario has): its model RE4's pick-up model (the disc's loose itmNN.bin / itmNN.tpl, NN the RE4 item number), its icon a
render of that model, its name and description RE4's, a box holding RE4's defNum (decomp game/item.cpp, itemInfo):

| RE4 item | Kind | A box | Loads |
| --- | --- | --- | --- |
| Handgun Ammo (0x04) | 0x109 | 10 | Red9, Blacktail, Matilda, Punisher |
| Shotgun Shells (0x18) | 0x10A | 10 | Shotgun, Striker, Riot Gun |
| Rifle Ammo (0x07) | 0x10B | 5 | Rifle, Rifle (semi-auto) |
| TMP Ammo (0x20) | 0x10C | 50 | TMP |
| Magnum Ammo (0x00) | 0x10D | 5 | Broken Butterfly, Killer7 |
| Handcannon Ammo (0x1A) | 0x10E | 10 | Handcannon |
| Chicago Typewriter Ammo (0x6A) | 0x10F | 50 | Chicago Typewriter |

A gun's class gets (box, gun, 1) after its own combinations, so Outbreak's rounds go on loading it; the box's class gets
(gun, gun, 2) for each gun it loads and (box, box, 3). The names and descriptions are in itmsg.dat's second table (the
first's 128 entries are full). A description is fitted to the status screen's panel: Outbreak's own are at most 2 lines of
at most 36 characters (the English patch's longest line, "Rounds for the special hunting rifle"), and a longer line ran past
the panel's edge (Rifle Ammo's and Magnum Ammo's, seen), so each line is wrapped at a word, or the words flowed anew when its
own lines don't fit (the Punisher's is now whole), or cut with "..." as before.

Two limits of Outbreak's lifted:
- **A gun reloads from one kind of rounds only.** R finds the pack slot to reload from with 0x556070 (a0 the character, a1
  the weapon's item, a2 the action, 1 rounds or 0xC a magazine; 0xFF none), which asks 0x583C90 for the first combination
  of that action in the weapon's class and looks in the pack (0x555F80) for that one kind. The Blacktail's combinations
  are (0xC8, 0xC), (0xFA, 1), (0x109, 1): with only Handgun Ammo carried R found nothing and the reload (0x5C4270) never
  began; the carried flag (+0x28) was set on both. ReloadSlot (an override of 0x556070) tries each later combination of
  action 1 in turn when the game's finds none. The rifles' first action-1 combination is the box's (their magazines are
  action 0xC), so they reloaded without it.
- **A model file longer than 0x180000 bytes.** OBJS01 with the seven boxes is 1,729,628 bytes and the bar crashed loading
  it (SIGBUS in the model walk 0x1A2800 under 0x1D2720); Decisions' OBJS41 the same. The load room is 0x5C0000 bytes from
  the u32 at 0x3065D8 (0x1AE950's, set up at 0x1B9518); a model file is read 0x240000 into it (the u32 at 0x3065DC) by
  0x1A96E0 (a0 the name, a1 where; v0 the bytes read). 0x1A9DA0 then unpacks each of the file's TEX pictures to that buffer
  + 0x180000 (an immediate: 0x1AE810, a0 the packed picture, a1 where) and takes it from there (0x1D0250, a0 the picture),
  and only then reads the models (0x1D2720, a2 the AMO chunk, a3 the AHI) in the file: a longer file's models were unpacked
  over. FileRead notes the end of the file read into the buffer, and TextureUnpack and TextureTake move that one place
  past the file's end (64-byte aligned), still inside the room (3.5 MB from the buffer; a picture unpacked past
  the room's end is logged).

Seen (evidence: ammo_floor_bar, ammo_pickup_messages, ammo_status_bar, ammo_status_wrapped, ammo_status_tmp_ct):
- all seven boxes on the bar's floor at once, each RE4's model; the game boots and plays with them;
- picked up by the action: "Got Shotgun Shells", "Got Handgun Ammo";
- the status screen's name, count and description for each (the CT's "Ammo 50");
- reloads by R, rounds (gun, box) before and after: Blacktail (0, 10) to (10, 0) from Handgun Ammo and (0, 15) to (15, 0)
  from Handgun Rounds; Shotgun (0, 10) to (6, 4), Striker (0, 4) to (4, 0), Riot Gun (0, 10) to (7, 3) from Shotgun Shells;
  Broken Butterfly (0, 5) to (5, 0) from Magnum Ammo; Handcannon (0, 10) to (3, 7) from Handcannon Ammo; in Decisions,
  Decisions the Rifle (0, 5) to (5, 0) and the semi-auto Rifle (0, 5) to (5, 0) from Rifle Ammo; in The Hive the TMP
  (0, 50) to (30, 20) from TMP Ammo, the Chicago Typewriter (0, 50) to (20, 30) from its own ammo, the Matilda (0, 10) to
  (10, 0) from Handgun Ammo. A box of the wrong ammunition doesn't load the Blacktail.
- then: in Hellfire (r002) the Red9 (0, 10) to (8, 2) from Handgun Ammo; in Below Freezing Point (r035) the Punisher
  (0, 10) to (10, 0) from Handgun Ammo and the Killer7 (0, 5) to (5, 0) from Magnum Ammo. (r035 is Below Freezing Point,
  its start a subway tunnel, and r002 Hellfire: the scenario select's Hellfire loads r002's item file. This document
  called r035 Hellfire before; corrected.)

**A magazine fills an RE4 gun only to its magazine.** Outbreak's magazine reload is a swap (0x5833D0, the combination
check 0x5838F0's result 12 in 0x583140: the weapon takes the magazine's rounds, the magazine the weapon's), right for
Outbreak since a magazine holds what its gun does. The semi-auto Rifle is made from a gun whose magazine (0xCF) holds 30,
and took all 30 against its 10. MagazineSwap (an override of 0x5833D0) has an RE4 gun take only what it has room for and
leaves the rest in the magazine; seen in Decisions, Decisions: the semi-auto Rifle (0, 30) to (10, 20), then the Rifle
(0, 20) to (5, 15).

The Studio's Library section is "RE4 weapons & ammo": the scenario's RE4 weapons and the boxes, each drawn from the RE4 disc
(re4_weapons_outbreak.picture), put down full.

### RE4's grenades (src/guest_weapons.cpp; tools/guest/re4_weapons_outbreak.py, 2026-10-28)

RE4's rules (decomp wep/pl_grenade.cpp, game/objSubWep.cpp; RE4's millimetres a tenth of Outbreak's centimetres, both 30
frames a second):
- thrown at (0, 30, 283.5) a frame turned up 15 degrees (setThrowSpeed's level throw) and by the thrower's facing, with a
  random 15 sideways; gravity 20 a frame; a floor or wall hit reflects the speed at half (bounce);
- the Hand Grenade goes off 45 frames after the throw: core effect 0x0D (the scorch 0x1A on a floor), SndCall(1, 0x14), hit
  type 0x13 within 6000 (2500 to a Ganado);
- the Incendiary and the Flash go off on their first floor hit faster than 10, or vanish after 300 frames. The incendiary:
  0x0B (0x26 burning the floor within 200), SndCall(1, 0x22), a fire area of 2500 (1500 high) for 75 frames: em10DmCk burns
  a plain Ganado to death, the others lose 500, at most once in 120 frames. The flash: the screen flash 0x3F and 0x0C,
  SndCall(1, 0x13), hit type 0x17 within 15000: em10DmSetWep23 kills a Ganado whose parasite is out, stuns the others;
- the grenade meets the room only (EatMgr): it flies through enemies.

Built: item kinds 0x21 (Hand Grenade, RE4 item 0x01), 0x22 (Incendiary, 0x02), 0x23 (Flash, 0x0E): the firearm category
made 36 (its 33 kinds were all named). A copy of each scenario's grenade launcher's class held as the shotgun (as the Mine
Thrower), one grenade an item, nothing loading it; RE4's model (pl00.dat 0x66, textures 0x67 / 0x69 / 0x6B), icon, name and
description (RE4 has none for the hand grenade). The three share weapon 0x30 (no File 1 class names it; the parameters a
copy of the explosive round launcher's, its own hit 0): its shot is a launcher's round that `GrenadeShotFrame` takes over:
- made: flying from the muzzle without the round's trail (0x553FD0's state 0 starts its smoke and glow through 0x5AE5E0:
  done by us instead, without it), RE4's throw from the grenade in the thrower's hand; the item given up when it was the last
  (0x5815C0: RE4's hand ends empty);
- flying: the round's routine leaves it standing (speed 0) and we move it; the floor is the room's ground
  (Re4Objects::GroundHeight), else the thrower's; Outbreak's hit flag on a wall bounces it back the way it came at half its
  speed (the round gives no wall normal); on an enemy the flag is cleared and it flies on, the touch doing nothing
  (EnemyDamage);
- going off: RE4's effects (Re4Effects::Spawn of the core sets) and sounds (pl00.snd block 1, the RE4 pack's), and the
  blast: an attack of the grenade's own number made by its shot: 0x6D (a copy of the explosive round's 0x64, 2500), 0x6E
  (500, made again each 15 frames of the fire's 75, an enemy caught once), 0x6F (0).

**The blasts' reach.** An attack's spheres come from its shape (the table at 0x6EBFA0: a type, 2 a sphere, and a pointer to
16-byte spheres), and the sweep 0x5AA9B0 (from the attacks' step 0x5A9DB0) reads only the first: +0 its offset (three
floats), +0xC its radius (a halfword), +0xE the bone it rides (-1 the attack's place). Outbreak's blast (shape 0x14) reaches
200. `Sweep` (an override of 0x5AA9B0) lays RE4's sphere there for the call of an attack numbered 0x6D-0x6F and puts the
game's back: 600 the hand grenade's, 250 the fire's (RE4's is a cylinder 1500 high: a sphere here), 1500 the flash's. No
guest memory is taken; every other attack's sweep is the game's.

A hit by a blast the frame it's made or the next, by its thrower, reads as RE4's 0x13 (hand) or 0x17 (flash) through
`Re4WeaponOf`, so the Ganado's own reactions apply (the flash's stun and parasite kill are em10DmSetWep23, a weapon hit); the
fire as -1, its reaction asked of src/re4_enemies.h (`Re4InFire`, a stub until `Re4Enemies::InFire` is there).

Seen in the bar: the hand grenade's blast 2500 to four zombies (RE4's 19), passed to the Ganado; the incendiary's burst and
burning floor, 500 to three zombies; the flash's light and smoke, four zombies hit by 0x17 with no damage; the item gone after
its throw (evidence: grenade_status, grenade_incendiary_seq, grenade_incendiary_fire, grenade_flash_seq). Not done: RE4's
throw motion (the launcher's aim and fire), the launcher's muzzle flash on the throw frame, RE4's bounce sound (a room bank
the pack doesn't have); the grenade's model in flight not yet seen clearly (the bar's fixed cameras).

### RE4's healing items (src/guest_weapons.cpp Heal; tools/guest/re4_weapons_outbreak.py HEALING, 2026-10-28)

RE4's (decomp item.cpp, cItemMgr::use and combination_info; life of the 1200 a life starts at): the Green Herb (0x06) 600,
Green Herb (X2) (0x12) 1300, Green Herb (X3) (0x13), Mixed Herbs (G+R) (0x14) and the First Aid Spray (0x05) 2400 (all of
it); Mixed Herbs (G+Y) (0x16) 600 and Mixed Herbs (G+R+Y) (0x15) 2400, both raising the maximum by 60 first (20 times at
most); the Red Herb (0x19), Yellow Herb (0x1C) and Mixed Herbs (R+Y) (0xA8) are only mixed. Mixes: G+G, G2+G, G+R, G+Y,
R+Y, GR+Y, GY+R, RY+G.

Built: recovery kinds 0x13F-0x148 after Outbreak's 19 (the category made 29), each a copy of the Outbreak herb nearest it
(its class, object and icon), one an item. RE4's model where it has one, its icon a render of it: the loose pick-up models
itm06, itm19, itm05 (the Green Herb, Red Herb and First Aid Spray, under SS/cmn, as enemies drop them) and the Yellow Herb's,
found only in the room packs: each rNNN.dat (165, uncompressed on the PS2 disc) is a GetDataExt archive whose "ITM" block
(game.cpp hands it to ItemModelDataLoad, item_model.cpp) is a count, then offsets to an id table (8 bytes an id), a model
table and a texture table; 0x1C is in 58 rooms (the first r101.dat), its model the Green Herb's itm06.bin byte for byte
with a yellow texture (the same block's 0x06 matches the loose itm06 exactly). The mixes (0x12-0x16, 0xA8) are in no room's
block (RE4 shows them in its inventory only) and keep the Outbreak herb's model. RE4's names (the mixes' count glyph written "(X2)") and
descriptions in itmsg.dat's second table. The class's +0xA (what using it does): the Outbreak herb's 3 (heals, stops
bleeding) for the ones RE4 lets you use, 0 for the Red, Yellow and R+Y. Mixed with the status screen's Combine (Outbreak's
herbs' action 4).

**How much a use gives.** Outbreak heals by a table of s16 amounts by item kind (0x6D62B8, read by 0x581CE0, the item used
on a character: a0 the item, a1 the character), which ends at its last kind (0x13E). `Heal` (an override of 0x581CE0) lays
RE4's amount for the call where the game reads it and puts the table back: RE4's life over 1200 times the character's
maximum as the scenario began, so a Green Herb gives Kevin (2300) 1150; a yellow herb's mix first raises the maximum by a
twentieth of that (20 times at most). Outbreak's virus gauge is left as Outbreak's.

Seen in the bar: Kevin at 500 of 2300 used a Green Herb: 1650; two Green Herbs combined into Green Herb (X2) (kind 0x142);
a Red and a Yellow Herb into Mixed Herbs (R+Y) (0x146); Mixed Herbs (G+R+Y) used: the maximum 2300 to 2415, life full.

### RE4's item pictures doubled for Outbreak's light (tools/guest/re4_weapons_outbreak.py ITEM_LIGHT, 2026-10-28)

RE4's floor items drew much darker than Outbreak's beside them in the same light (the bar; Outbreak's herb, RE4's Green and
Yellow Herbs, Outbreak's Handgun Rounds box and RE4's Handgun Ammo side by side, the Studio camera). Not the cause, each
tried: the vertex colours (kind 11: every OBJS01 item, Outbreak's own too, holds 0, 0, 0, 255: items are lit at run time),
the normals (unit and outward on both; negated on the RE4 herb, no change), the materials (byte copies of the like kind's)
and the mesh head's count word (Outbreak's is its nodes plus one, ours the nodes; made the same, no change). The cause is
the pictures: the GS modulates a texel by the vertex colour the lighting writes, 0x80 being 1.0 (up to 0xFF), and RE4
paints for light up to twice: its Green Herb's leaf averages (69, 71, 52), Outbreak's herb's (160, 174, 133). Every RE4
item picture (floor and hand: one OBJS object each) is written with its colour channels doubled, saturating at 255 (the
Handgun Ammo's red box: 0.1% of its texels reach 255, its print still read). The enemies' bodies are left as they are. The
herb's pot isn't mistextured: RE4's herb has one colour picture, an atlas (the leaf left, the stem and the dark pot right,
part 0's u 171-252), the other two its leaves' mask and a grey 32 x 32.

### The models' heap: each scenario gets only the RE4 kinds it can show

The game takes a models' heap of 0xE00000 bytes at start-up (0x19EA50, from the top of its 22 MB heap by 0x18D6B0; its
header at 0x292290) and builds the scenario's OBJS item models into it, the characters' models too when a cutscene rebuilds
them. Every RE4 item in every scenario took the bar's free room from 1487 KB (unmodded) to 86 KB (every new kind placed),
and the bar's first cutscene then hung rebuilding the characters' models (0x639650 walking Kevin's node tree; the VIF1
fatal at times, with fewer items). Three more herb objects (27 KB) were the difference between a pass and a hang, and a
models' heap made 384 KB larger passed: the room, not the herbs.

So a scenario's OBJS file gets the objects of only the new kinds it can show (`kinds_needed`): the ones placed in it (the
Studio's item edits and new items; the test build's items beside their like kinds), the RE4 ammunition of the RE4 guns
placed, the healing items RE4's drop sources can drop (RandomItemCk: the spray, Green and Red Herbs) where it has RE4
enemies or crates, and every mix of its healing items. Nothing carries over between scenarios in single play. The classes
and messages stay in every scenario. Measured in the bar: the Blacktail, Handgun Ammo and a Green Herb placed, with the drop
kinds: OBJS01 1.27 MB, 773 KB of the models' heap free, the cutscene passed. Every new kind in one room still overflowed
(86 KB free, the cutscene hung).

The models' heap in extra main memory (2026-10-28): the runtime maps a game's Ps2GameInfo::extraRamMb (File 1: 32) at
0x02000000 and main memory's mirrors (0x22, 0x32, 0x82, 0xA2000000), the game still told a PS2's 32 MB. The recompiled
loads and stores reach it as any mapped address; the DMAC (DmaHost: chains, REF tags, SPR, IPU, the MFIFO ring), the IOP's
transfers (SIF, the memory card's, the pad's, the CD's and file reads, their bounds) and --control's peek, poke and ram
(FILE.extra beside the 32 MB) take its addresses whole through EePhysical and EeFits, which with no extra memory are the old
masks and bounds exactly (every 32-bit address compared, 0 mismatches; two runs of the same build already differ in 3.6 MB
of RAM and their GS records, so whole runs can't be compared). src/guest_weapons.cpp's HeapTop takes start-up's call of
0x18D6B0 (returning to 0x19EAC4) and gives the models' heap ModelsHeapSize (28 MB, twice the game's) at 0x02000000; the
game's 14 MB block is still taken from the 22 MB heap and left unused (that heap laid out as the game lays it; the block's
top, 0x1D80000 up, holds the code tools/bh_transplant.py carries for File 2's enemies). A dump's extra memory is read with
tools/bh_ram.py. In the bar: every RE4 kind built (all weapons, ammunition, healing items, eggs) 14.3 MB used and
14 MB free, the first cutscene passed; the models drawn; a memory card formatted, saved at the results and loaded at the
next start (Single Play Data: 7 minutes, Kevin 100%). The Original game keeps the game's 14 MB heap at 0x10B91C0, and File 2
(no extra memory) boots and plays its opening.



### RE4's item questions for the creatures (src/guest_weapons.h, 2026-10-28)

What RE4's RandomItemCk (em_sub.cpp) asks of the player's items, answered by RE4's item ids for the player (slot 0: his
pack's four items, +0xC84, and the one in his hand, +0xC7C, counted once when it is also in a pack slot; 0 in the original
game and in network play): Re4ItemNum (cItemMgr::num: an ammunition box's or a grenade's rounds, else 1 an item),
Re4BulletNumTotal (GetBulletPoint's bulletNumTotal: the ammunition's rounds plus those loaded in each RE4 gun carried whose
bullet_id it is; Outbreak's own rounds, which load RE4's guns too, aren't counted) and Re4PlayerLife (pl_life: hit points
times 1200 over the maximum the player began with, Heal's). Each RE4 kind knows its RE4 id: the weapons' rules (item and
ammo), the grenades, the healing items and the ammunition boxes in the layout. Seen in the bar: Blacktail (7 loaded),
Handgun Ammo (25), Green Herb and Hand Grenade (2) carried gave num(4) 25, total(4) 32, num(0x27) 1, num(6) 1, num(1) 2,
total(0x18) 0, life 1200; the Blacktail equipped (in hand and still in pack slot 0) num(0x27) 1, and 1150 of 2300 hit
points life 600.

### RE4's drops: DropItem (src/guest_weapons.h, 2026-10-28)

GuestWeapons::DropItem(re4Item, count, x, y, z) lays an RE4 item on the floor of the room shown, by RE4's item id: the
First Aid Spray (5), Green Herb (6), Red Herb (0x19) and every RE4 ammunition (count its rounds). It makes a free item
record (one not in use, never number 0: the packs' empty slot) the item as a scenario lays its items: in use, the room
shown (s16 0x3065AC), its own number, laid (+3 1), kind, place (+8, and +0x30 as laid), flags 1 (lying, to be picked up),
rounds (+0x24), class (the scenario's class whose +0x12 is the kind); its object is made at the characters' next update by
the game's own 0x561270, the routine the room's setup (0x561570) runs for each item lying in the room shown (the object, its
place, turn and flags, and the pick-up's +0x20); leaving and coming back, the room's setup should make it again as any item
(it walks all 256 records; not yet seen). The pick-up (0x581230) takes it as a scenario's. False, with a log line: RE4's money (0x78, "RE4 money dropped: no kind yet"),
an item with no RE4 kind (the eggs 8, 9, 0xA: their models are in the room packs' ITM blocks, no kind is made of them yet),
a kind the scenario's patch didn't make (made() builds the drop kinds only for a scenario with RE4 enemies), more than one
of an item that isn't rounds, no free record; and in the original game and network play. Seen in the bar: the money, an
egg and two Green Herbs at once refused with their lines; Shotgun Shells (10), a Green Herb, Handgun Ammo (15), a Red Herb
and a First Aid Spray laid by Kevin, drawn with their RE4 models, and the Handgun Ammo and Red Herb picked up into his pack
(15 rounds, the RE4 names and icons).

Eggs and grenades (2026-10-28): RE4's eggs (item.cpp's use: Chicken Egg 0x08 400 of life, Brown 0x09 800, Gold 0x0A
2400; em24, the snake, drops one at its death) are recovery kinds 0x149-0x14B made like the Green Herb (used, heals), their
models from the room packs' ITM blocks (LoosePacks; the empty big-endian blocks of r313, r314 and r322-r324 skipped), their
names and descriptions RE4's; and DropItem lays RE4's grenades (1, 2, 0xE: kinds 0x21-0x23, one an item) that RandomItemCk
can roll. The drop kinds (DROP_KINDS: the spray, Green and Red Herbs, the grenades and the eggs) are made only in a scenario
with RE4 drop sources: the bar's models' heap 458 KB free with them, its first cutscene passed. Seen in the bar: the three
eggs and three grenades dropped and drawn; a Gold Egg taken from 1150 of 2300 to full, a Brown from 500 to 2033 (800 x
2300 / 1200 = 1533) and a White from 500 to 1266 (767), each used up.

## File 2 (started 2026-10-27)

File 2's game code is BIN/2.DAT, loaded at 0x543000 (File 1's GAME.BIN at 0x540000), and its scenarios keep File 1's
files (r0NN.afs with OBJSnn.NBD, item0NN.dat and its tbl files). Its functions were found by matching File 1's code with
the address-dependent fields masked (jump targets, immediates), each read side by side after:

| File 1 | File 2 | what |
|---|---|---|
| 0x6383E0 | 0x63EAF0 | the characters' update (records from 0x47BD30, 0x1100 bytes each; File 1's 0x476DD0, 0x10E0) |
| 0x637C60 | 0x63D780 | a character's control step (its first fields +0xBB8/+0xBBC where File 1's are +0xBA0/+0xBA4) |
| 0x583450 | 0x588340 | rounds loaded into a weapon (all 40 instructions alike) |
| 0x60F0C0 | 0x615A40 | an enemy's damage taken off (config/file2.toml's cheat already there) |
| 0x3065C2 | 0x3137D2 | the play mode (config/file2.toml's comment) |

Still to find: the frame counter, the item records and classes, the record fields (in hand, weapon number, motion, the
pad's pressed and held words: the record grew by 0x20, so they may have moved), the enemy fields the head rule reads, and
in BIN/2.DAT the weapon tables (attack records, base damage, percentages, parameters), the kinds' categories and the
message ranges; then File 2's own weapons (which RE4 weapon each is made from, its free weapon numbers and kinds), the
Rules table per game (it is keyed by weapon number), and the icon file.

