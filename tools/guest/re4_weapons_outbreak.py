#!/usr/bin/env python3
"""Resident Evil 4's weapons in Outbreak File 1, through the game's own weapon data: the patch that makes an Outbreak weapon
item one of RE4's (the model in the hand and on the floor, the magazine, the damage).

    re4_weapons_outbreak.py RE4_ISO OUT.patch [BASE.patch ...]

Pass the patches the game gets before this one (the English patch first): they come out inside OUT.patch, which replaces
them (tools/bh_studio_build.compose: the scenario's pack grows, so its archive is laid again at the end of the disc).

What a File 1 weapon is (docs/research/re4-weapons.md, "Outbreak's weapons", has the evidence):
- its item class, a row of the scenario's item0NN.dat (the game reads them into 0x716980): +8 the magazine, +0xE and +0xF
  weapon numbers (0x584790 and 0x584800 read them; +0xE's picks the wmd and snd files loaded with the weapon in hand, and
  a partner holding Mark's handgun has +0xF's in +0xCA8, the number its shots use), +0x12 the item kind;
- its model, the object of the scenario's OBJS0N.NBD whose root bone's id is the item kind: the same object on the floor
  and in the hand;
- by its weapon number, in GAME.BIN (loaded at 0x540000): the attack record (0x6E7C90, 0x20 bytes), the base damage
  (0x700090, s16), each enemy kind's percentages at three distances (tables named at 0x707390), and the weapon's parameters
  (0x6E5940, 0x44 bytes; the fire code reads them); and the files wpNN.wmd (the weapon's parts' motion) and weaponNN.snd.

The weapon number each takes (WEAPONS) is one no item class of File 1 uses, with its own wmd and snd files, so the RE4 weapon
changes nothing else. Its record, parameters and percentages are copied from the Outbreak weapon it replaces (so it fires,
is held and hurts each enemy kind as that one does), and RE4's numbers are put in where Outbreak has a place for them.
"""
import math
import re
import struct
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "ps2-native-runtime" / "tools"))
import bh_archive as archive  # noqa: E402
import bh_items  # noqa: E402
import bh_model  # noqa: E402
import bh_patchfile as patchfile  # noqa: E402
import bh_pit as pit  # noqa: E402
import bh_sld  # noqa: E402
import bh_studio_build  # noqa: E402
import outbreak_character  # noqa: E402
import re4_enemies  # noqa: E402
import re4_weapons_icons as icons  # noqa: E402
import re4_weapons_kinds as kinds  # noqa: E402
import tm2  # noqa: E402

# The game program's tables (kinds.Game: each disc's places): an attack record (+0x12 the attack's type, 3 a gun; +0x13 its
# number), the base damage (s16 by weapon number: 0x578300's damage before an enemy kind's percentage), an enemy kind's
# percentages ([128][3] of s16 percent, s16 flag: the three distances, under 200, under 600, beyond: 0x578300) and the
# weapon parameters (+6 the weapon's own number)
ATTACK_SIZE, PARAMETER_SIZE = 0x20, 0x44
CLASSES_AT, CLASS_SIZE = 0x38, 0x18           # item0NN.dat: the class rows (File 1's bar: the game's 0x716980 from here)
CLASS_COUNT = 0x1C                            # item0NN.dat: the class rows' count (the bar 0x49, Below Freezing Point 0x3E)

SCALE = 0.1                                   # RE4 millimetres to Outbreak centimetres (Leon ~1800 units tall, Kevin ~173)

# The RE4 weapons and the Outbreak weapon each replaces: its item class and kind (the class's +0x12, its model's object id),
# the weapon number it had (its record, parameters, percentages and sounds are copied from it) and its item messages' record.
# Each takes a weapon `number` no item class of File 1's five scenarios names (+0xE or +0xF; free: 0, 3, 6, 0xA, 0xD, 0x10,
# 0x12, 0x17, 0x19, 0x26, 0x28, 0x2D and on 0x2F, 0x30, 0x31, 0x39-0x3B, those up to 0x2E with a weaponNN.snd to copy over);
# src/guest_weapons.cpp's table has the same numbers. It is made in every scenario whose classes have its kind (the
# HANDGUN: 1, 2, 28 and 41)
WEAPONS = [
    # the Red9 (RE4 item 0x25) in place of the HANDGUN: kind 0 (class 0x24), weapon 1, messages 8 and 0x88
    {"re4_item": "0x25", "kind": 0, "like_number": 1, "message": 8, "number": 8},
    # the Shotgun (0x2C) in place of the Shotgun (kind 11, class 0x26: OBJS01's object 11 is a pump shotgun; weapon 0xC,
    # messages 0x12 and 0x92, "Shotgun")
    {"re4_item": "0x2c", "kind": 11, "like_number": 0xC, "message": 0x12, "number": 0x13},
    # the Broken Butterfly (0x29) in place of the Magnum Revolver (kind 4, class 0x25: object 4 is a revolver; weapon 5,
    # messages 0xC and 0x8C, "Magnum Revolver")
    {"re4_item": "0x29", "kind": 4, "like_number": 5, "message": 0xC, "number": 0xE},
    # the Matilda (0x03) in place of the Burst Handgun (kind 8, class 0x25 of The Hive, r028: OBJS28's object 8; weapon 9,
    # messages 0x10 and 0x90, "Burst Handgun", "Fires bursts of up to 3 rounds")
    {"re4_item": "0x03", "kind": 8, "like_number": 9, "message": 0x10, "number": 0x11},
    # the TMP (0x30) in place of the submachine gun (kind 10, class 0x26 of The Hive: OBJS28's object 10; weapon 0xB,
    # messages 0x11 and 0x91, "A special forces' auto rifle / Uses 9mm Parabellum rounds")
    {"re4_item": "0x30", "kind": 10, "like_number": 0xB, "message": 0x11, "number": 0x15},
    # the Punisher (0x21) in place of the Handgun SG (kind 1, class 0x24 of Below Freezing Point, r035: OBJS35's object 1; weapon 2,
    # messages 9 and 0x89, "Handgun SG")
    {"re4_item": "0x21", "kind": 1, "like_number": 2, "message": 9, "number": 0x12},
    # the Killer7 (0x2A) in place of the Magnum Handgun (kind 3, class 0x25 of Below Freezing Point: object 3; weapon 4, messages 0xB
    # and 0x8B, "Magnum Handgun", ".50 AE")
    {"re4_item": "0x2a", "kind": 3, "like_number": 4, "message": 0xB, "number": 0x10},
    # the Rocket Launcher (0x35) in place of the rocket launcher (kind 20, class 0x26 of Decisions, Decisions, r041: OBJS41's
    # object 20; weapon 0x14, an explosion's record; messages 0x16 and 0x96, "Rocket Launcher")
    {"re4_item": "0x35", "kind": 20, "like_number": 0x14, "message": 0x16, "number": 0x17},
    # the Rifle (0x2E) in place of the assault rifle (kind 14, class 0x25 of Decisions: object 14; weapon 0xF, messages 0x14
    # and 0x94, "Assault Rifle"); its automatic fire is held back by src/guest_weapons.cpp
    {"re4_item": "0x2e", "kind": 14, "like_number": 0xF, "message": 0x14, "number": 0x19},
    # new kinds (re4_weapons_kinds.py): the kind of its own (one no message names), the kind it's made like (its class,
    # model, message entry and placed items copied), the weapon number it plays like; items of it laid beside each item of
    # the like kind. The Blacktail (0x27) as firearm kind 9, like the HANDGUN (kind 0, weapon 1)
    {"re4_item": "0x27", "new_kind": 9, "like_kind": 0, "like_number": 1, "number": 0xA},
    # the Striker (0x2D) and Riot Gun (0x94) as kinds 0xC and 0xF, like the Shotgun (kind 11, weapon 0xC)
    {"re4_item": "0x2d", "new_kind": 0xC, "like_kind": 11, "like_number": 0xC, "number": 3},
    {"re4_item": "0x94", "new_kind": 0xF, "like_kind": 11, "like_number": 0xC, "number": 6},
    # the semi-auto Rifle (0x2F) as kind 0x10, like the assault rifle (kind 14, weapon 0xF)
    {"re4_item": "0x2f", "new_kind": 0x10, "like_kind": 14, "like_number": 0xF, "number": 0xD},
    # the Handcannon (0x37) as kind 0x11, like the Magnum Revolver (kind 4, weapon 5)
    {"re4_item": "0x37", "new_kind": 0x11, "like_kind": 4, "like_number": 5, "number": 0x26},
    # the Chicago Typewriter (0x34) as kind 0x12, like the submachine gun (kind 10, weapon 0xB)
    {"re4_item": "0x34", "new_kind": 0x12, "like_kind": 10, "like_number": 0xB, "number": 0x28},
    # the Combat Knife (0x38) as melee kind 120 (the melee category made 21 kinds), like the Kitchen Knife (kind 102, its
    # player's weapon 0x1F); RE4 keeps the knife standing up in Leon's hand, Outbreak lays it along -x like a gun: "blade"
    {"re4_item": "0x38", "new_kind": 120, "like_kind": 102, "like_number": 0x1F, "number": 0x2D, "hold": "blade"},
    # the Mine Thrower (0x36) as kind 0x15 (held and fired as the shotgun is: its class's +0xC, +0xD and +0x10 the shotgun
    # class's 1, 1, 2 where the launchers' are 1, 9, 3: a launcher fires once and then lowers and reloads, ~260 frames before
    # the next shot, both Outbreak's own and the mine on it, where RE4's fires every 40; held as the shotgun, the mine fires
    # every ~46 frames and two mines can be out at once), like each scenario's grenade launcher (Decisions, Decisions' explosive rounds'
    # kind 0x17, weapon 0x16; the bar's gas rounds' 0x1B, weapon 0x1A; Hellfire's... the second's acid 0x19, weapon 0x18): its
    # shot one of the launchers' rounds (0x5521B0, kind 0xF), flown and stuck by src/guest_weapons.cpp as RE4's mine; its blast
    # 0x6C a copy of the explosive round's (0x64: Outbreak's grenade blast, the attack shape 0x14, reach 200, RE4's 2000 at the
    # first firepower level) with RE4's 2500 (Dmg_tbl_em10[0x2D], em_dm_val.cpp:12; the Ganado's base, the game's per-enemy
    # percentages kept, as for every weapon here). It loads Mine-Darts (0x108, below) as a handgun its rounds, (0x108, 0x15,
    # 1): R reloads it and the status screen's Combine loads it (0x583140 / 0x582400's action 1, 0x583450: src/guest_weapons.cpp
    # loads a whole magazine, as RE4 does). Seen in the bar: 1 -> 5 by R, 0 -> 5 by Combine (the launchers' 0x16 swaps their
    # kinds of rounds, which the dart has no others of)
    {"re4_item": "0x36", "new_kind": 0x15, "likes": [(0x17, 0x16), (0x19, 0x18), (0x1B, 0x1A)], "like_kind": 0x17,
     "like_number": 0x16, "number": 0x2F, "blast": (0x6C, 0x64, 2500), "combos": [(0x108, 0x15, 1)], "own_sounds": True,
     "fields": {0xC: 1, 0xD: 1, 0x10: 2}},
    # RE4's grenades (pl_grenade.cpp, objSubWep.cpp) as firearm kinds 0x21-0x23 (the firearm category made 36: its 33 kinds,
    # 0-32, are all named), held and fired as the Mine Thrower is (a copy of each scenario's grenade launcher's class, held
    # as the shotgun), one grenade an item (RE4's capacity 1, nothing loads it). They share weapon 0x30 (no File 1 class
    # names it; a copy of the explosive round launcher's 0x16, its own hit 0: RE4's grenade hurts by its blast only): its
    # shot one of the launchers' rounds, thrown, bounced and set off by src/guest_weapons.cpp as RE4's grenade of the kind
    # in its thrower's hand. Their blasts are attacks of their own, copies of the explosive round's (0x64): the hand
    # grenade's 0x6D with RE4's 2500 (Dmg_tbl_em10 for its damage type 0x13), the incendiary's 0x6E with 500 (LifeDownSet in
    # em10DmCk's fire branch, a Ganado that doesn't burn to death), the flash's 0x6F with none (RE4's flash stuns, em10's
    # damage check for the hit type 0x17). Their reach is RE4's, given by src/guest_weapons.cpp's sweep (Sweep). Their
    # model RE4's grenade (pl00.dat 0x66, its texture 0x67 / 0x69 / 0x6B: objSubWep.cpp's init, the PS2's 4 lower);
    # their names RE4's and the incendiary's and flash's descriptions (RE4 has none for the hand grenade: its entry in
    # ss_item.dat is empty)
    {"re4_item": "0x01", "new_kind": 0x21, "likes": [(0x17, 0x16), (0x19, 0x18), (0x1B, 0x1A)], "like_kind": 0x17,
     "like_number": 0x16, "number": 0x30, "hit_damage": 0, "blast": (0x6d, 0x64, 2500), "combos": [], "table": 2,
     "own_sounds": True, "fields": {0xC: 1, 0xD: 1, 0x10: 2}},
    {"re4_item": "0x02", "new_kind": 0x22, "likes": [(0x17, 0x16), (0x19, 0x18), (0x1B, 0x1A)], "like_kind": 0x17,
     "like_number": 0x16, "number": 0x30, "hit_damage": 0, "blast": (0x6e, 0x64, 500), "combos": [], "table": 2,
     "own_sounds": True, "fields": {0xC: 1, 0xD: 1, 0x10: 2}},
    {"re4_item": "0x0e", "new_kind": 0x23, "likes": [(0x17, 0x16), (0x19, 0x18), (0x1B, 0x1A)], "like_kind": 0x17,
     "like_number": 0x16, "number": 0x30, "hit_damage": 0, "blast": (0x6f, 0x64, 0), "combos": [], "table": 2,
     "own_sounds": True, "fields": {0xC: 1, 0xD: 1, 0x10: 2}},
    # Mine-Darts (RE4's item 0x46: its ammunition) as rounds kind 0x108 (the rounds category's 14, 250-263, made 15), like each
    # scenario's launcher rounds (0x101 explosive, 0x103 acid, 0x105 gas); its model RE4's dart (Leon's pack pl00.dat, the
    # decomp's 0x72/0x73: objMine.cpp's setBullet, the PS2's 4 lower), one a pick-up (RE4's defNum, game/item.cpp). Its combinations as
    # Handgun Rounds' (0xFA: (0, 0, 2), (0xFA, 0xFA, 3)): (the Mine Thrower, the Mine Thrower, 2) and (0x108, 0x108, 3)
    {"re4_ammo": "0x46", "ammo": True, "new_kind": 0x108, "likes": [(0x101, None), (0x103, None), (0x105, None)],
     "like_kind": 0x101, "quantity": 1, "model": {"pack": "pl00.dat", "bin": 0x6E, "tpl": 0x6F},
     "combos": [(0x15, 0x15, 2), (0x108, 0x108, 3)]},
]

# RE4's own ammunition (the weapon rows' ammunition item of RE4's 0x3A99C0: tools/guest/re4_weapons.json's "ammo"), each a
# rounds kind of its own after the Mine-Darts (the rounds category made 22), made like Handgun Rounds (0xFA: every File 1
# scenario has its class and its object) with RE4's model (its pick-up model: the disc's loose itmNN.bin / itmNN.tpl, NN the
# item's number), name, description and the count a box gives (defNum of itemInfo, decomp game/item.cpp: get(id, 0)). The
# guns it loads are the RE4 weapons whose ammunition it is; Outbreak's own rounds go on loading them as before. Their message
# entries are in itmsg.dat's second table (src/guest_weapons.cpp: the first's 128 entries are full)
AMMO = [
    {"re4_ammo": "0x04", "new_kind": 0x109, "quantity": 10},   # Handgun Ammo: Red9, Blacktail, Matilda, Punisher
    {"re4_ammo": "0x18", "new_kind": 0x10A, "quantity": 10},   # Shotgun Shells: Shotgun, Striker, Riot Gun
    {"re4_ammo": "0x07", "new_kind": 0x10B, "quantity": 5},    # Rifle Ammo: Rifle, semi-auto Rifle
    {"re4_ammo": "0x20", "new_kind": 0x10C, "quantity": 50},   # TMP Ammo: TMP
    {"re4_ammo": "0x00", "new_kind": 0x10D, "quantity": 5},    # Magnum Ammo: Broken Butterfly, Killer7
    {"re4_ammo": "0x1a", "new_kind": 0x10E, "quantity": 10},   # Handcannon Ammo: Handcannon
    {"re4_ammo": "0x6a", "new_kind": 0x10F, "quantity": 50},   # Chicago Typewriter Ammo: Chicago Typewriter
]
for _ammo in AMMO:
    _ammo.update({"ammo": True, "likes": [(0xFA, None)], "like_kind": 0xFA, "hold": "box", "table": 2,
                  "model": {"pack": f"itm{int(_ammo['re4_ammo'], 16):02x}.dat", "bin": 0, "tpl": 1}})


# RE4's healing items (item.cpp: cItemMgr::use, combination_info): each a recovery kind of its own after Outbreak's 19
# (0x12C-0x13E; the category made 29), made like the Outbreak herb nearest it (its class, object and icon), one an item.
# RE4's model (its itmNN pick-up model, LoosePacks) where RE4 has one: the Green Herb, Red Herb and First Aid Spray (loose
# on the disc, as enemies drop them) and the Yellow Herb (only in the room packs' ITM blocks: the Green Herb's model with a
# yellow texture); the mixes have none in any room pack (RE4 shows them in its inventory only), so they keep their Outbreak
# like kind's.
# The names are RE4's (ss_item.dat, as shown_name writes them; made() reads them from the disc, placeable() has them here).
# What each does when used is RE4's (src/guest_weapons.cpp, Heal): the Red, Yellow and R+Y can't be used alone (class +0xA
# 0: no recovery); the green ones and the spray keep the Outbreak herb's +0xA (3: heals, stops bleeding). Mixed with the
# status screen's Combine as RE4 mixes them (action 4, Outbreak's herbs' mixing): G+G, G2+G, G+R, G+Y, R+Y, GR+Y, GY+R, RY+G
HEALING = [
    {"re4_ammo": "0x06", "name": "Green Herb", "new_kind": 0x13F, "like_kind": 0x12C, "flags": 3, "model": "itm06.dat"},   # Green Herb
    {"re4_ammo": "0x19", "name": "Red Herb", "new_kind": 0x140, "like_kind": 0x12E, "flags": 0, "model": "itm19.dat"},   # Red Herb
    {"re4_ammo": "0x1c", "name": "Yellow Herb", "new_kind": 0x141, "like_kind": 0x12D, "flags": 0, "model": "itm1c.dat"},   # Yellow Herb
    {"re4_ammo": "0x12", "name": "Green Herb (X2)", "new_kind": 0x142, "like_kind": 0x12F, "flags": 3, "model": None},          # Green Herb (X2)
    {"re4_ammo": "0x13", "name": "Green Herb (X3)", "new_kind": 0x143, "like_kind": 0x130, "flags": 3, "model": None},          # Green Herb (X3)
    {"re4_ammo": "0x14", "name": "Mixed Herbs (G+R)", "new_kind": 0x144, "like_kind": 0x131, "flags": 3, "model": None},          # Mixed Herbs (G+R)
    {"re4_ammo": "0x16", "name": "Mixed Herbs (G+Y)", "new_kind": 0x145, "like_kind": 0x132, "flags": 3, "model": None},          # Mixed Herbs (G+Y)
    {"re4_ammo": "0xa8", "name": "Mixed Herbs (R+Y)", "new_kind": 0x146, "like_kind": 0x139, "flags": 0, "model": None},          # Mixed Herbs (R+Y)
    {"re4_ammo": "0x15", "name": "Mixed Herbs (G+R+Y)", "new_kind": 0x147, "like_kind": 0x134, "flags": 3, "model": None},          # Mixed Herbs (G+R+Y)
    {"re4_ammo": "0x05", "name": "First Aid Spray", "new_kind": 0x148, "like_kind": 0x135, "flags": None, "model": "itm05.dat"},  # First Aid Spray
    # RE4's eggs (item.cpp's use: 400, 800 and 2400 of life), which RE4's snake (em24) drops: made like the Green Herb (used,
    # heals); their models only in the room packs' ITM blocks
    {"re4_ammo": "0x08", "name": "Chicken Egg", "new_kind": 0x149, "like_kind": 0x12C, "flags": 3, "model": "itm08.dat"},
    {"re4_ammo": "0x09", "name": "Brown Chicken Egg", "new_kind": 0x14A, "like_kind": 0x12C, "flags": 3, "model": "itm09.dat"},
    {"re4_ammo": "0x0a", "name": "Gold Chicken Egg", "new_kind": 0x14B, "like_kind": 0x12C, "flags": 3, "model": "itm0a.dat"},
]
_MIXES = [(0x13F, 0x13F, 0x142), (0x142, 0x13F, 0x143), (0x13F, 0x140, 0x144), (0x13F, 0x141, 0x145),
          (0x140, 0x141, 0x146), (0x144, 0x141, 0x147), (0x145, 0x140, 0x147), (0x146, 0x13F, 0x147)]
for _heal in HEALING:
    k = _heal["new_kind"]
    mixes = [(b, r, 4) for a, b, r in _MIXES if a == k] + [(a, r, 4) for a, b, r in _MIXES if b == k and a != b]
    _heal.update({"ammo": True, "recovery": True, "likes": [(_heal["like_kind"], None)], "quantity": 1, "table": 2,
                  "combos": mixes, "fields": {0xA: _heal["flags"]} if _heal["flags"] is not None else None, "hold": "box",
                  "model": {"pack": _heal["model"], "bin": 0, "tpl": 1} if _heal["model"] else None})

class LoosePacks:
    """re4_enemies.Packs with RE4's item pick-up models too: "itmNN.dat" read as [bin, tpl] of item id NN, the disc's loose
    itmNN.bin and itmNN.tpl (the enemies' drops, SS/cmn) or, for an item only placed in rooms, the first room pack (rNNN.dat)
    whose ITM block holds it (game.cpp's room init hands the block to ItemModelDataLoad, item_model.cpp)"""

    def __init__(self, packs):
        self.packs, self.members, self.loose = packs, packs.members, {}

    def entries(self, name):
        if not (name.startswith("itm") and name.endswith(".dat")):
            return self.packs.entries(name)
        if name not in self.loose:
            files = dict((n, node) for n, node in self.members if node.size)
            if all(name[:-4] + ext in files for ext in (".bin", ".tpl")):
                self.loose[name] = [files[name[:-4] + ext].read() for ext in (".bin", ".tpl")]
            else:
                self.loose[name] = self._room_model(int(name[3:-4], 16))
        return self.loose[name]

    def _room_model(self, item):
        """[bin, tpl] of `item` from the first room pack's ITM block that holds it: the block is three offsets (item ids,
        models, textures) after a count; the ids are 8 bytes each, the model and texture tables a count then offsets from
        the table, each file running to the next one or the block's end"""
        for name in sorted(n for n, node in self.members if node.size and re.fullmatch(r"r[0-9a-f]{3}\.dat", n)):
            data = next(node for n, node in self.members if n == name and node.size).read()
            count = struct.unpack_from("<I", data, 0)[0]
            starts = list(struct.unpack_from(f"<{count}I", data, 0x10)) + [len(data)]
            tags = [data[0x10 + 4 * count + 4 * i:0x10 + 4 * count + 4 * i + 3] for i in range(count)]
            if b"ITM" not in tags:
                continue
            i = tags.index(b"ITM")
            block = data[starts[i]:starts[i + 1]]
            ids_at, bins_at, tpls_at = struct.unpack_from("<3I", block, 4)
            if ids_at + 4 > len(block):
                continue     # (r313, r314 and r322-r324: an empty block written big-endian, the GameCube's 3 and 0x20)
            items = struct.unpack_from("<I", block, ids_at)[0]
            ids = [struct.unpack_from("<H", block, ids_at + 4 + 8 * k)[0] for k in range(items)]
            if item not in ids:
                continue
            k = ids.index(item)
            files = []
            for table, end in ((bins_at, tpls_at), (tpls_at, len(block))):
                offsets = [table + o for o in struct.unpack_from(f"<{items}I", block, table + 4)] + [end]
                files.append(block[offsets[k]:min(o for o in offsets[k + 1:] + [end] if o > offsets[k])])
            return files
        raise ValueError(f"itm{item:02x}: no loose model and no room pack holds it")


def game_bin_ranges(game, arc, number, like, damage, far, attack_only=False):
    """[(disc offset, bytes, 0)]: weapon `number` made a copy of weapon `like` (its record, parameters and every enemy
    kind's percentages, each keeping its own number) with base damage `damage`. An enemy kind's percentage is its nearest
    distance's at every distance (Outbreak's handgun loses 20% beyond 200 and 40% beyond 600: File 1's zombies, kind 1: 100,
    80, 60), as RE4's damage doesn't fall with distance, but for the shotguns': beyond 6 m (36,000,000 squared millimetres,
    GetWepDmVal, decomp em_dm_val.cpp:124) theirs is `far` of the near damage. Outbreak's third distance is beyond 600
    centimetres, the same 6 m (0x578300's bands: under 200, under 600, beyond)"""
    node = arc.open(game.game_bin)
    data = node.read()

    def at(address):
        return address - game.game_bin_address

    out = []
    record = bytearray(data[at(game.attacks + ATTACK_SIZE * like):at(game.attacks + ATTACK_SIZE * (like + 1))])
    if record[0x13] != like or record[0x12] not in (0, 1, 3, 6):
        raise ValueError(f"GAME.BIN's attack record {like} is numbered {record[0x13]}, type {record[0x12]}: not a gun's (3), "
                         f"an explosion's (6, the rocket launcher's) or a melee weapon's (1)")
    record[0x13] = number
    out.append((node.offset + at(game.attacks + ATTACK_SIZE * number), bytes(record), 0))
    out.append((node.offset + at(game.base_damage + 2 * number), struct.pack("<h", damage), 0))
    for kind in range(game.enemy_kinds):
        table = struct.unpack_from("<I", data, at(game.percent_tables + 4 * kind))[0]
        if table == 0:
            continue
        if not game.game_bin_address <= table < game.game_bin_address + len(data):
            raise ValueError(f"enemy kind {kind}'s percentage table {table:#x} isn't in GAME.BIN")
        row = data[at(table + 12 * like):at(table + 12 * (like + 1))]
        # each distance keeps its own second halfword (the flag: the HANDGUN's 0, 0, 0; the magnum's 2, 2, 1)
        near = struct.unpack_from("<h", row, 0)[0]
        percents = (near, near, round(near * (far or 1.0)))
        row = b"".join(struct.pack("<h", percent) + row[4 * band + 2:4 * band + 4] for band, percent in enumerate(percents))
        out.append((node.offset + at(table + 12 * number), row, 0))
    if attack_only:
        return out           # (an explosion's attack: no weapon parameters)
    if not number < game.parameter_count:
        raise ValueError(f"weapon {number}: the parameter table has {game.parameter_count}")
    params = bytearray(data[at(game.parameters + PARAMETER_SIZE * like):at(game.parameters + PARAMETER_SIZE * (like + 1))])
    if params[6] != like:
        raise ValueError(f"weapon {like}'s parameters say {params[6]}")
    params[6] = number
    # +0xC is Outbreak's critical: its percent chance of a hit doing twice the damage (0x636990, called by the hit routines
    # for the damage's multiplier: the HANDGUN 3, Kevin's .45 2; the character's +0xBB0 added). RE4 has no such chance on any
    # hit: its criticals are head hits' (em10SetDmVal), so the RE4 weapon has none of Outbreak's
    struct.pack_into("<f", params, 0xC, 0.0)
    out.append((node.offset + at(game.parameters + PARAMETER_SIZE * number), bytes(params), 0))
    return out


def class_kinds(item_dat):
    """the item kinds item0NN.dat has a class of"""
    _, rows, _, _, at_rows = struct.unpack_from("<5I", item_dat, kinds.SECTION)
    return {struct.unpack_from("<H", item_dat, kinds.SECTION + at_rows + kinds.ROW * r + 0x12)[0] for r in range(rows)}


def class_of(game, item_dat, kind, number, weapon=True):
    """the offset in item0NN.dat of the weapon class of item kind `kind`, which has weapon number `number`; None when the
    scenario has none. The class rows' section starts at 0x18 with [3, the row count, ...] and the rows 0x20 on (the bar's
    file: 0x49 rows, the game's 0x716980 from 0x38 on)"""
    known_row, known_kind = game.known_class
    if struct.unpack_from("<H", item_dat, CLASSES_AT + CLASS_SIZE * known_row + 0x12)[0] != known_kind:
        raise ValueError(f"item0NN.dat: class {known_row:#x} isn't kind {known_kind:#x}: the class rows aren't at {CLASSES_AT:#x}")
    found = None
    for row in range(struct.unpack_from("<I", item_dat, CLASS_COUNT)[0]):
        at = CLASSES_AT + CLASS_SIZE * row
        if (not weapon or struct.unpack_from("<I", item_dat, at)[0] & 1) and \
                struct.unpack_from("<H", item_dat, at + 0x12)[0] == kind:
            if found is not None:
                raise ValueError(f"two weapon classes of kind {kind:#x}")
            found = at
    if found is not None and number is not None and item_dat[found + 0xE] != number:
        raise ValueError(f"the weapon class of kind {kind:#x} has weapon number {item_dat[found + 0xE]:#x}, not {number:#x}")
    return found


def loaded_rounds(arc_game, scenario, kind, rounds):
    """[(disc offset, bytes, 0)]: every placed item of `kind` loaded with `rounds`: its quantity in each variant's table
    that makes it that kind (the variants differ: the bar's item 3 is the HANDGUN in some, an iron pipe in others)"""
    items = bh_items.Items(arc_game, scenario)
    out = []
    for item in items.items:
        for name, (k, _) in item.kinds.items():
            if k == kind:
                row = items.tbls[name].offset + bh_items.TBL_START + items.strides[name] * (item.number - 1)
                out.append((row + 2, bytes([rounds]), 0))
    return out          # none in a scenario whose classes have the weapon but whose tables place none (35's shotgun)


MESSAGE_RECORD, MESSAGE_TEXT = 0x40, 0x3C          # itmsg.dat: a u32, then 60 bytes of text (inverted bytes, then zeros)
DESCRIPTIONS = 0x80                               # an item's description is the record 0x80 after its name
RECORDS_BEFORE = 8                                # message entry i's name is record i + 8 (0x204 = 4 + 0x40 x 8)


LINE_WIDTH, LINES = 36, 2     # the status screen's description: Outbreak's own are at most 2 lines of at most 36 characters
                              # (the English patch's longest, "Rounds for the special hunting rifle"); a longer line runs
                              # past the panel's edge


def _wrapped(text):
    """`text`'s lines, each longer than LINE_WIDTH broken at its last space that fits"""
    out = []
    for line in text.split("\n"):
        while len(line) > LINE_WIDTH and " " in line[:LINE_WIDTH + 1]:
            at = line.rindex(" ", 0, LINE_WIDTH + 1)
            out.append(line[:at])
            line = line[at + 1:]
        out.append(line)
    return out


def fitted(description):
    """RE4's description in Outbreak's 60 byte field and its panel (LINES lines of LINE_WIDTH): whole when it fits, its own
    lines wrapped or else its words flowed anew (the Punisher's); else its whole lines that do when they end a sentence (the
    Shotgun's first); else as many words as fit with "..." (the Striker's and the knife's). None (RE4 has none: the hand
    grenade's) is none"""
    if description is None:
        return ""
    for text in (description, " ".join(description.split())):    # its own lines, else its words flowed anew
        lines = _wrapped(text)
        if len(lines) <= LINES and len("\n".join(lines)) < MESSAGE_TEXT:
            return "\n".join(lines)
    lines = _wrapped(description)
    while len(lines) > 1 and (len(lines) > LINES or len("\n".join(lines)) >= MESSAGE_TEXT):
        lines.pop()
    kept = "\n".join(lines)
    if kept.rstrip().endswith((".", "!", "?")):
        return kept
    # as many of its words as fit with "..." after them
    words, best = description.split(), ""
    for n in range(1, len(words) + 1):
        text = " ".join(words[:n]).rstrip(" ,") + "..."
        lines = _wrapped(text)
        if len(lines) > LINES or any(len(line) > LINE_WIDTH for line in lines) or len("\n".join(lines)) >= MESSAGE_TEXT:
            break
        best = "\n".join(lines)
    return best


def item_file(game, arc, which, patches):
    """the game's item messages (`which` "messages": itmsg.dat's layout) or icons ("icons": itemicon.img's) as `patches`
    [(disc offset, bytes, variant)] leave them: romdata's member, or the entry of its MOMO container that holds them"""
    member, entry = getattr(game, which)
    data = kinds._Patched(dict(arc.open(game.romdata).members())[member], patches).read()
    if entry is None:
        return data
    offset, size = pit.momo(data)[entry]
    return data[offset:offset + size]


def item_file_members(game, arc, patches, messages, icon_img):
    """{(pack, member): bytes} of the item messages and icons made: their own members, or the MOMO container that holds
    both as two entries (File 2's pit_comn.dat: the icons then the messages, its last entry) with each entry's own bytes in
    place and what each has more (the second message table, then the more icons) after the last entry, as src/guest_weapons.cpp
    finds them: the second table right after the messages, the icons' block from the next 64 byte boundary after it"""
    (messages_member, messages_entry), (icons_member, icons_entry) = game.messages, game.icons
    pack = game.romdata.rsplit("/", 1)[1]
    if messages_entry is None and icons_entry is None:
        return {(pack, icons_member): icon_img, (pack, messages_member): messages}
    if messages_member != icons_member or messages_entry is None or icons_entry is None:
        raise ValueError("the item messages and icons are either two members or two entries of one MOMO container")
    data = bytearray(kinds._Patched(dict(arc.open(game.romdata).members())[messages_member], patches).read())
    entries = pit.momo(bytes(data))
    if messages_entry != len(entries) - 1 or icons_entry != messages_entry - 1 or \
            entries[icons_entry][0] + entries[icons_entry][1] != entries[messages_entry][0]:
        raise ValueError("the icons aren't the entry right before the messages, the container's last")
    for entry, made in ((icons_entry, icon_img), (messages_entry, messages)):
        offset, size = entries[entry]
        data[offset:offset + size] = made[:size]
    end = entries[messages_entry][0] + entries[messages_entry][1]
    out = bytes(data[:end]) + bytes(messages[entries[messages_entry][1]:])
    out += bytes(-len(out) % 0x40) + bytes(icon_img[entries[icons_entry][1]:])      # (the icons' block on a 64 byte boundary)
    return {(pack, messages_member): out + bytes(-len(out) % 0x40)}


def message_record(game, messages, game_bin, kind):
    """the name record of item `kind` in the item messages (its entry's index in its category's range of the game program's
    entry ranges, the entry's 4th byte its number in the category, plus the records before the first entry's)"""
    categories = kinds.read_categories(game, game_bin)
    c, number = kinds.category_of(categories, kind)
    at = game.entry_ranges - game.game_bin_address
    first, end = game_bin[at + c], game_bin[at + c + 1]
    found = [i for i in range(first, end) if messages[kinds.ENTRIES_AT + 4 * i + 3] == number]
    if len(found) != 1:
        raise ValueError(f"kind {kind:#x}: {len(found)} message entries in its category's range")
    return found[0] + RECORDS_BEFORE


def messages_with(game, arc, bases, record, name, description, data=None):
    """romdata.afs's itmsg.dat as the base patches (the English patch) leave it, with records `record` (the name) and `record`
    + 0x80 (the description) the RE4 weapon's English text, written as the English patch writes its own (bytes inverted,
    `\n` a new line). A whole member: compose lays a later patch's bytes only where an earlier one hasn't changed them. The
    HANDGUN's are records 8 and 0x88: the status screen shows their text, "Handgun" and "Official-issue gun of the R.P.D.
    Uses 9mm Parabellum rounds" (the English patch's), for the bar's HANDGUN"""
    if data is None:      # the first weapon's: the file as the base patches leave it
        data = item_file(game, arc, "messages", [r for base in bases for r in patchfile.read_patch(base)])
    data = bytearray(data)
    if record is None:
        return bytes(data)
    for at, words in ((record, name), (record + DESCRIPTIONS, fitted(description))):
        raw = words.encode("ascii")
        if len(raw) >= MESSAGE_TEXT:
            raise ValueError(f"{words!r}: longer than an item message's {MESSAGE_TEXT - 1} bytes")
        data[MESSAGE_RECORD * at + 4:MESSAGE_RECORD * at + 4 + MESSAGE_TEXT] = bytes(255 - b for b in raw).ljust(MESSAGE_TEXT, b"\0")
    return bytes(data)


def object_kinds(data):
    """the kinds of the objects OBJSnn.NBD has (its root bones' ids)"""
    model = bh_model.Model(data)
    body = model.bodies[model.i_ahi]
    return {struct.unpack_from("<i", body, at + 68)[0] for at in model._bones() if struct.unpack_from("<i", body, at + 4)[0] == -1}


def objects_model(data, kind):
    """(Model, mesh number) of the object whose root bone's id (the word at +68 of its record) is `kind`: objects and meshes
    are in the same order (OBJS01: 58 root bones, 58 meshes; mesh 0 is id 0's, the HANDGUN on the floor and in the hand,
    and mesh 41 id 400's, Kevin's own: each seen changed in the game when its vertices were scaled)"""
    model = bh_model.Model(data)
    body = model.bodies[model.i_ahi]
    roots = [at for at in model._bones() if struct.unpack_from("<i", body, at + 4)[0] == -1]
    ids = [struct.unpack_from("<i", body, at + 68)[0] for at in roots]
    if len(ids) != len(model.meshes()):
        raise ValueError(f"{len(ids)} objects but {len(model.meshes())} meshes: objects and meshes don't pair")
    if kind not in ids:
        raise ValueError(f"no object of kind {kind:#x}")
    return model, ids.index(kind)


def _mesh_arrays(node):
    """{kind: (count, payload)} of a mesh node's arrays"""
    out, at = {}, 12
    while at + 12 <= len(node):
        flags, count, size = struct.unpack_from("<III", node, at)
        out[(flags >> 16) & 0xFF] = (count, bytes(node[at + 12:at + size]))
        at += size
    return out


def grip(positions):
    """the middle of a handgun's lowest quarter (its grip: the guns stand muzzle to -x, up +z, as both games keep them)"""
    lo = min(p[2] for p in positions)
    hi = max(p[2] for p in positions)
    low = [p for p in positions if p[2] <= lo + 0.25 * (hi - lo)]
    return tuple(sum(p[k] for p in low) / len(low) for k in range(3))


def _blade(positions):
    """(the unit vector, in x and z, from a blade's handle to its tip; the handle's quarter's middle): its long axis in the
    x-z plane (both games' knives lie flat to y), the handle the half that is thicker in y (the blade is flat: Outbreak's
    Kitchen Knife 0 against 1.4, RE4's Combat Knife 1.2 against 2.1)"""
    mx = sum(p[0] for p in positions) / len(positions)
    mz = sum(p[2] for p in positions) / len(positions)
    cxx = sum((p[0] - mx) ** 2 for p in positions)
    czz = sum((p[2] - mz) ** 2 for p in positions)
    cxz = sum((p[0] - mx) * (p[2] - mz) for p in positions)
    angle = 0.5 * math.atan2(2 * cxz, cxx - czz)
    axis = (math.cos(angle), math.sin(angle))
    along = [(p[0] - mx) * axis[0] + (p[2] - mz) * axis[1] for p in positions]
    lo, hi = min(along), max(along)

    def thickness(part):
        ys = [p[1] for p, t in zip(positions, along) if part(t)]
        return max(ys) - min(ys) if ys else 0.0
    if thickness(lambda t: t > (lo + hi) / 2) > thickness(lambda t: t < (lo + hi) / 2):
        axis, along, lo, hi = (-axis[0], -axis[1]), [-t for t in along], -hi, -lo     # the handle at the low end
    handle = [p for p, t in zip(positions, along) if t <= lo + 0.25 * (hi - lo)]
    return axis, tuple(sum(p[k] for p in handle) / len(handle) for k in range(3))


def _turned(points, cos, sin):
    """points (or normals) turned about y by the angle of `cos` and `sin`, in the x-z plane"""
    return [(x * cos - z * sin, y, x * sin + z * cos) for x, y, z in points]


# RE4's item pictures doubled for Outbreak's light. The GS modulates a texel by the vertex colour the lighting writes, 0x80
# being 1.0 (Cv = Ct x Cf / 128, up to 0xFF), so RE4 paints its pictures for light up to twice: its Green Herb's leaf averages
# (69, 71, 52) where Outbreak's own herb's is (160, 174, 133), and in the bar's light RE4's herbs drew near black beside it.
# Each channel times 2, saturating at 255; the alpha as it is. Items only (floor and hand: one OBJS object): the enemies'
# bodies are left as they are
ITEM_LIGHT = 2


def _lit_as_outbreak(image):
    """`image` with its colour channels times ITEM_LIGHT, saturating at 255"""
    r, g, b, a = image.convert("RGBA").split()
    r, g, b = (c.point(lambda v: min(255, v * ITEM_LIGHT)) for c in (r, g, b))
    return Image.merge("RGBA", (r, g, b, a))


def weapon_into_objects(objs, kind, parts, hold="grip"):
    """OBJS bytes with object `kind`'s mesh made the RE4 weapon `parts` ([(positions, normals, uvs, strips, image)] in RE4
    millimetres): scaled, its grip put where the old object's was (`hold` "blade": a knife turned about y first, its
    handle-to-tip along the old one's, its handle's quarter on the old one's), on the old mesh's first bone (one piece),
    each texture a new picture of the model's TEX (in the format of the picture the old mesh shows) with a material of its
    own"""
    model, number = objects_model(objs, kind)
    old = model.meshes()[number]
    arrays = _mesh_arrays(old)
    old_positions = [struct.unpack_from("<3f", arrays[7][1], 12 * i) for i in range(arrays[7][0])]
    palette = struct.unpack_from(f"<{arrays[16][0]}I", arrays[16][1])
    old_material = struct.unpack_from("<I", arrays[5][1])[0]
    nine, ten = model.materials()
    old_ref = model.texture_ref(old_material)
    picture = model.picture_number(old_material)

    tex_index = [c[0] for c in model.table].index("TEX")
    tex = bytearray(model.bodies[tex_index])
    entries, at = [], 0
    while at < len(tex):
        size = struct.unpack_from("<I", tex, at)[0]
        entries.append(bh_sld.unpack(bytes(tex[at + 4:at + 4 + size])))
        at += 4 + size
    template = entries[picture]
    side = tm2.pictures(template)[0]

    scaled = [[tuple(SCALE * v for v in p) for p in part[0]] for part in parts]
    turned_normals = [part[1] for part in parts]
    if hold == "blade":
        (ox, oz), target = _blade(old_positions)
        (nx, nz), _ = _blade([p for part in scaled for p in part])
        cos, sin = nx * ox + nz * oz, nx * oz - nz * ox          # the turn taking (nx, nz) onto (ox, oz)
        scaled = [_turned(part, cos, sin) for part in scaled]
        turned_normals = [_turned(normals, cos, sin) for normals in turned_normals]
        _, source = _blade([p for part in scaled for p in part])
    elif hold == "grip":
        target, source = grip(old_positions), grip([p for part in scaled for p in part])
    elif hold == "box":
        target = source = (0.0, 0.0, 0.0)     # (both games' ammunition boxes stand on y 0, centred on x and z)
    else:
        raise ValueError(f"hold {hold!r}: not grip, blade or box")
    shift = tuple(t - s for t, s in zip(target, source))
    positions, normals, uvs, strips = [], [], [], []
    for (pos, _, uv, part_strips, image), moved, nrm in zip(parts, scaled, turned_normals):
        name = len(entries)
        stream = bh_sld.pack(tm2.restyle(template, _lit_as_outbreak(image)))
        tex += struct.pack("<I", len(stream)) + stream
        entries.append(None)
        new_ten = bytearray(ten[old_ref])
        struct.pack_into("<3I", new_ten, 12, name, side.width, side.height)
        ten.append(new_ten)
        new_nine = bytearray(nine[old_material])
        struct.pack_into("<I", new_nine, 268, len(ten) - 1)
        nine.append(new_nine)
        material = len(nine) - 1
        base = len(positions)
        positions += [tuple(v + s for v, s in zip(p, shift)) for p in moved]
        normals += list(nrm)
        uvs += list(uv)
        strips += [(material, [base + i for i in s]) for s in part_strips]
    model.kids[model._kid(9)] = bh_model._list(bh_model._u32(model.kids[model._kid(9)], 0), nine)
    model.kids[model._kid(10)] = bh_model._list(bh_model._u32(model.kids[model._kid(10)], 0), ten)
    model.bodies[tex_index] = tex
    name, offset, size, count = model.table[tex_index]
    model.table[tex_index] = (name, offset, size, len(entries))
    # one piece: every vertex on the old mesh's first bone (OBJS01's HANDGUN: 238 of its 467 vertices hang on it, the frame)
    node = outbreak_character._mesh(positions, normals, uvs, strips, [[(palette[0], 100.0)]] * len(positions))
    meshes = model.meshes()
    meshes[number] = bytearray(node)
    model.kids[model._kid(2)] = bh_model._list(bh_model._u32(model.kids[model._kid(2)], 0), meshes)
    return model.to_bytes()


def _catalog():
    import json
    return {w["item"]: w for w in json.loads((Path(__file__).parent / "re4_weapons.json").read_text())}


def placeable(game, scenario, weapons=None):
    """the RE4 weapons and ammunition an item of `scenario` can be, [{"item", "name", "kind", "quantity", "ammo"}] (the kind
    its items take, a full magazine or a box): the ones made in it (made() gives one only to the scenarios that have the
    Outbreak item it is made from: its class and its model are copies of that one's). None for File 2 (not done yet)"""
    if game not in kinds.GAMES:
        return None
    g = kinds.GAMES[game]
    weapons = WEAPONS + AMMO + HEALING if weapons is None else weapons
    catalog = _catalog()
    ammo_names = {w["ammo"]["item"]: w["ammo"]["name"] for w in catalog.values() if w["ammo"]}
    arc = archive.Archive(game)
    members = dict(arc.open(f"{g.scenario_packs}/r{scenario:03d}.afs").members())
    dat = members[f"item{scenario:03d}.dat"].read()
    out = []
    if scenario not in g.scenarios:
        return out
    for spec in weapons:
        new_kind = spec.get("new_kind")
        ammo = spec.get("ammo", False)
        likes = spec.get("likes", [(spec["like_kind"] if new_kind is not None else spec["kind"], spec.get("like_number"))])
        found = next((k for k, n in likes if class_of(g, dat, k, n, weapon=not ammo) is not None), None)
        if found is None:
            continue
        if spec.get("recovery"):
            out.append({"item": spec["re4_ammo"], "name": spec["name"], "kind": new_kind, "quantity": spec["quantity"],
                        "ammo": False, "recovery": True, "picture": spec["model"] is not None})
        elif ammo:
            out.append({"item": spec["re4_ammo"], "name": ammo_names[spec["re4_ammo"]], "kind": new_kind,
                        "quantity": spec["quantity"], "ammo": True})
        else:
            weapon = catalog[spec["re4_item"]]
            out.append({"item": spec["re4_item"], "name": weapon["name"], "kind": found if new_kind is None else new_kind,
                        "quantity": weapon["levels"]["capacity"][0], "ammo": False})
    return out


def weapon_icons(game, arc, packs, catalog, tables, patches):
    """([each table's itmsg bytes], itemicon.img bytes): each RE4 item of `tables` [(a message table, {its item number: its
    entry})] given an icon of its own after the game's (re4_weapons_icons.with_more), a render of its model from the RE4 disc
    in the palette its entry names (byte 0) on the background of the icon it had, the entry's byte 1 made its number; the
    game's own icons left as they are. A weapon is drawn from its side (re4_weapons.render), an ammunition box from above
    and a side, as RE4's inventory shows it"""
    import tempfile

    import re4_weapons
    img = item_file(game, arc, "icons", patches)
    old, palettes = icons.split(img)
    out, more = [], []
    with tempfile.TemporaryDirectory() as folder:
        for messages, entries in tables:
            data = bytearray(messages)
            for item, entry in entries.items():
                at = kinds.ENTRIES_AT + 4 * entry
                palette, had = data[at], data[at + 1]
                path = Path(folder) / f"{item}.png"
                if not catalog[item]["model"]:
                    continue            # (no RE4 model: the like kind's icon kept)
                if catalog[item].get("box"):
                    render_box(packs, catalog[item], path)
                else:
                    re4_weapons.render(packs, catalog[item], path)
                more.append(icons.icon_from(Image.open(path), bytes([old[had][0]]) * icons.ICON,
                                            icons.colours(palettes, palette)))
                data[at + 1] = len(old) + len(more) - 1
            out.append(bytes(data))
    if len(old) + len(more) > 0x100:
        raise ValueError("an entry's icon number is a byte: more than 256 icons")
    img, _ = icons.with_more(img, more)
    return out, img


def shown_name(name):
    """RE4's item name as Outbreak shows it: RE4's count glyph in a mix's name ("Green Herb (%2)", ss_item.dat's code read
    as %2) written as the inventory shows it: "Green Herb (X2)"
    """
    return re.sub(r"%(\d)", r"X\1", name) if name else name


def picture(iso, item, path):
    """a PNG at `path` of the RE4 weapon or ammunition `item` ("0x27", its RE4 item number) placeable() lists: a weapon from
    its side, an ammunition box as its icon shows it"""
    import re4_weapons
    packs = LoosePacks(re4_enemies.Packs(iso))
    spec = next((a for a in WEAPONS + AMMO + HEALING if a.get("re4_ammo") == item), None)
    if spec is not None and spec["model"] is None:
        raise ValueError(f"{item}: RE4 has no model of it (a mix)")
    if spec is not None:
        (render_box if spec.get("hold") == "box" else re4_weapons.render)(packs, {"model": spec["model"]}, path)
        return
    weapon = _catalog().get(item)
    if weapon is None or not weapon["model"]:
        raise ValueError(f"{item}: not an RE4 weapon or ammunition with a model")
    re4_weapons.render(packs, weapon, path)


def render_box(packs, item, path):
    """an ammunition box's model seen from 35 degrees above and 30 to the side (y up, as RE4's pick-up models stand)"""
    import preview
    m = item["model"]
    meshes = re4_enemies.meshes(packs, m["pack"][:-4], [{"entry": m["bin"], "texture": m["tpl"]}])
    yaw, pitch = math.radians(30), math.radians(35)

    def view(v):
        x, y, z = v
        x, z = x * math.cos(yaw) + z * math.sin(yaw), -x * math.sin(yaw) + z * math.cos(yaw)
        y, z = y * math.cos(pitch) - z * math.sin(pitch), y * math.sin(pitch) + z * math.cos(pitch)
        return (x, y, z)
    preview.render([([view(v) for v in pos], uvs, tris, image) for pos, uvs, tris, image in meshes], str(path), size=320,
                   yaw_list=(0,))


def build(iso, out, bases, weapons=None, game=kinds.FILE1):
    """OUT: the base patches and the weapons, one patch; the report's lines"""
    ranges, new_members, report = made(iso, bases, weapons, game=game)
    own = str(out) + ".data"
    patchfile.write_patch(own, ranges)
    report += bh_studio_build.compose(game.name, {}, str(out), list(bases) + [own], members=new_members)
    Path(own).unlink()
    return report


# What an RE4 drop source (an RE4 enemy or crate: em_sub.cpp's RandomItemCk) can drop that needs a kind of ours: the First
# Aid Spray (5), the Green Herb (6) and the Red Herb (0x19); its ammunition is for the guns the player can hold there (the
# placed ones). Its pesetas (0x78) have no kind
# What RE4's enemies drop (em_sub.cpp's RandomItemCk: the First Aid Spray, Green and Red Herbs and the grenades; em24's death
# the eggs): made in a scenario with RE4 drop sources, for src/guest_weapons.cpp's DropItem
DROP_KINDS = (0x148, 0x13F, 0x140, 0x21, 0x22, 0x23, 0x149, 0x14A, 0x14B)


def for_game(game, weapons):
    """the specs with each new kind (and the kinds in its combinations) the game's own (kinds.Game.kinds)"""
    remap = dict(game.kinds)
    if not remap:
        return weapons

    def kind(k):
        return remap.get(k, k)
    out = []
    for spec in weapons:
        spec = dict(spec)
        if spec.get("new_kind") is not None:
            spec["new_kind"] = kind(spec["new_kind"])
        if spec.get("combos"):
            spec["combos"] = [(kind(other), kind(result), action) for other, result, action in spec["combos"]]
        out.append(spec)
    return out


def kinds_needed(game, scenario, weapons, catalog, items, beside, drops):
    """the new kinds whose objects `scenario`'s OBJS file gets: the ones placed in it (its item tables as the Studio's `items`
    leave them; with `beside`, each new kind whose like kind is placed), the RE4 ammunition of the RE4 guns placed, the
    healing items its RE4 drop sources can drop (`drops`), and every mix of the healing items it has. The models' heap
    (0xE00000 at start-up) holds the scenario's objects: every RE4 item in every scenario filled the bar's to 47 KB of free
    room and its first cutscene hung rebuilding the characters' models. Nothing carries over between scenarios in single
    play, so this is complete"""
    import bh_items
    own = items.get(scenario, {})
    table = bh_items.Items(game, scenario)
    edited = {number: change.get("kind") for number, change in (own.get("edits") or {}).items()}
    placed = set()
    for item in table.items:
        kinds = {k for k, _ in item.kinds.values()}
        placed |= {edited[item.number]} if edited.get(item.number) is not None else kinds
    placed |= {item["kind"] for item in own.get("new", ())}
    if beside:
        placed |= {spec["new_kind"] for spec in weapons if spec.get("new_kind") is not None
                   and any(k in placed for k, _ in spec.get("likes", [(spec.get("like_kind"), None)]))}
    if drops:
        placed |= set(DROP_KINDS)
    ammo_of = {spec["re4_ammo"]: spec["new_kind"] for spec in weapons if "re4_ammo" in spec}
    for spec in weapons:
        if "re4_item" in spec and spec.get("new_kind", spec.get("kind")) in placed:
            ammo = (catalog[spec["re4_item"]]["ammo"] or {}).get("item")
            if ammo in ammo_of:
                placed.add(ammo_of[ammo])
    grown = True
    while grown:
        grown = False
        for a, b, mix in _MIXES:
            if a in placed and b in placed and mix not in placed:
                placed.add(mix)
                grown = True
    return placed


def made(iso, bases, weapons=None, items=None, beside=True, drops=(), game=kinds.FILE1):
    """(patch ranges [(disc offset, bytes, variant)], whole members {(pack, name): bytes}, report lines) of the weapons over
    the base patches. `items` {scenario: {"edits": {item number: change}, "new": [item]}} are a scenario's own item changes
    (the Studio's, as bh_items takes them), made in the same item files as the new kinds' classes; `beside`: an item of each
    new kind laid beside its like kind's first (a way to get them without the Studio); `drops`: the scenarios with RE4 drop
    sources (their healing items' kinds made too). A scenario's OBJS file gets only the new kinds it can show (kinds_needed)"""
    items = items or {}
    weapons = for_game(game, WEAPONS + AMMO + HEALING if weapons is None else weapons)
    catalog = _catalog()
    # the guns each RE4 ammunition kind loads: {its kind: [the gun kinds]}
    ammo_kinds = {spec["re4_ammo"]: spec["new_kind"] for spec in weapons if "re4_ammo" in spec and "combos" not in spec}
    ammo_guns = {}
    for spec in weapons:
        if "re4_item" in spec and (catalog[spec["re4_item"]]["ammo"] or {}).get("item") in ammo_kinds:
            ammo = ammo_kinds[catalog[spec["re4_item"]]["ammo"]["item"]]
            ammo_guns.setdefault(ammo, []).append(spec.get("new_kind", spec.get("kind")))
    packs = LoosePacks(re4_enemies.Packs(iso))
    arc = archive.Archive(game.name)
    game_bin = arc.open(game.game_bin)
    report, ranges, new_members = [], [], {}
    needed = {scenario: kinds_needed(game.name, scenario, weapons, catalog, items, beside, scenario in drops)
              for scenario in game.scenarios}
    messages = messages_with(game, arc, bases, None, None, None)
    new_kinds, pending, ammo_specs, numbers_made, records = [], [], [], set(), {}
    names = descriptions = None
    for spec in weapons:
        if "re4_ammo" in spec:
            if names is None:
                import re4_weapons
                names, descriptions = re4_weapons.item_names(packs), re4_weapons.item_descriptions(packs)
            number = int(spec["re4_ammo"], 16)
            spec = {**spec, "item": {"item": spec["re4_ammo"], "name": shown_name(names[number]),
                                     "description": descriptions[number], "model": spec.get("model"),
                                     "box": spec.get("hold") == "box"}}
            ammo_specs.append(spec)
        weapon = catalog[spec["re4_item"]] if "item" not in spec else spec["item"]
        ammo = spec.get("ammo", False)
        capacity = None if ammo else weapon["levels"]["capacity"][0]
        quantity = spec.get("quantity", capacity)
        damage = 0 if ammo else spec.get("hit_damage", weapon["damage_vs_ganado"][0])
        model = weapon["model"]          # (none: an item RE4 has no model of its own for keeps its like kind's)
        parts = re4_enemies.by_texture(packs, model["pack"][:-4], [{"entry": model["bin"], "texture": model["tpl"]}]) \
            if model else None
        far = weapon["beyond_6m_firepower"][0] / weapon["levels"]["firepower"][0] if "beyond_6m_firepower" in weapon else None
        number = spec.get("number") if game.own_numbers else spec.get("like_number")
        if not ammo and game.own_numbers and spec["number"] not in numbers_made:
            ranges += game_bin_ranges(game, arc, spec["number"], spec["like_number"], damage, far)
            numbers_made.add(spec["number"])         # (the grenades share one)
        if "blast" in spec:
            blast, blast_like, blast_damage = spec["blast"]
            ranges += game_bin_ranges(game, arc, blast, blast_like, blast_damage, None, attack_only=True)
        new_kind = spec.get("new_kind")
        likes = spec.get("likes", [(spec["like_kind"] if new_kind is not None else spec["kind"], spec.get("like_number"))])
        if new_kind is None:
            record = message_record(game, messages, game_bin.read(), likes[0][0])
            if "message" in spec and game.own_numbers and record != spec["message"]:
                raise ValueError(f"{weapon['name']}: kind {likes[0][0]:#x}'s message record is {record:#x}, not {spec['message']:#x}")
            records[spec["re4_item"]] = record
            messages = messages_with(game, arc, bases, record, weapon["name"], weapon["description"], messages)
        else:
            new_kinds.append((new_kind, likes[0][0], weapon, spec.get("table", 1)))
        made = []
        for scenario in game.scenarios:
            pack = f"r{scenario:03d}.afs"
            members = dict(arc.open(f"{game.scenario_packs}/{pack}").members())
            dat_name = f"item{scenario:03d}.dat"
            dat = members[dat_name]
            objs_name = next(n for n in members if n.upper() == f"OBJS{scenario:02d}.NBD")
            objs = new_members.get((pack, objs_name)) or members[objs_name].read()
            shown = object_kinds(objs)
            # the first like kind the scenario has a class of, and a model of when the new kind is made of its model (File
            # 2's scenarios have classes of launcher rounds they have no models of)
            found = next(((k, n, at) for k, n in likes
                          for at in [class_of(game, dat.read(), k, n, weapon=not ammo)]
                          if at is not None and (new_kind is None or k in shown)), None)
            if found is None or (new_kind is not None and new_kind not in needed[scenario]):
                continue                     # the scenario has no such weapon, or can't show this new kind
            kind, _, at = found
            if new_kind is None:
                new_members[(pack, objs_name)] = weapon_into_objects(objs, kind, parts)
                ranges.append((dat.offset + at + 8, struct.pack("<H", capacity), 0))
                if game.own_numbers:
                    ranges.append((dat.offset + at + 0xE, bytes([spec["number"]] * 2), 0))
                ranges += loaded_rounds(game.name, scenario, kind, capacity)
            else:
                cloned = kinds.clone_object(objs, kind, new_kind)
                new_members[(pack, objs_name)] = weapon_into_objects(cloned, new_kind, parts, spec.get("hold", "grip")) \
                    if parts else cloned
                pending.append((pack, scenario, dat_name, kind, new_kind, capacity, quantity, number,
                                spec.get("combos"), not ammo, spec.get("fields")))
            made.append(scenario)
        kind = likes[0][0]
        what = f"new kind {new_kind:#x}, made like kind {kind:#x}," if new_kind is not None else f"kind {kind:#x}'s class is"
        number = f"weapon {number:#x}" if not ammo else "ammunition"
        report.append(f"{weapon['name']}: {what} {number} in scenarios {made}: magazine {capacity}, damage {damage}")
    # the new kinds' classes and items, in the item files as every in-place change (the base patches' and the replaced
    # weapons' magazines and rounds) leaves them, a scenario's new kinds one after another
    base_ranges = [r for path in bases for r in patchfile.read_patch(path)]
    by_pack = {}
    for pack, scenario, dat_name, *wanted in pending:
        by_pack.setdefault((pack, scenario, dat_name), []).append(wanted)
    for (pack, scenario, dat_name), wanted in by_pack.items():
        own = items.get(scenario, {})
        grown = kinds.placed_items(game.name, scenario, [(like, kind, quantity) for like, kind, _, quantity, *_ in wanted] if beside
                                   else [], base_ranges + ranges, new=own.get("new", ()), edits=own.get("edits"))
        # the RE4 ammunition's combinations: a box loads each of its guns the scenario has (as Handgun Rounds load the
        # HANDGUN: (the box, the gun, 1) on the gun's class, (the gun, the gun, 2) on the box's), two boxes put together
        present = class_kinds(grown[dat_name]) | {kind for _, kind, *_ in wanted}
        extra = {}
        for like, kind, capacity, _, number, combos, is_weapon, fields in wanted:
            if kind in ammo_guns:
                guns = [g for g in ammo_guns[kind] if g in present]
                combos = [(g, g, 2) for g in guns] + [(kind, kind, 3)]
                for g in guns:
                    extra.setdefault(g, []).append((kind, g, 1))
            grown[dat_name], _ = kinds.with_class(game, grown[dat_name], like, kind, capacity, number, combos, weapon=is_weapon,
                                                  fields=fields)
        if extra:
            grown[dat_name] = kinds.with_combos(game, grown[dat_name], extra)
        new_members.update({(pack, name): data for name, data in grown.items()})
    if new_kinds:
        categories = kinds.read_categories(game, game_bin.read())
        before = list(categories)
        for k, like, _, _ in sorted(new_kinds, key=lambda n: n[0]):     # (a category grows a kind at a time)
            try:
                kinds.category_of(categories, k)
            except ValueError:
                categories = kinds.grown_categories(categories, k)
        if categories != before:
            ranges.append((game_bin.offset + game.categories - game.game_bin_address,
                           b"".join(struct.pack("<2H", *c) for c in categories), 0))
        first = [(k, like) for k, like, _, table in new_kinds if table == 1]
        messages, entry_ranges, placed = kinds.insert_messages(game, messages, game_bin.read(), first, categories)
        ranges.append((game_bin.offset + game.entry_ranges - game.game_bin_address, entry_ranges, 0))
        second, second_ranges, placed2 = kinds.second_table(messages, entry_ranges,
                                                            [(k, like) for k, like, _, table in new_kinds if table == 2],
                                                            categories)
        for k, _, weapon, table in new_kinds:
            at = (placed if table == 1 else placed2)[k]
            if table == 1:
                messages = messages_with(game, arc, bases, at + RECORDS_BEFORE, weapon["name"], weapon["description"], messages)
            else:
                second = messages_with(game, arc, bases, at + RECORDS_BEFORE, weapon["name"], weapon["description"], second)
            report.append(f"{weapon['name']}: message entry {at} of table {table}")
    entries = {item: record - RECORDS_BEFORE for item, record in records.items()}
    entries.update({weapon["item"]: placed[k] for k, _, weapon, table in new_kinds if table == 1})
    entries2 = {weapon["item"]: placed2[k] for k, _, weapon, table in new_kinds if table == 2}
    catalog.update({spec["item"]["item"]: spec["item"] for spec in ammo_specs})
    (messages, second), icon_img = weapon_icons(game, arc, packs, catalog, [(messages, entries), (second, entries2)],
                                                base_ranges)
    report.append("icons: " + ", ".join(f"{catalog[i]['name']} {table[kinds.ENTRIES_AT + 4 * e + 1]}"
                                        for table, es in ((messages, entries), (second, entries2)) for i, e in es.items()))
    new_members.update(item_file_members(game, arc, base_ranges, kinds.with_second(messages, second, second_ranges),
                                         icon_img))
    # the sound bank loaded with the weapon in hand is weaponNN.snd of its number (0x1D6EF0): each RE4 weapon's is made a copy
    # of the Outbreak weapon's it replaces (RE4's own banks aren't decoded), so it sounds as that one did
    sounds = dict(arc.open(game.sounds).members())
    banks_made = set()
    for spec in weapons if game.own_numbers else ():
        if spec.get("ammo") or spec["number"] in banks_made:
            continue
        banks_made.add(spec["number"])          # (the grenades share one)
        own, like = f"weapon{spec['number']:02d}.snd", f"weapon{spec['like_number']:02d}.snd"
        if own not in sounds and spec.get("own_sounds"):
            report.append(f"{catalog[spec['re4_item']]['name']}: no {own} (the banks stop at weapon46.snd): its sounds are "
                          f"RE4's own, played by src/guest_weapons.cpp from the RE4 pack")
            continue
        if own not in sounds or like not in sounds:
            raise ValueError(f"no {own} or {like} in adxsnd.afs to give the weapon its sounds")
        new_members[("adxsnd.afs", own)] = sounds[like].read()
    for scenario in sorted(set(items) - {scenario for _, scenario, _ in by_pack}):      # (a scenario with no new kind)
        own = items[scenario]
        grown = kinds.placed_items(game.name, scenario, [], base_ranges + ranges, new=own.get("new", ()), edits=own.get("edits"))
        new_members.update({(f"r{scenario:03d}.afs", name): data for name, data in grown.items()})
    return ranges, new_members, report


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 1
    print("\n".join(build(argv[1], argv[2], argv[3:])))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
