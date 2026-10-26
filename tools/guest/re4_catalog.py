#!/usr/bin/env python3
"""Resident Evil 4 enemy catalog: which entries of an enemy pack (BIO4DAT.AFS's emNN.dat) make each model type.

    re4_catalog.py RE4_ISO DECOMP_DIR OUT.json

The GameCube debug build's decompilation (DECOMP_DIR, read as reference: src/emNN/emNN_set.cpp's per-type motion tables
and include/arc/emNN.h's entry numbers) names the entries; the PS2 pack has the same entries in the same order, numbered
lower by a constant per pack, found here by checking that every model and texture the tables name is a BIN or TPL in the
PS2 pack at that offset (an error if no single offset fits). A type's models are its table's BINs (those in slots from 21
on optional); each is textured by the TPL right after it in the pack, else by the type's first TPL.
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
            first_tpl = next((names[n] + shift for _, n in entries if "_TPL_" in n), None)
            models, seen = [], set()
            for slot, n in entries:
                if "_BIN_" not in n or n in seen:
                    continue
                seen.add(n)
                i = names[n] + shift
                texture = i + 1 if i + 1 < len(tags) and tags[i + 1] == "TPL" else first_tpl
                # slots 0-20 are the body, head, hands and clothes it's built of; from 21 on, models it takes on as it
                # needs them (the sack over a villager's head, weapons): left off the default look
                models.append({"entry": i, "texture": texture, "name": n, "slot": slot, "optional": slot >= 21})
            catalog[module]["types"][number] = models
        print(f"{module}: shift {shift}, types {sorted(types)}")
    Path(out).write_text(json.dumps(catalog, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
