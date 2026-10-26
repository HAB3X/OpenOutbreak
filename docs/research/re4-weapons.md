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
  0x90 &, 0x91 -, 0x92 /, 0x94 comma, 0x95 full stop, 0x98/0x99 brackets.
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
