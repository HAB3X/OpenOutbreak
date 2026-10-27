#!/usr/bin/env python3
"""An RE4 enemy in the place of File 1's zombies: its model on its own RE4 skeleton in the zombies' models (E01_nn.NBD) and
RE4's motions in the zombies' motion banks (e01_nnn.bin), as one patch (a second --patch for the game).

    re4_as_enemy.py RE4_ISO WHICH OUT.patch [PACK]   WHICH a type as re4_enemies.json names it (em10:0, the village Ganado)
                                                     or a look of re4_costumes.py (salvador: Dr Salvador and his chainsaw);
                                                     PACK a folder for the RE4 pack's runtime (src/re4_enemies.h): its
                                                     skeleton, the model's nodes' bones and its module's motions

Each zombie action's motion pair gets the RE4 motion of its kind (ACTIONS below), stretched to the pair's own length (the
game times its actions by them), in whole-number keys where they fit; the RE4 skeleton's upper body motion is cut to 13
tracks, an Outbreak enemy's. A model is used where it fits its member (49 of the 64 zombie models for the village Ganado),
its textures halved till they fit the one page a zombie has (the game keeps room for no more). A bank whose motions don't
fit keeps the zombie's own, which the RE4 skeleton plays too.

Checked in File 1's bar (Outbreak): the Ganados come in, walk at the player, grab and bite, are knocked down and get up,
textured, the game running on.
"""
import json
import re
import struct
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "ps2-native-runtime" / "tools"))
import bh_archive as archive  # noqa: E402
import bh_motion  # noqa: E402
import bh_nbd  # noqa: E402
from bh_patchfile import write_patch  # noqa: E402
import outbreak_character  # noqa: E402
import outbreak_enemy  # noqa: E402
import re4_bin  # noqa: E402
import re4_enemies  # noqa: E402
import re4_costumes  # noqa: E402
import re4_catalog  # noqa: E402
import re4_motion  # noqa: E402

# RE4's em10.dat motions (PS2 entries), named by the decomp's em10.cpp routines that set them (reference only), each looked
# at: the idle, the walk, Catch (the grab), Dm_Small, Dm_Blow (knocked back onto the floor), Die_Down, DownWake
IDLE, WALK, GRAB, HIT, BLOW, DIE_DOWN, WAKE = 1, 4, 130, 34, 55, 103, 105
# The zombie's motions (table * 100 + pair) its actions use, seen in the bar (bh_motion's docstring): walking 110,
# standing 101, a lunge 113, coming in 411, hit 301, knocked back 319, lying 342, waiting 506, getting up 140
ACTIONS = {110: WALK, 101: IDLE, 113: GRAB, 411: WALK, 301: HIT, 319: BLOW, 342: DIE_DOWN, 506: IDLE, 140: WAKE}


def re4_motion_for(motion_id):
    """the RE4 motion for a zombie motion: the seen ones as ACTIONS; the others by their table (1 standing and moving,
    3 hit and down, 4 coming in and grabbing, 5 waiting)"""
    if motion_id in ACTIONS:
        return ACTIONS[motion_id]
    table, pair = divmod(motion_id, 100)
    if table == 1:
        return WAKE if 40 <= pair < 50 else WALK if 10 <= pair < 40 else IDLE
    if table == 3:
        return HIT if pair < 27 else DIE_DOWN
    if table == 4:
        return GRAB if pair < 50 else IDLE
    return IDLE


def write_pack(folder, bones, layout, module_data, entries, weapon=None):
    """The runtime's pack of this enemy: bones.txt (a line a bone: its parent and rest offset, millimetres), nodes.txt (a line
    a model node: its RE4 bone, -1 none, -2 the hips' place; then its parent node) and motions/NNN.fcv (each FCV of the module,
    by its entry)"""
    folder = Path(folder)
    (folder / "motions").mkdir(parents=True, exist_ok=True)
    # weapon.txt: what it holds (em10's Wep_type), on which bone, moved and turned (re4_costumes.WEAPONS)
    if weapon:
        (folder / "weapon.txt").write_text(" ".join(repr(v) for v in (weapon["wep_type"], weapon["bone"], *weapon["offset"],
                                                                        *weapon["ang"])) + "\n")
    elif (folder / "weapon.txt").exists():
        (folder / "weapon.txt").unlink()
    (folder / "bones.txt").write_text("".join(f"{b[1]} {b[2][0]!r} {b[2][1]!r} {b[2][2]!r}\n" for b in bones))
    (folder / "nodes.txt").write_text("".join(f"{-1 if bone is None else -2 if bone == 'hips' else bone} {parent}\n"
                                              for bone, parent, _ in layout))
    tags = re4_catalog.pack_tags(module_data)
    fcvs = [i for i, tag in enumerate(tags) if tag == "FCV"]
    for i, tag in enumerate(tags):
        if tag in ("FCV", "SEQ"):
            (folder / "motions" / f"{i:03d}.{tag.lower()}").write_bytes(entries[i])
    return len(fcvs)


def main(argv):
    if len(argv) not in (4, 5):
        print(__doc__)
        return 1
    iso, which, out = argv[1:4]
    catalog = json.loads((Path(__file__).parent / "re4_enemies.json").read_text())
    look = re4_costumes.LOOKS.get(which)
    module, number = look["type"] if look else which.split(":")
    roles = look["roles"] if look else None
    models = [m for m in catalog[module]["types"][number] if (m["role"] in roles if roles else not m["optional"])]
    packs = re4_enemies.Packs(iso)
    entries = packs.entries(f"{module}.dat")
    body = next(m["entry"] for m in models if m["role"] == "body")
    bones = re4_bin.read(entries[body])[0][:34]
    layout = outbreak_enemy.nodes(bones)
    chunk = outbreak_enemy.skeleton_chunk(layout, bones)
    parts = [([tuple(np.array(p) / 10) for p in positions], normals, uvs, strips, image, None,
              [outbreak_enemy.weights(layout, w) for w in weights])
             for positions, normals, uvs, strips, image, weights in re4_enemies.by_texture(packs, module, models, with_weights=True)]
    if look and look.get("weapon"):
        # the weapon as the look holds it (re4_costumes: em10.cpp's grip), hanging whole on the node of its hand bone
        weapon = re4_costumes.WEAPONS[look["weapon"]]
        shift = catalog[module]["shift"]
        hand = [(weapon["bone"], 1.0)]
        for positions, normals, uvs, strips, image, _ in re4_enemies.held(packs, module, weapon["model"] + shift,
                                                                          weapon["texture"] + shift, body, weapon["bone"],
                                                                          weapon["offset"], weapon["ang"]):
            parts.append(([tuple(np.array(p) / 10) for p in positions], normals, uvs, strips, image, None,
                          [outbreak_enemy.weights(layout, hand)] * len(positions)))
    motions = packs.entries("em10.dat")       # the Ganados' motions are em10's
    if len(argv) == 5:
        data = next(node for name, node in packs.members if name == "em10.dat" and node.size).read()
        weapon = re4_costumes.WEAPONS[look["weapon"]] if look and look.get("weapon") else None
        print(f"{write_pack(Path(argv[4]) / 'em10', bones, layout, data, motions, weapon)} motions -> {argv[4]}/em10")
        # its sounds: the Ganado's own bank and the village room's that has the chainsaw's (src/re4_enemies.cpp's Sound)
        import re4_sound
        re4_sound.write_pack(packs, argv[4], ["em10.snd", "r101.snd"])

    baked = {}

    def pair_for(fcv, length):
        key = (fcv, max(30, int(round(length / 60)) * 60))     # lengths shared by sixties: the banks can't grow
        if key not in baked:
            baked[key] = outbreak_enemy.motions(layout, bones, re4_motion.Motion(motions[fcv]), step=3, length=key[1],
                                                whole=True, upper_tracks=13)
        return baked[key]

    patches, models_used, banks_used = [], 0, 0
    for name, node in archive.Archive("file1").open("/NETBIO00.DAT/romdata.afs").members():
        if re.match(r"(?i)^E01_\d+\.NBD$", name):
            template = node.read()
            pages = {c[0]: c for c in bh_nbd.chunks(template)}["TEX"][3]
            data = outbreak_character.build(template, parts, skeleton=chunk, pages=pages)
            if len(data) <= node.size:
                patches.append((node.offset, data, 0))
                models_used += 1
        elif re.match(r"(?i)^e01_\d+\.bin$", name):
            data = node.read()
            replace = {}
            for table, (at, count) in enumerate(bh_motion.tables(data)):
                if table == 0:
                    continue
                offsets = struct.unpack_from(f"<{count}i", data, at)
                for pair in range(count // 2):
                    lower, upper = offsets[2 * pair], offsets[2 * pair + 1]
                    if lower == -1 or upper == -1:
                        continue
                    old_lower, old_upper = bh_motion.Motion(data, lower), bh_motion.Motion(data, upper)
                    if len(old_lower.tracks) != 10 or len(old_upper.tracks) not in (12, 13):
                        continue
                    replace[lower], replace[upper] = pair_for(re4_motion_for(table * 100 + pair),
                                                              max(old_lower.last, old_upper.last))
            try:
                patches.append((node.offset, bh_motion.rebuilt(data, replace), 0))
                banks_used += 1
            except ValueError as e:
                print(f"{name}: keeps the zombie's motions ({e})")
    write_patch(out, patches)
    print(f"{models_used} zombie models and {banks_used} banks -> {out} ({len(baked)} RE4 motions baked)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
