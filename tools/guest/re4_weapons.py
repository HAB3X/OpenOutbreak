#!/usr/bin/env python3
"""Resident Evil 4's weapons (PS2, USA, SLUS-211.34): every weapon item with its name, model, sounds and numbers, read from
the disc; the rules RE4's code applies to them, from the GameCube decomp (~/Downloads/re4-master, read as reference only).

    re4_weapons.py RE4_ISO OUT.json [RENDER_DIR]     the catalog as JSON; with RENDER_DIR, each model drawn from the side

Where each number comes from (docs/research/re4-weapons.md has the evidence and what isn't checked):
- The tables are the PS2 executable's own, at the addresses below. Each was found by the GameCube decomp's values and
  then confirmed by the PS2 code that reads it (the address given with it); the PS2 values differ from the GameCube's in
  places (the Red9's firepower 1.6 to 6.5 here, 1.4 to 5.0 there), so the GameCube tables are not used.
- Names: the item name table of Core.dat's message entry 17 (its English part), by item number.
- Models: the weapon pack (wepNN.dat) the executable's file table names for the weapon's number, and in it the entry the
  decomp's weapon code loads (its WEP_ARC_PTR / PL_ARC_PTR number), 4 lower on PS2 as in the enemy packs; every one is
  checked to be a BIN (and its texture a TPL) in the PS2 pack.
"""
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "ps2-native-runtime" / "tools"))
import disc as discmod  # noqa: E402
import re4_catalog  # noqa: E402
import re4_enemies  # noqa: E402

# SLUS_211.34 is loaded at 0x100000 from file offset 0x1000 (its one program header)
LOAD_ADDRESS, LOAD_OFFSET = 0x100000, 0x1000
WEAPON_NUMBERS = 49  # GetWepDmVal (0x1BCC80) takes weapon numbers below 49 (sltiu 0x31), others as 2
# (address, the code that reads it)
WEP_INFO = 0x3A99C0        # 22 byte rows: item, ammo type bits, weapon number, type, parts, ammo item, capacity[7];
                           # WeaponId2WeaponNo's loop at 0x1203A8 (decomp item.cpp:78 ITEM_WEAPON_INFO)
WEP_INFO_COUNT = 0x2F01F4  # its row count (43), the loop's bound read at 0x120398
WEP_LEVELS = 0x3A9D78      # 6 byte rows: item, the number of levels of firepower, firing speed, reload speed, capacity;
                           # 30 rows, the loop at 0x121160 (decomp item.cpp:124 WEAPON_LEVEL)
FIREPOWER = 0x321750       # float [49][7]: the damage rate by firepower level; GetWepDmVal 0x1BD04C (em_dm_val.cpp:64)
SHOTGUN_FAR = 0x321CB0     # float [3][7]: the shotguns' rate beyond 6 m (weapons 7, 8, 0x21); 0x1BD0A4 (em_dm_val.cpp:114)
GANADO_DAMAGE = 0x320DF0   # int [49]: base damage against the Ganados (Dmg_tbl_em10); GetWepDmVal's lookup (em_dm_val.cpp:9)
RELOAD_FRAMES = 0x3BF338   # float [49][3]: reload motion frames by reload level; getReloadRatio 0x11A128 (pl_class.cpp:64)
SHOT_FRAMES = 0x3BF7D8     # float [49][5]: the fire motion's shot frame by firing speed level; getSpeedRatio 0x11A098
                           # (pl_class.cpp:160)
LEON_FILES = 0x328E58      # 8 byte rows [49]: the weapon pack's and code's member numbers in BIO4DAT.AFS (u16, u16, 0);
                           # decomp read.cpp:727 wep_data_leon
NO_AMMO = 0xFF             # the ammunition item of weapons that take none (the knife, launchers, grenades); 0 is Magnum Ammo
INFINITE = 0x8000          # a capacity of 0x8000: no ammunition used (the PS2's; the GameCube's 0xFFFF)

# Core.dat: entry 17 is the item names' MDT, six languages; the second is English. ss_item.dat: entry 0 the descriptions
NAMES_ENTRY, NAMES_LANGUAGE = 17, 1
DESCRIPTIONS_ENTRY = 0

# The message font's codes (u16): read off the item descriptions of ss_item.dat, e.g. "A 9mm handgun with Burst-Fire
# capability."; codes below 0x80 are control codes
PUNCTUATION = {0x80: " ", 0x90: "+", 0x91: "-", 0x92: "/", 0x94: ",", 0x95: ".", 0x98: "(", 0x99: ")", 0x9A: "!",
               0x9B: "?", 0x9D: '"', 0x123: "'", 0x135: "%"}

# Penetration: how many enemies one shot can hit (PlWepHitCheck2's list size, decomp pl_wep.cpp:213-286; GameCube code,
# the PS2's not compared). Weapon 1 (the Punisher) goes to 5 above firepower level 6.
PENETRATION = {1: 2, 2: 1, 3: 1, 4: 1, 5: 3, 6: 3, 7: 1, 8: 1, 9: 5, 0xA: 5, 0xB: 1, 0xC: 1, 0xD: 1, 0xE: 1, 0xF: 5,
               0x10: 20, 0x11: 1, 0x12: 20, 0x13: 20, 0x14: 20, 0x15: 1, 0x16: 20, 0x17: 20, 0x19: 1, 0x1A: 1, 0x1C: 1,
               0x1F: 1, 0x20: 1, 0x21: 1, 0x2D: 20}
# Blast weapons: their hit is a sphere around the point, not a line (pl_wep.cpp:316-326)
BLAST = {0x12, 0x13, 0x14, 0x16, 0x17, 0x29, 0x2D}
# A head hit (em10SetDmVal, em10.cpp:25919-25978; Ganados): x1.2, rifles (9, 0xA) x5; a 1 in 12 chance of x10 for every
# weapon but these; the Handgun (2) above firepower level 5 a 1 in 2 chance of x10; shotguns (7, 8, 0x21) within 6 m a 1 in 3
NO_CRITICAL = {0, 0xE, 0x10, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1F, 0x20, 0x22, 0x23, 0x24, 0x25, 0x2A}
# Aim sway while aimed, degrees (pitch, yaw): cObjWep::setAbility; 5.73 / 2.86 unless the weapon's init says otherwise
# (pl_wep.h:78). The Red9 with stock (objMauser.cpp:54) and the Matilda (objVp70.cpp:61) 1.146 / 0.572; the TMP by type
# (objMachinegun.cpp:69-88): 7.0 / 2.1 without the stock, x0.2 of 5.73 / 2.86 with it
SWAY = {(3, 2): (1.146, 0.572), (0x11, 0): (1.146, 0.572), (0xB, 0): (7.0, 2.1), (0xB, 1): (5.73 * 0.7, 2.86 * 0.7),
        (0xB, 2): (5.73 * 0.2, 2.86 * 0.2), (0xB, 3): (5.73 * 0.2, 2.86 * 0.2)}
DEFAULT_SWAY = (5.73, 2.86)


def module_number(no, kind):
    """the row of Leon's file table a weapon number and type load (ReadWepData's mapping for Leon, decomp read.cpp:819-858:
    grenades and eggs share one module, the stock, scope and special variants have their own packs)"""
    if no in (0x19, 0x1F, 0x20, 0x16, 0x17):
        return 0x13
    return {(3, 2): 0x12, (9, 1): 0x15, (9, 2): 0x18, (0xA, 1): 0x1F, (0xA, 2): 0x20, (0xE, 1): 0x19,
            (0xD, 2): 0x1E}.get((no, kind), 0x14 if no == 0xB and kind > 1 else no)


def model_entries(code, no, kind):
    """(pack, BIN entry, TPL entry) of the weapon model the code loads, in the decomp's (GameCube) numbering, or None;
    "pl" is the player's pack. Each from the weapon object's init in the decomp."""
    if code == "wep02":  # Wep02_init (wep02.cpp:23): weapon 2's object objRuger.cpp:40-47, weapon 3's objMauser.cpp:46-56
        return ("wep", 7 if (no == 2 and kind == 1) or (no == 3 and kind == 2) else 6, 5)
    if code in ("wep01", "wep04", "wep06"):  # objFn57.cpp:40-50, wep04.cpp:77-84, wep06.cpp:50-61: type 1 the second model
        return ("wep", 7 if kind == 1 else 6, 5)
    if code == "wep11":  # objMachinegun.cpp:35-49: one model a type
        return ("wep", 6 + min(kind, 3), 5)
    if code == "wep13":  # objRocket.cpp:212: the launcher from the player's pack
        return ("pl", 0x76, 0x75)
    if code == "wep19":  # wep19.cpp:136-170: the grenade (0x6A) or egg (0x7D) from the player's pack, a texture each kind
        return ("pl",) + {0x13: (0x6A, 0x6B), 0x16: (0x6A, 0x6D), 0x17: (0x6A, 0x6F), 0x19: (0x7D, 0x7E),
                          0x1F: (0x7D, 0x7F), 0x20: (0x7D, 0x80)}[no]
    fixed = {"wep05": (6, 5), "wep07": (5, 6), "wep08": (5, 6), "wep09": (0xA, 9), "wep10": (0xA, 9), "wep12": (6, 5),
             "wep14": (8, 7), "wep15": (6, 5), "wep16": (6, 5), "wep17": (6, 5), "wep33": (5, 6)}
    # objCivilian.cpp:38, wep07.cpp:49, wep08.cpp:59, objSniper.cpp:38, objHkSniper.cpp:32, objTompson.cpp:29,
    # objMine.cpp:51, wep15.cpp:55, wep16.cpp:39, objVp70.cpp:41, wep33.cpp:49
    return ("wep",) + fixed[code] if code in fixed else None


PS2_SHIFT = 4  # the PS2 packs number their entries 4 lower than the decomp's (as the enemy packs: tools/guest/README.md)


class Executable:
    def __init__(self, data):
        self.data = data

    def at(self, address):
        return address - LOAD_ADDRESS + LOAD_OFFSET

    def unpack(self, fmt, address):
        return struct.unpack_from(fmt, self.data, self.at(address))

    def rows(self, fmt, address, count):
        size = struct.calcsize(fmt)
        return [self.unpack(fmt, address + size * k) for k in range(count)]


def text(codes):
    out = ""
    for c in codes:
        if c in PUNCTUATION:
            out += PUNCTUATION[c]
        elif 0x83 <= c <= 0x8C:
            out += chr(ord("0") + c - 0x83)
        elif 0xA7 <= c <= 0xC0:
            out += chr(ord("A") + c - 0xA7)
        elif 0xC1 <= c <= 0xDA:
            out += chr(ord("a") + c - 0xC1)
        else:
            raise ValueError(f"message code {c:#x} isn't in the font table read so far")
    return out


def item_strings(mdt):
    """[codes] of an item message table (an MDT), by item number: its first string's words are the offsets of the item
    strings after the table of string offsets (the first of which is that table); each string ends at code 1"""
    first = struct.unpack_from("<I", mdt, 4)[0]
    offsets = list(struct.unpack_from(f"<{(first - 4) // 4}I", mdt, 4))[1:]
    at = first
    while at + 4 <= len(mdt) and first < struct.unpack_from("<I", mdt, at)[0] < len(mdt):
        offsets.append(struct.unpack_from("<I", mdt, at)[0])
        at += 4
    out = []
    for start in offsets:
        codes, k = [], start
        while (c := struct.unpack_from("<H", mdt, k)[0]) != 1:
            codes.append(c)
            k += 2
        out.append(codes)
    return out


def item_names(packs):
    """{item number: English name}: Core.dat's names MDT (six languages, the second English); a name is
    [0, codes..., 0xE, 8]"""
    mdt = packs.entries("Core.dat")[NAMES_ENTRY]
    starts = list(struct.unpack_from("<6I", mdt, 4)) + [len(mdt)]
    names = {}
    for item, codes in enumerate(item_strings(mdt[starts[NAMES_LANGUAGE]:starts[NAMES_LANGUAGE + 1]])):
        if codes[:1] != [0] or codes[-2:] != [0xE, 8]:
            raise ValueError(f"item {item:#x}: its name isn't framed as the others ({codes[:3]}...)")
        try:
            names[item] = text(codes[1:-2]).strip()
        except ValueError:
            names[item] = None  # a name with codes not read yet (other alphabets, herbs' "%2"): not a weapon's
    return names


def item_descriptions(packs):
    """{item number: English description}: ss_item.dat's MDT (the inventory screen's, the USA disc's one language); a
    description is [0, 0x80, 0x80, 0x11, its item number, then lines (code 3 between, and before the first), 8]. One with
    other control codes (below 0x80) or none written is None: no weapon's is so"""
    descriptions = {}
    for item, codes in enumerate(item_strings(packs.entries("ss_item.dat")[DESCRIPTIONS_ENTRY])):
        if codes[:4] != [0, 0x80, 0x80, 0x11] or (len(codes) > 4 and codes[4] != item):
            raise ValueError(f"item {item:#x}: its description isn't framed as the others ({codes[:6]}...)")
        body = codes[5:-1] if codes[-1:] == [8] else None
        if not body or any(c < 0x80 and c != 3 for c in body):
            descriptions[item] = None
            continue
        try:
            descriptions[item] = "\n".join(text(part).strip() for part in _split(body, 3) if part)
        except ValueError:
            descriptions[item] = None  # codes not read yet
    return descriptions


def _split(codes, separator):
    parts = [[]]
    for c in codes:
        if c == separator:
            parts.append([])
        else:
            parts[-1].append(c)
    return parts


def catalog(iso):
    packs = re4_enemies.Packs(iso)
    exe = Executable(discmod.Disc(iso).read_file("/SLUS_211.34"))
    members = [name for name, _ in packs.members]
    names = item_names(packs)
    descriptions = item_descriptions(packs)
    count = exe.unpack("<I", WEP_INFO_COUNT)[0]
    levels = {r[0]: r[1:] for r in exe.rows("<H4B", WEP_LEVELS, 30)}
    firepower = exe.rows("<7f", FIREPOWER, WEAPON_NUMBERS)
    shotgun_far = exe.rows("<7f", SHOTGUN_FAR, 3)
    base = exe.rows("<i", GANADO_DAMAGE, WEAPON_NUMBERS)
    reload = exe.rows("<3f", RELOAD_FRAMES, WEAPON_NUMBERS)
    shot = exe.rows("<5f", SHOT_FRAMES, WEAPON_NUMBERS)
    files = exe.rows("<HHI", LEON_FILES, WEAPON_NUMBERS)
    out = []
    for item, _, no, kind, parts, ammo, *capacity in exe.rows("<HBBBBH7H", WEP_INFO, count):
        n_power, n_speed, n_reload, n_capacity = levels.get(item, (1, 1, 1, 1))
        row = module_number(no, kind)
        dat, rel, _ = files[row]
        pack = members[dat][:-4] if dat else None
        code = members[rel][:-4] if rel else None
        w = {"item": f"{item:#04x}", "name": names.get(item), "description": descriptions.get(item),
             "weapon_number": no, "type": kind,
             "ammo": None if ammo == NO_AMMO else {"item": f"{ammo:#04x}", "name": names.get(ammo)},
             "pack": f"{pack}.dat" if pack else None, "code": f"{code}.rel" if code else None,
             "sounds": f"{pack}.snd" if pack and f"{pack}.snd" in members else None,
             "levels": {"firepower": list(firepower[no][:n_power]),
                        "fire_interval_frames": list(shot[no][:n_speed]),
                        "reload_frames": list(reload[no][:min(n_reload, 3)]),
                        "capacity": ["infinite" if c == INFINITE else c for c in capacity[:n_capacity]]},
             "exclusive": {"firepower": firepower[no][6] if firepower[no][6] != firepower[no][5] else None,
                           "capacity": ("infinite" if capacity[6] == INFINITE else capacity[6]) or None},
             "damage_vs_ganado": [round(base[no][0] * f) for f in firepower[no][:n_power]],
             "penetration": PENETRATION.get(no, 1), "blast": no in BLAST,
             "head": {"rate": 5.0 if no in (9, 0xA) else 1.2, "critical_x10": None if no in NO_CRITICAL else "1/12"},
             "aim_sway_degrees": list(SWAY.get((no, kind), DEFAULT_SWAY))}
        if no in (7, 8, 0x21):
            w["beyond_6m_firepower"] = list(shotgun_far[{7: 0, 8: 1, 0x21: 2}[no]][:n_power])
            w["head"]["critical_x10_within_6m"] = "1/3"
        if no == 2:
            w["head"]["critical_x10_exclusive"] = "1/2"
        if no == 1:
            w["penetration_exclusive"] = 5
        model = model_entries(code, no, kind) if code else None
        if model:
            where, b, t = model
            source = pack if where == "wep" else "pl00"
            tags = pack_tags(packs, source)
            b, t = b - PS2_SHIFT, t - PS2_SHIFT
            if tags[b] != "BIN" or tags[t] != "TPL":
                raise ValueError(f"{item:#x}: {source}.dat's entries {b}, {t} are {tags[b]}, {tags[t]}, not BIN and TPL")
            w["model"] = {"pack": f"{source}.dat", "bin": b, "tpl": t}
        else:
            w["model"] = None  # not in the decomp (the PS2's own P.R.L. 412) or no weapon model
        out.append(w)
    return packs, out


def pack_tags(packs, module):
    return re4_catalog.pack_tags(next(node for n, node in packs.members if n == f"{module}.dat" and node.size).read())


def render(packs, weapon, path):
    """the model from its left side: the weapons lie along x with the grip towards +z, so (x, z, -y) is upright"""
    import preview
    m = weapon["model"]
    meshes = re4_enemies.meshes(packs, m["pack"][:-4], [{"entry": m["bin"], "texture": m["tpl"]}])
    side = [([(x, z, -y) for x, y, z in pos], uvs, tris, image) for pos, uvs, tris, image in meshes]
    preview.render(side, str(path), size=320, yaw_list=(0,))


def main(argv):
    if len(argv) not in (3, 4):
        print(__doc__)
        return 1
    packs, weapons = catalog(argv[1])
    Path(argv[2]).write_text(json.dumps(weapons, indent=1) + "\n")
    print(len(weapons), "weapon items,", sum(1 for w in weapons if w["model"]), "with a model")
    if len(argv) == 4:
        folder = Path(argv[3])
        folder.mkdir(parents=True, exist_ok=True)
        for w in weapons:
            if w["model"]:
                render(packs, w, folder / f"{w['item']}.png")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
