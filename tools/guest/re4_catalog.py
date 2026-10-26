#!/usr/bin/env python3
"""Resident Evil 4 enemy catalog: which entries of an enemy pack (BIO4DAT.AFS's emNN.dat) make each model type.

    re4_catalog.py RE4_ISO DECOMP_DIR OUT.json

The GameCube debug build's decompilation (DECOMP_DIR, read as reference: src/emNN/emNN_set.cpp's per-type motion tables
and include/arc/emNN.h's entry numbers) names the entries; the PS2 pack has the same entries in the same order, numbered
lower by a constant per pack, found here by checking that every model and texture the tables name is a BIN or TPL in the
PS2 pack at that offset (an error if no single offset fits). A type's models are its table's BINs, each with its slot's
role and texture as src/em10/em10.cpp uses the table (every Ganado pack runs cEm10's code): see SLOTS.
"""
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "ps2-native-runtime" / "tools"))
import bh_archive as archive  # noqa: E402
import disc as discmod  # noqa: E402


# slot: (role, the slot of its texture, drawn by default). em10.cpp: the body is mot[1] with mot[0]; em10HeadSet draws
# mot[2] (mot[3] the stump of a lost head, mot[4] the parasite head) with mot[5]; em10HandSet the relaxed hands mot[6] and
# mot[11] with mot[0] (7-10 and 12-15 other grips); the robe mot[16] with mot[17]; the merchant's (type 6) coat
# (em10ClothPartsSet: mot[19] by default, mot[18] opened) with mot[17] and the goods inside it mot[20] with mot[0]
# (em10GoodsPartsSet, shown when he opens it); from 21 on, pairs of accessories put on by the enemy's flags (the
# sack 21/22, hoods 23-27, the others 28-40). Types 2, 10, 13, 22 and 24 (J.J., the claw and gatling types) set no head
# or hands: their body is all of them.
SLOTS = {1: ("body", 0, True), 2: ("head", 5, True), 3: ("lost head", 5, False), 4: ("parasite head", 5, False),
         6: ("right hand", 0, True), 11: ("left hand", 0, True), 16: ("robe", 17, True),
         18: ("open coat", 17, False), 19: ("coat", 17, True), 20: ("goods", 0, False),
         21: ("sack", 22, False), 23: ("hood", 24, False), 26: ("hood", 0, False), 27: ("hood", 0, False),
         28: ("accessory", 29, False), 30: ("accessory", 31, False), 32: ("accessory", 33, False),
         34: ("accessory", 35, False), 36: ("accessory", 37, False), 38: ("accessory", 39, False)}
SLOTS.update({k: ("right hand grip", 0, False) for k in (7, 8, 9, 10)})
SLOTS.update({k: ("left hand grip", 0, False) for k in (12, 13, 14, 15)})
NO_HEAD_OR_HANDS = {2, 10, 13, 22, 24}


def pack_tags(data):
    """the pack's entries' tags ("BIN", "TPL", ...)"""
    n = struct.unpack_from("<I", data, 0)[0]
    return [data[0x10 + 4 * n + 4 * i:0x10 + 4 * n + 4 * i + 4].rstrip(b"\0").decode("latin-1") for i in range(n)]


def decomp_types(decomp, module):
    """{type number: [entry names in the motion table's order]} of the module's set function, and the names' numbers"""
    names = {}
    for m in re.finditer(r"#define\s+(\w+)\s+0x([0-9A-Fa-f]+)", (decomp / "include" / "arc" / f"{module}.h").read_text()):
        names[m.group(1)] = int(m.group(2), 16)
    src = (decomp / "src" / module / f"{module}_set.cpp").read_text()
    types = {}
    for block in re.split(r"\n\s*case\s+", src)[1:]:
        numbers = re.match(r"(\d+):", block)
        if not numbers:
            continue
        body = block.split("break;")[0]
        types[int(numbers.group(1))] = [(int(slot), name) for slot, name in
                                         re.findall(r"w->mot\[(\d+)\]\s*=\s*ARC\((\w+)\)", body)]
    return types, names


def offset_for(tags, wanted):
    """the one shift that puts every (GameCube number, kind) on a PS2 entry of that kind"""
    fits = [s for s in range(-32, 33) if all(0 <= n + s < len(tags) and tags[n + s] == kind for n, kind in wanted)]
    if len(fits) != 1:
        raise SystemExit(f"{len(fits)} offsets fit: {fits}")
    return fits[0]


def main(argv):
    if len(argv) != 4:
        print(__doc__)
        return 1
    iso, decomp, out = argv[1], Path(argv[2]), argv[3]
    d = discmod.Disc(iso)
    entry = next(e for path, e in d.walk() if path == "/DATA/BIO4DAT.AFS")
    members = archive.Node(d, entry["lba"] * 2048, entry["size"], "BIO4DAT.AFS").members()
    catalog = {}
    for set_file in sorted(decomp.glob("src/em*/em*_set.cpp")):
        module = set_file.parent.name
        packs = [node for name, node in members if name == f"{module}.dat" and node.size]
        if not packs:
            print(f"{module}: no {module}.dat on this disc")
            continue
        data = packs[0].read()
        tags = pack_tags(data)
        types, names = decomp_types(decomp, module)
        used = {n for entries in types.values() for _, n in entries}
        shift = offset_for(tags, [(names[n], n.split("_")[1]) for n in used if n.split("_")[1] in ("BIN", "TPL")])
        catalog[module] = {"shift": shift, "types": {}}
        for number, entries in types.items():
            by_slot = dict(entries)
            models, seen = [], set()
            for slot, n in entries:
                if "_BIN_" not in n or n in seen:
                    continue
                seen.add(n)
                if slot not in SLOTS:
                    raise SystemExit(f"{module} type {number}: a model in slot {slot}, which em10.cpp doesn't use")
                role, texture_slot, default = SLOTS[slot]
                texture = by_slot.get(texture_slot)
                if texture is None or "_TPL_" not in texture:
                    raise SystemExit(f"{module} type {number}: slot {slot}'s texture slot {texture_slot} holds {texture}")
                if number in NO_HEAD_OR_HANDS and role != "body":
                    default = False
                models.append({"entry": names[n] + shift, "texture": names[texture] + shift, "name": n, "slot": slot,
                               "role": role, "optional": not default})
            catalog[module]["types"][number] = models
        print(f"{module}: shift {shift}, types {sorted(types)}")
    Path(out).write_text(json.dumps(catalog, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
