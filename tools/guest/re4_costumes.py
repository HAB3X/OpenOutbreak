#!/usr/bin/env python3
"""Every type of the catalog's RE4 enemies, and the named looks below, as Outbreak costume models (.nbd) on a costume's
skeleton.

    re4_costumes.py RE4_ISO CATALOG.json GAME COSTUME OUT_DIR [WHICH ...]

COSTUME is the costume of GAME's romdata.afs to build on ("P00_00.nbd", Kevin's); WHICH picks types ("em10:0"), looks
("salvador") or player looks ("leon"), every type and enemy look when none. Each is a character mod for the launcher: a folder in OUT_DIR ("RE4 em10 type 0",
"RE4 Dr Salvador (chainsaw)") holding the model named as the costume it replaces (the launcher takes the costume from the
name). A type is drawn as RE4 draws it by default (the catalog's models that aren't optional). The model is stood up to
the costume's height and feet (the costume's skeleton is what the game animates); a line each says whether it fits the
costume's room on the disc (bh_character_patch.py leaves out a bigger one).
"""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import bh_archive as archive  # noqa: E402
import bh_nbd  # noqa: E402
import outbreak_character  # noqa: E402
import re4_enemies  # noqa: E402

# bones of a costume a guest's vertices aren't given to: Kevin's 23-26, small bones at the face (eyes and mouth) that
# Kevin's own face moves on, which would pull a guest's face about
FACE_BONES = {name: (23, 24, 25, 26) for name in ("P00_00.nbd", "P00_01.nbd", "EP00_00.nbd", "EP00_01.nbd")}   # one skeleton

# Weapons as the decomp's em10.cpp gives them (numbers the decomp's, the catalog's shift puts them in the PS2 pack):
# em10MakeWeapon takes each one's model and texture from the module's weapon table (em10_set.cpp's Em10WeaponSet: mot[41..72],
# the village module's entries), the dynamite from the archive itself (0xA2, 0xA3); em10WeaponSet puts it on part 0xA (the
# right hand; 0x10 for a left-handed Ganado, which none of these is made) moved and turned by its type's offset and angle.
# Each was drawn from em10.dat and looked at (a pitchfork, a hatchet, a sickle, a bucket, a torch, a stick of dynamite).
_GRIP = {"offset": (-313.85, -21.2, 102.21), "ang": (0.0, -1.0402162, 0.0)}     # em10WeaponSet's types 2, 3, 7, 9 (and 0xA..)
WEAPONS = {
    "chainsaw": {"model": 0x104, "texture": 0x105, "bone": 0xA, "wep_type": 4,   # 0x104 the real saw: only type 4 gets it
                 "offset": (-304.24, -17.86, -57.43), "ang": (1.4835298, 0.0, -1.5707964)},
    "pitchfork": {"model": 0x254, "texture": 0x255, "bone": 0xA, "wep_type": 1,  # mot[41], mot[42] (the decomp's "hoe")
                  "offset": (-843.58, 5.81, 866.87), "ang": (0.0, -0.7166758, 0.0)},
    "hatchet": {"model": 0x26C, "texture": 0x26D, "bone": 0xA, "wep_type": 2, **_GRIP},     # mot[65], mot[66]
    "sickle": {"model": 0x26A, "texture": 0x26B, "bone": 0xA, "wep_type": 3, **_GRIP},      # mot[63], mot[64]
    "bucket": {"model": 0x256, "texture": 0x257, "bone": 0xA, "wep_type": 5,                # mot[43], mot[44]
               "offset": (-80.0, -35.0, -10.0), "ang": (0.0, -2.0943952, 0.0)},
    "torch": {"model": 0x270, "texture": 0x271, "bone": 0xA, "wep_type": 7, **_GRIP},       # mot[71], mot[72]
    "dynamite": {"model": 0xA2, "texture": 0xA3, "bone": 0xA, "wep_type": 9, **_GRIP},     # the archive's own
}
# A weapon out of the hand (thrown, dropped) is drawn by the runtime from the pack's em10/weapons.efm (re4_as_enemy), its model
# id there WEAPON_MODEL_BASE + its wep_type (src/re4_thrown.cpp reads the same)
WEAPON_MODEL_BASE = 0x1000

# Looks that aren't a type's default: Dr Salvador is em10's type 4 with the sack (em10SackSet puts it on a chainsaw Ganado
# and hides his head) and the chainsaw; the village Ganado (type 0, its default models) with each of the village's weapons, and
# carrying a Plaga (em->flag 0x100000: em25 out of its neck when it's killed, half the time)
LOOKS = {
    "salvador": {"name": "Dr Salvador (chainsaw)", "type": ("em10", "4"),
                 "roles": ("body", "sack", "right hand", "left hand"), "weapon": "chainsaw"},
    **{f"villager-{weapon}": {"name": f"Villager with {article} {weapon}", "type": ("em10", "0"), "roles": None, "weapon": weapon}
       for weapon, article in (("pitchfork", "a"), ("hatchet", "a"), ("sickle", "a"), ("bucket", "a"), ("torch", "a"),
                               ("dynamite", "some"))},
    "villager-plaga": {"name": "Villager with a Plaga", "type": ("em10", "0"), "roles": None, "parasite": "em25"},
}


# RE4's player characters as costumes: models of a player pack (pl00.dat Leon's) named by entry, each with its TPL. Not
# enemies, so not in LOOKS (whose looks are the Studio's enemy bodies too). Leon's village look, each drawn from pl00.dat
# and looked at: his body (entry 0, 123 bones, with TPL 1), his head (2), face (4) and hair (5) with TPL 3, and the leather
# jacket (6, TPL 1); 7-10 and 12 are the stump, a wound decal, a dark head piece and a bullet, not worn
PLAYER_LOOKS = {
    "leon": {"name": "Leon S. Kennedy", "pack": "pl00",
             "models": [{"entry": 0, "texture": 1}, {"entry": 2, "texture": 3}, {"entry": 4, "texture": 3},
                        {"entry": 5, "texture": 3}, {"entry": 6, "texture": 1}]},
    # without the jacket (RE4's later look: the black top and holster harness): what fits a smaller costume slot, Kevin's
    # second (P00_01.nbd, 293,440 bytes; with the jacket 350,016, its geometry, not its textures, the excess)
    "leon-nojacket": {"name": "Leon S. Kennedy (no jacket)", "pack": "pl00",
                      "models": [{"entry": 0, "texture": 1}, {"entry": 2, "texture": 3}, {"entry": 4, "texture": 3},
                                 {"entry": 5, "texture": 3}]},
}


def stood(parts, template):
    """`parts` scaled and moved to stand as the template's model does: the same height, the feet as low"""
    chunks = {c[0]: c for c in bh_nbd.chunks(template)}
    _, at, size, _ = chunks["AMO"]
    heights = [p[1] for m in bh_nbd.meshes(template, at, size) for p in m.positions]
    guest = [p[1] for positions, *_ in parts for p in positions]
    scale = (max(heights) - min(heights)) / (max(guest) - min(guest))
    lift = min(heights) - min(guest) * scale
    move = lambda p: (p[0] * scale, p[1] * scale + lift, p[2] * scale)
    return [([move(p) for p in positions], normals, uvs, strips, image, None if grip is None else move(grip))
            for positions, normals, uvs, strips, image, grip in parts]


def type_parts(packs, catalog, module, number, roles=None):
    """the type's parts (no grips): its default models, or those of the given roles"""
    models = [m for m in catalog[module]["types"][number] if (m["role"] in roles if roles else not m["optional"])]
    return [(*part, None) for part in re4_enemies.by_texture(packs, module, models)]


def look_parts(packs, catalog, look):
    module, number = look["type"]
    parts = type_parts(packs, catalog, module, number, look["roles"])
    if look.get("weapon"):
        weapon, shift = WEAPONS[look["weapon"]], catalog[module]["shift"]
        body = next(m["entry"] for m in catalog[module]["types"][number] if m["role"] == "body")
        parts += re4_enemies.held(packs, module, weapon["model"] + shift, weapon["texture"] + shift, body, weapon["bone"],
                                  weapon["offset"], weapon["ang"])
    return parts


def player_parts(packs, look):
    """a player look's parts (no grips), a texture each"""
    return [(*part, None) for part in re4_enemies.by_texture(packs, look["pack"], look["models"])]


def main(argv):
    if len(argv) < 6:
        print(__doc__)
        return 1
    iso, catalog_path, game, costume, out = argv[1:6]
    catalog = json.loads(Path(catalog_path).read_text())
    chosen = argv[6:] or [f"{m}:{n}" for m, info in catalog.items() for n in info["types"]] + list(LOOKS)
    node = next(n for name, n in archive.Archive(game).open("/NETBIO00.DAT/romdata.afs").members() if name == costume)
    template = node.read()
    packs = re4_enemies.Packs(iso)
    Path(out).mkdir(parents=True, exist_ok=True)
    fits = built = 0
    for which in chosen:
        if which in LOOKS:
            parts, title = look_parts(packs, catalog, LOOKS[which]), f"RE4 {LOOKS[which]['name']}"
        elif which in PLAYER_LOOKS:
            parts, title = player_parts(packs, PLAYER_LOOKS[which]), f"RE4 {PLAYER_LOOKS[which]['name']}"
        else:
            module, number = which.split(":")
            parts, title = type_parts(packs, catalog, module, number), f"RE4 {module} type {number}"
        if not parts:
            print(f"{which} has no models of its own pack, left out")
            continue
        data = outbreak_character.build(template, stood(parts, template), skip_bones=FACE_BONES.get(costume, ()))
        folder = Path(out, title)
        folder.mkdir(exist_ok=True)
        (folder / costume).write_bytes(data)
        built += 1
        fits += len(data) <= node.size
        print(f"{which} {len(parts)} textures, {len(data)} bytes"
              + ("" if len(data) <= node.size else f": bigger than {costume}'s {node.size}"))
    print(f"{fits} of the {built} built fit {costume}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
