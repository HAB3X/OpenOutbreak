#!/usr/bin/env python3
"""An RE4 enemy in the place of File 1's zombies: its model on its own RE4 skeleton in the zombies' models (E01_nn.NBD) and
RE4's motions in the zombies' motion banks (e01_nnn.bin), as one patch (a second --patch for the game).

    re4_as_enemy.py RE4_ISO WHICH OUT.patch [PACK]   WHICH a type as re4_enemies.json names it (em10:0, the village Ganado)
                                                     or a look of re4_costumes.py (salvador: Dr Salvador and his chainsaw);
                                                     PACK a folder for the RE4 pack's runtime (src/re4_enemies.h): em10
                                                     type 0's skeleton (PACK_TYPE, every body's), the nodes' bones and
                                                     em10's motions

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
import re4_sound  # noqa: E402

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


def weapon_words(weapon):
    """A weapon of re4_costumes.WEAPONS as the runtime reads it (weapon.txt, a brains.txt line's "weapon ..."): what it is
    (em10's Wep_type), on which bone, moved and turned"""
    return " ".join(repr(v) for v in (weapon["wep_type"], weapon["bone"], *weapon["offset"], *weapon["ang"]))


def write_pack(folder, bones, layout, module_data, entries, weapon=None):
    """The runtime's pack of this enemy: bones.txt (a line a bone: its parent and rest offset, millimetres), nodes.txt (a line
    a model node: its RE4 bone, -1 none, -2 the hips' place, -3 the weapon in hand; then its parent node; then, for a set's
    copy of a bone (outbreak_enemy.SetBone), its set) and motions/NNN.fcv (each FCV of the module, by its entry)"""
    folder = Path(folder)
    (folder / "motions").mkdir(parents=True, exist_ok=True)
    # weapon.txt: what it holds
    if weapon:
        (folder / "weapon.txt").write_text(weapon_words(weapon) + "\n")
    elif (folder / "weapon.txt").exists():
        (folder / "weapon.txt").unlink()
    (folder / "bones.txt").write_text("".join(f"{b[1]} {b[2][0]!r} {b[2][1]!r} {b[2][2]!r}\n" for b in bones))
    code = {None: -1, "hips": -2, "weapon": -3}
    (folder / "nodes.txt").write_text("".join(f"{bone.bone} {parent} {bone.set}\n" if isinstance(bone, outbreak_enemy.SetBone)
                                              else f"{code.get(bone, bone)} {parent}\n" for bone, parent, _ in layout))
    tags = re4_catalog.pack_tags(module_data)
    fcvs = [i for i, tag in enumerate(tags) if tag == "FCV"]
    for i, tag in enumerate(tags):
        if tag in ("FCV", "SEQ"):
            (folder / "motions" / f"{i:03d}.{tag.lower()}").write_bytes(entries[i])
    return len(fcvs)


def enemy_nodes(bones):
    """An RE4 body's model nodes: outbreak_enemy's layout, then one for the weapon in hand (on the right hand's node, part 0xA
    as em10WeaponSet hangs every village weapon), which the runtime shows, or hides once the weapon is out of the hand"""
    layout = outbreak_enemy.nodes(bones)
    hand = next(i for i, (bone, _, _) in enumerate(layout) if bone == WEAPON_HAND)
    return layout + [("weapon", hand, 2)]


WEAPON_HAND = 0xA


def weapons_written(packs, folder):
    """em10/weapons.efm in the pack `folder`: every weapon of re4_costumes.WEAPONS (re4_effects.models_bytes), its id
    WEAPON_MODEL_BASE + its wep_type, for the runtime to draw one out of the hand"""
    import re4_effects

    entries = packs.entries("em10.dat")
    shift = catalogue()["em10"]["shift"]
    models = [(re4_costumes.WEAPON_MODEL_BASE + w["wep_type"], entries[w["model"] + shift], entries[w["texture"] + shift])
              for w in re4_costumes.WEAPONS.values()]
    (Path(folder) / "em10" / "weapons.efm").write_bytes(re4_effects.models_bytes(models, rigid=True))
    return len(models)


# The Ganados' modules (re4_enemies.json's: em10-em20, every area's Ganados): their bodies are run by em10's brain and posed by
# em10's pack, whose skeleton and motions are the village Ganado's (type 0). Every type of the catalogue shares em10's first 34
# bones' parents, their rest places within 26.3 mm (measured over all 70 types)
PACK_TYPE = ("em10", "0")
GANADO_MODULES = ("em10", "em11", "em12", "em13", "em14", "em15", "em16", "em17", "em19", "em1a", "em1b", "em1c", "em1d", "em1e",
                  "em1f", "em20")
# Every other module's pack: its skeleton's type, and its model nodes' layout (a function of its bones, as enemy_nodes is the
# Ganados'); a module ported adds both (docs/research/re4-enemy-roster.md)
def bone_nodes(bones):
    """a layout of a skeleton without a body model of its own (its pack's nodes.txt): two roots, then a node a bone"""
    return [(None, -1, 0), (None, 0, 0)] + [(i, 1 if parent < 0 else parent + 2, 2) for i, (_, parent, _) in enumerate(bones)]


# em22, the Colmillos (its body 0x004, PS2 entry 0: 42 bones, +z forward): built into an Outbreak zombie's model, its bones in
# the zombie's 22 nodes where they do the same (Outbreak's hit spheres sit on nodes 21, the head, 10 and 3): the hind legs (its
# 22-24 and 18-20, under 17, as a Ganado's legs) in nodes 4-9, the body (1) and chest (2) in 10 and 11, the front legs (13-16
# on +x, 9-12 on -x) in 12-19, the neck (3) and head (5) in 20 and 21; every other bone a node after those (group 2)
DOG_LAYOUT = [(None, -1), (None, 0), ("hips", 1), (17, 2),
              (22, 3), (23, 4), (24, 5), (18, 3), (19, 7), (20, 8),
              (1, 2), (2, 10), (13, 11), (14, 12), (15, 13), (16, 14), (9, 11), (10, 16), (11, 17), (12, 18), (3, 11), (5, 20)]


# its other bones that carry vertices (each a node under its nearest laid out parent), but for its back plates (31-34: em22OpenBack
# opens them for the parasites, which aren't drawn yet), weighted to their parents: a mesh is drawn from at most 32 nodes' matrices
# (the game's own models use up to 32, E07_00's; the dog's whole body needs 34, and with them it wasn't drawn at all), and without
# them it uses 30
DOG_EXTRA = [4, 6, 7, 8, 21, 25, 26, 27, 28, 29, 30]


def dog_nodes(bones):
    """[(RE4 bone or None or "hips", parent node, motion group)] of em22's skeleton: DOG_LAYOUT, then DOG_EXTRA"""
    out = [(bone, parent, 0 if i < 10 else 1) for i, (bone, parent) in enumerate(DOG_LAYOUT)]
    node_of = {bone: i for i, (bone, _, _) in enumerate(out) if isinstance(bone, int)}
    for bone in DOG_EXTRA:
        parent = bones[bone][1]
        while parent >= 0 and parent not in node_of:
            parent = bones[parent][1]
        node_of[bone] = len(out)
        out.append((bone, node_of[parent] if parent >= 0 else 2, 2))
    return out


def pinned_nodes(bones, pins, sets=(), keep=None):
    """[(node key, parent node, motion group)] of a small skeleton built into a zombie's model: two roots and the hips' place
    (node 2, standing for bone 0, which no vertex hangs on), the bones of `pins` {node: bone} at those nodes (the zombie's hit
    spheres sit on nodes 21, the head, and 10, the body: Enemy::HitSpheres), every other bone at the first free node after its
    parent's, nodes left free up to 21 empty; then each (set, [bones]) of `sets` as copies of those bones (outbreak_enemy.SetBone)
    under their nearest copied or plain parent. With `keep` (bone numbers), only those bones and their parents are laid out (a
    bone no vertex hangs on, nor on any under it, needs no node)"""
    if keep is not None:
        kept = set()
        for bone in keep:
            while bone > 0 and bone not in kept:
                kept.add(bone)
                bone = bones[bone][1]
    keys = {0: None, 1: None, 2: "hips"}
    node_of = {0: 2}
    for node, bone in pins.items():
        keys[node] = bone
        node_of[bone] = node
    for bone in range(1, len(bones)):
        if bone in node_of or (keep is not None and bone not in kept):
            continue
        parent = node_of[bones[bone][1]]
        node = next(n for n in range(parent + 1, 1000) if n not in keys)
        keys[node] = bone
        node_of[bone] = node
    for node, bone in pins.items():
        if node_of[bones[bone][1]] >= node:
            raise ValueError(f"bone {bone} pinned at node {node}, before its parent's node {node_of[bones[bone][1]]}")
    count = max(max(keys) + 1, 22)
    layout = []
    for node in range(count):
        key = keys.get(node)
        parent = -1 if node == 0 else 0 if node == 1 else 1 if not isinstance(key, int) else node_of[bones[key][1]]
        layout.append((key, parent, 0 if node < outbreak_enemy.LOWER else 1 if node < 22 else 2))
    for number, copied in sets:
        copy_of = {}
        for bone in copied:
            parent = bones[bone][1]
            copy_of[bone] = len(layout)
            layout.append((outbreak_enemy.SetBone(bone, number), copy_of.get(parent, node_of[parent]), 2))
    return layout


# em23, the crow (its body 0x005, PS2 entry 1: 24 bones; its wings two models of their own, entry 3 folded and entry 2 spread,
# on the body's wing bones: em23SetWing shows one): the body (1) on node 10, the neck (2) on 21; the folded wings' bones a set
# (1), the spread wings' another (2)
CROW_PINS = {10: 1, 21: 2}
CROW_SETS = ((1, (6, 7, 10, 11)), (2, (6, 7, 8, 9, 10, 11, 12, 13)))


def crow_nodes(bones):
    return pinned_nodes(bones, CROW_PINS, CROW_SETS)


# em29, the bats (their body 0x004, PS2 entry 0: 12 bones): the body (1) on node 10, the head (2) on 21
BAT_PINS = {10: 1, 21: 2}


def bat_nodes(bones):
    return pinned_nodes(bones, BAT_PINS)


# em24, the snake (its body 0x005, PS2 entry 1: 15 bones, two chains from 0: 1-5 to the head, 6-14 to the tail): the head (5)
# on node 21, the middle (7) on 10
SNAKE_PINS = {10: 7, 21: 5}


# em36, the Regenerador (types 0 and 1: its body 0x004, PS2 entry 0) and the Iron Maiden (types 2 and 3: 0x015, entry 17). Both on
# the Iron Maiden's skeleton (60 bones, two unused records past them), whose first 46 are the Regenerador's own and whose 46-59 are
# its spines (em36_spine_parts, grown by its brain: BoneScale): the chest (2) on node 10, the head (4) on 21. Their limbs are
# models of their own that em36PartsSet swaps, each whole or as its stump (the Regenerador's entries 1-14, the Iron Maiden's 18-31:
# the catalogue's sets 1-14 either way; set 2n+1 limb n whole, 2n+2 its stump: the torso, head, right and left arm, right and left
# leg, and the body over the core, whose second is the death's): each set copies the bones either type's model hangs on (read off
# their vertices' weights), so the runtime shows one of each pair (re4_regenerador.h's SetShown). The body builds as meshes of 32
# matrices or fewer (outbreak_character.PALETTE_MOST)
REGEN_PINS = {10: 2, 21: 4}
REGEN_SETS = ((1, (1, 2, 17, 30, 31, 45, 46, 59)), (2, (1, 2, 17, 30, 31)), (3, (4, 39, 40, 43, 44, 47)), (4, (4, 39, 40, 43, 44)),
              (5, (7, 8, 9, 10, 32, 33, 34, 50, 51)), (6, (6, 7, 8)), (7, (12, 13, 14, 15, 16, 35, 36, 37, 52, 53, 54)),
              (8, (12, 13, 14, 27)), (9, (18, 19, 20, 21, 28, 55, 56)), (10, (17, 18, 28)), (11, (22, 23, 24, 25, 29, 57, 58)),
              (12, (22, 29)),
              (13, (1, 2, 3, 4, 5, 6, 7, 8, 11, 12, 13, 17, 26, 27, 30, 31, 38, 40, 41, 42, 43, 44, 46, 47, 48, 49, 52)),
              (14, (1, 17, 30)))


def _descends(bones, bone, ancestor):
    """whether `bone` is under `ancestor` in the skeleton"""
    while bone >= 0:
        bone = bones[bone][1]
        if bone == ancestor:
            return True
    return False


# the bones its two cores (entries 0 and 17) hang on
REGEN_CORE = (1, 17, 18, 22, 23, 28, 29, 30, 59)


def regen_nodes(bones):
    """em36's layout in 128 nodes or fewer (a model drawn from more overran the PS2's 16 KB scratchpad: the game's draw touched
    0x70004000 with 164): a bone only one set's model hangs on is that set's own node in place of a copy, and the plain nodes past
    the zombie's 22 that no model hangs on (their bones each a set's copy) are left out, their children on their parents"""
    count = {}
    for _, copied in REGEN_SETS:
        for bone in copied:
            count[bone] = count.get(bone, 0) + 1
    users = {bone: number for number, copied in REGEN_SETS for bone in copied if count[bone] == 1 and bone not in REGEN_CORE}

    def under(bone):
        return [b for b in range(len(bones)) if b != bone and _descends(bones, b, bone)]

    # (only where everything under the bone is that set's own too, or no model's: a set hidden shrinks its node's whole subtree)
    used = set(REGEN_CORE) | set(count)
    own = {bone: number for bone, number in users.items()
           if all(users.get(b) == number or b not in used for b in under(bone))}
    layout = pinned_nodes(bones, REGEN_PINS, tuple((n, tuple(b for b in copied if b not in own)) for n, copied in REGEN_SETS))
    layout = [(outbreak_enemy.SetBone(key, own[key]) if isinstance(key, int) and key in own else key, parent, group)
              for key, parent, group in layout]
    keep = [i < 22 or not isinstance(key, int) or key in REGEN_CORE for i, (key, _, _) in enumerate(layout)]
    index, out = {}, []
    for i, (key, parent, group) in enumerate(layout):
        if not keep[i]:
            continue
        while parent >= 0 and not keep[parent]:
            parent = layout[parent][1]
        index[i] = len(out)
        out.append((key, index[parent] if parent >= 0 else -1, group))
    return out


def snake_nodes(bones):
    return pinned_nodes(bones, SNAKE_PINS)


# RE4's breakable boxes (cEmBox, game/embox.cpp; EtcModel.cpp's Et01, Et02, Et11 and Et1e make them): enemies in RE4 as here,
# each etc id a module of its own (src/re4_enemies.cpp makes re4::Box of it) whose body is the room object's model
# (re4_objects.json's), its pack's sound the player's bank (pl00.snd: block 1, the breaking). Their one bone at the foot gets two
# of no vertices, at half and at 0.85 of the box's height, on nodes 10 and 21 for the zombie's hit spheres to sit on the box;
# its vertices hang on the first of them (a box doesn't move: the same as its foot's)
ETC_BOXES = {"et01": "et0100.bin", "et02": "et0200.bin", "et11": "et1100.bin", "et1e": "et1e00.bin"}
BOX_PINS = {10: 1, 21: 2}


def _box_item(module):
    items = json.loads((Path(__file__).parent / "re4_objects.json").read_text())
    return next(i for i in items if i.get("bin") == ETC_BOXES[module])


def box_skeleton(module):
    """(bones, layout) of a box module: its foot (bone 0) and the two hit bones over it"""
    height = _box_item(module)["size_mm"][1]
    bones = [(0, -1, (0.0, 0.0, 0.0)), (1, 0, (0.0, height * 0.5, 0.0)), (2, 0, (0.0, height * 0.85, 0.0))]
    return bones, pinned_nodes(bones, BOX_PINS)


def _unrepeated(uvs, image):
    """(uvs, image) of a texture its coordinates repeat (a barrel's goes round it twice: u -0.96 to 0.99): the picture tiled as
    many times as they span each way and the coordinates brought into it, as an enemy model's textures don't repeat"""
    import math

    from PIL import Image

    spans = []
    for k in (0, 1):
        lo, hi = math.floor(min(uv[k] for uv in uvs)), math.ceil(max(uv[k] for uv in uvs))
        spans.append((lo, max(hi - lo, 1)))
    (ulo, un), (vlo, vn) = spans
    if (ulo, un, vlo, vn) == (0, 1, 0, 1):
        return uvs, image
    tiled = Image.new(image.mode, (image.width * un, image.height * vn))
    for i in range(un):
        for j in range(vn):
            tiled.paste(image, (i * image.width, j * image.height))
    return [((u - ulo) / un, (v - vlo) / vn) for u, v in uvs], tiled


def box_parts(packs, module, layout):
    """outbreak_character.build's parts of a box module's body (re4_objects.model's: RE4's millimetres, its foot at 0), every
    vertex on the box's middle bone, its repeating textures unrepeated"""
    import re4_objects
    weights = outbreak_enemy.weights(layout, [(1, 1.0)])
    parts = []
    for positions, normals, uvs, strips, _, image in re4_objects.model(re4_objects.Rooms(packs), _box_item(module)):
        uvs, image = _unrepeated(uvs, image)
        parts.append(([tuple(np.array(p) / 10) for p in positions], normals, uvs, strips, image, None, [weights] * len(positions)))
    return parts


# em2d, the Novistador (its bodies 0x005 and the flyer's 0x00D, PS2 entries 1 and 9: 91 bones each): the chest (3) on node 10, the
# head (5) on 21; only the bones with vertices in either body and their parents laid out (re4_bin.read's weights: the walker's
# 1-22 and 27-56, the flyer's 1-29 and 37-48; 57-90 carry none in either); its mesh split in meshes of 32 bones' matrices or
# fewer by outbreak_character.build
NOVISTADOR_PINS = {10: 3, 21: 5}
NOVISTADOR_KEEP = tuple(range(1, 57))


def novistador_nodes(bones):
    return pinned_nodes(bones, NOVISTADOR_PINS, keep=NOVISTADOR_KEEP)


# em3c, the Armadura (its bodies 0x005 and 0x009, PS2 entries 1 and 5: 31 bones, the armour; its chainmail 0x007 / 0x00B and its
# weapon 0x00C / 0x00E hang on the same bones by number, em3cModelInit's addModel): the hips (1, YarareInit's part 2) on node 10,
# the head (4, the head hit box's part 5) on 21
ARMADURA_PINS = {10: 1, 21: 4}


def armadura_nodes(bones):
    return pinned_nodes(bones, ARMADURA_PINS)


# em2e, the small spider (its body 0x004, PS2 entry 0: 4 bones, its legs 2 and 3 on its body 1): the body on node 21 (its one
# hit box, YarareInit's part 1, Enemy::HitSpheres 1)
SPIDER_PINS = {21: 1}


def spider_nodes(bones):
    return pinned_nodes(bones, SPIDER_PINS)


# em26, the cow (its body 0x004, PS2 entry 0: 27 bones): its body (YarareInit's part 2, bone 1) on node 10, its head (part 5,
# bone 4) on 21
COW_PINS = {10: 1, 21: 4}


def cow_nodes(bones):
    return pinned_nodes(bones, COW_PINS)


# em25, the Plaga (its body 0x004, PS2 entry 0: 36 bones): drawn by the runtime as RE4's own model (em25/model.efm), not built
# into an Outbreak enemy's model, so its nodes are its bones'
MODULE_TYPES = {"em25": 0, "em22": 0, "em23": 1, "em29": 0, "em24": 1, "em2d": 1, "em3c": 1, "em36": 17, "em2e": 0, "em26": 0}
MODULE_LAYOUTS = {"em25": bone_nodes, "em22": dog_nodes, "em23": crow_nodes, "em29": bat_nodes, "em24": snake_nodes, "em2d": novistador_nodes, "em3c": armadura_nodes, "em36": regen_nodes, "em2e": spider_nodes, "em26": cow_nodes}
# What the Studio's body picker calls a module's bodies ("RE4 emNN type N" for the rest)
MODULE_NAMES = {"em22": "Colmillos", "em23": "Crow", "em29": "Bat", "em24": "Snake", "em2d": "Novistador", "em3c": "Armadura", "em36": "Regenerador", "em2e": "Spider", "em26": "Cow"}
# A type's own name where a module's types differ (em36's spined type, its type 2)
TYPE_NAMES = {"em36:2": "Iron Maiden"}
# Modules whose body the runtime draws itself: the model's PS2 entry and its textures', written as emNN/model.efm with the id
# DRAWN_MODEL_BASE + the module's number (em25's 0x2525: src/re4_enemies.cpp's)
DRAWN_MODELS = {"em25": (0, 1)}
DRAWN_MODEL_BASE = 0x2500
# Objects a module's brain hangs on its body and the runtime draws itself, each a model with its own skeleton and motions (RE4's
# cObj16 heads: em3cSetParasite's parasite and its tentacles): their PS2 entries (each textured by the entry after it), written
# as emNN/objects.efm (each with the id the module's number * 0x100 + its entry), objects.txt ("ENTRY ID" a line) and
# object_ENTRY.txt (its bones as bones.txt has the body's)
DRAWN_OBJECTS = {"em3c": (68, 71, 82)}


def brain_module(module):
    """the module whose brain and pack run a body of `module`: em10's for a Ganado's, else its own"""
    return "em10" if module in GANADO_MODULES else module


def body_module(which):
    """the module of a body (a choices key: "em10:0", a look)"""
    look = re4_costumes.LOOKS.get(which)
    return look["type"][0] if look else which.split(":")[0]


def skeleton(packs, catalog, module, body):
    """(every bone of the body model `body` of `module`, the bones laid out, their nodes' layout)"""
    every = re4_bin.read(packs.entries(f"{module}.dat")[body])[0]
    if module in GANADO_MODULES:
        bones = every[:34]
        return every, bones, enemy_nodes(bones)
    if module not in MODULE_LAYOUTS:
        raise ValueError(f"{module}: no node layout for its bodies yet (re4_as_enemy.MODULE_LAYOUTS)")
    # every body of a module on its pack's skeleton (MODULE_TYPES': its nodes.txt is the runtime's for all of them); em36's
    # Regenerador's 46 bones are the first of the Iron Maiden's 60
    skeleton_entry = MODULE_TYPES.get(module, body)
    if skeleton_entry != body:
        every = re4_bin.read(packs.entries(f"{module}.dat")[skeleton_entry])[0]
    return every, every, MODULE_LAYOUTS[module](every)


def catalogue():
    return json.loads((Path(__file__).parent / "re4_enemies.json").read_text())


def choices(catalog):
    """[{"key", "name"}] of every body there is: each type of the catalogue that has a body ("em10:0"), then each look of
    re4_costumes.py ("salvador")"""
    out = [{"key": f"{module}:{number}", "name": TYPE_NAMES.get(f"{module}:{number}", MODULE_NAMES.get(module, f"RE4 {module} type {number}"))}
           for module, info in catalog.items() for number, models in info["types"].items()
           if any(m["role"] == "body" and not m["optional"] for m in models)]
    out += [{"key": f"{module}:0", "name": _box_item(module)["label"]} for module in ETC_BOXES]
    return out + [{"key": key, "name": look["name"]} for key, look in re4_costumes.LOOKS.items()]


def body_parts(packs, catalog, which):
    """(parts as outbreak_character.build takes them, each with its weights; the AHI chunk of its skeleton) of a body
    (`which` a choices key): its models on its own first 34 bones laid out as an Outbreak enemy's nodes; a bone past
    those (a robe's, a sack's) is weighted to its nearest of them"""
    look = re4_costumes.LOOKS.get(which)
    module, number = look["type"] if look else which.split(":")
    if module in ETC_BOXES:
        bones, layout = box_skeleton(module)
        return box_parts(packs, module, layout), outbreak_enemy.skeleton_chunk(layout, bones)
    roles = look["roles"] if look else None
    models = [m for m in catalog[module]["types"][number] if (m["role"] in roles if roles else not m["optional"])]
    body = next(m["entry"] for m in models if m["role"] == "body")
    every, bones, layout = skeleton(packs, catalog, module, body)
    chunk = outbreak_enemy.skeleton_chunk(layout, bones)

    laid = {bone for bone, _, _ in layout if isinstance(bone, int)}
    copies = {bone for bone, _, _ in layout if isinstance(bone, outbreak_enemy.SetBone)}

    def laid_out(bone, number):
        """the node key of a bone of a model of set `number` (0 none): its set's copy, the bone, or its nearest parent's"""
        while True:
            if outbreak_enemy.SetBone(bone, number) in copies:
                return outbreak_enemy.SetBone(bone, number)
            if bone in laid:
                return bone
            bone = every[bone][1]

    parts = []
    for number in sorted({m.get("set", 0) for m in models}):
        group = [m for m in models if m.get("set", 0) == number]
        parts += [([tuple(np.array(p) / 10) for p in positions], normals, uvs, strips, image, None,
                   [outbreak_enemy.weights(layout, [(laid_out(b, number), w) for b, w in vertex]) for vertex in weights])
                  for positions, normals, uvs, strips, image, weights in re4_enemies.by_texture(packs, module, group, with_weights=True)]
    if look and look.get("weapon"):
        # the weapon as the look holds it (re4_costumes: em10.cpp's grip), hanging whole on the weapon's node (on its hand's)
        weapon = re4_costumes.WEAPONS[look["weapon"]]
        if weapon["bone"] != WEAPON_HAND:
            raise ValueError(f"{look['weapon']}: held on part {weapon['bone']:#x}, the weapon's node is on {WEAPON_HAND:#x}")
        shift = catalog[module]["shift"]
        hand = [("weapon", 1.0)]
        for positions, normals, uvs, strips, image, _ in re4_enemies.held(packs, module, weapon["model"] + shift,
                                                                          weapon["texture"] + shift, body, weapon["bone"],
                                                                          weapon["offset"], weapon["ang"]):
            parts.append(([tuple(np.array(p) / 10) for p in positions], normals, uvs, strips, image, None,
                          [outbreak_enemy.weights(layout, hand)] * len(positions)))
    return parts, chunk


def body_model(packs, catalog, which, template):
    """An enemy model (.nbd) of a body (`which` a choices key) in the place of a zombie's (`template`, an E01_nn.NBD: its
    formats, and its pages as the cap on the textures)"""
    parts, chunk = body_parts(packs, catalog, which)
    pages = {c[0]: c for c in bh_nbd.chunks(template)}["TEX"][3]
    return outbreak_character.build(template, parts, skeleton=chunk, pages=pages)


def pack_written(packs, folder, weapon=None, module="em10"):
    """The pack of a brain's module written in `folder`: its emNN/ (write_pack: its type's skeleton and the module's motions;
    em10's `weapon` as weapon.txt, and the weapons' models) and its sound/ (the module's own bank; for em10 also the village
    room's that has the chainsaw's: src/re4_enemies.cpp's Sound); the motions' count"""
    catalog = catalogue()
    if module in ETC_BOXES:
        bones, layout = box_skeleton(module)
        folder = Path(folder) / module
        (folder / "motions").mkdir(parents=True, exist_ok=True)
        (folder / "bones.txt").write_text("".join(f"{b[1]} {b[2][0]!r} {b[2][1]!r} {b[2][2]!r}\n" for b in bones))
        code = {None: -1, "hips": -2}
        (folder / "nodes.txt").write_text("".join(f"{code.get(bone, bone)} {parent}\n" for bone, parent, _ in layout))
        re4_sound.write_pack(packs, folder.parent, [re4_sound.PLAYER_BANK])
        return 0
    if module == "em10":
        _, number = PACK_TYPE
        body = next(m["entry"] for m in catalog[module]["types"][number] if m["role"] == "body")
    elif module in MODULE_TYPES:
        body = MODULE_TYPES[module]
    else:
        raise ValueError(f"{module}: no pack for it yet (re4_as_enemy.MODULE_TYPES)")
    _, bones, layout = skeleton(packs, catalog, module, body)
    data = next(node for name, node in packs.members if name == f"{module}.dat" and node.size).read()
    count = write_pack(Path(folder) / module, bones, layout, data, packs.entries(f"{module}.dat"), weapon if module == "em10" else None)
    if module == "em10":
        weapons_written(packs, folder)
        re4_sound.write_pack(packs, folder, ["em10.snd", "r101.snd"])
    else:
        re4_sound.write_pack(packs, folder, [f"{module}.snd"])
    if module in DRAWN_OBJECTS:
        import re4_effects

        entries = packs.entries(f"{module}.dat")
        objects = DRAWN_OBJECTS[module]
        ids = [int(module[2:], 16) * 0x100 + entry for entry in objects]
        (Path(folder) / module / "objects.efm").write_bytes(re4_effects.models_bytes(
            [(i, entries[entry], entries[entry + 1]) for i, entry in zip(ids, objects)], bind_space=True))
        (Path(folder) / module / "objects.txt").write_text("".join(f"{entry} {i}\n" for i, entry in zip(ids, objects)))
        for entry in objects:
            bones = re4_bin.read(entries[entry])[0]
            (Path(folder) / module / f"object_{entry}.txt").write_text(
                "".join(f"{b[1]} {b[2][0]!r} {b[2][1]!r} {b[2][2]!r}\n" for b in bones))
    if module in DRAWN_MODELS:
        import re4_effects

        model, texture = DRAWN_MODELS[module]
        entries = packs.entries(f"{module}.dat")
        mid = DRAWN_MODEL_BASE + int(module[2:], 16)
        (Path(folder) / module / "model.efm").write_bytes(re4_effects.models_bytes([(mid, entries[model], entries[texture])],
                                                                                   bind_space=True))
    return count


def main(argv):
    if len(argv) not in (4, 5):
        print(__doc__)
        return 1
    iso, which, out = argv[1:4]
    catalog = catalogue()
    packs = re4_enemies.Packs(iso)
    parts, chunk = body_parts(packs, catalog, which)
    look = re4_costumes.LOOKS.get(which)
    module, number = look["type"] if look else which.split(":")
    body = next(m["entry"] for m in catalog[module]["types"][number] if m["role"] == "body")
    bones = re4_bin.read(packs.entries(f"{module}.dat")[body])[0][:34]
    layout = enemy_nodes(bones)
    motions = packs.entries("em10.dat")       # the Ganados' motions are em10's
    if len(argv) == 5:
        weapon = re4_costumes.WEAPONS[look["weapon"]] if look and look.get("weapon") else None
        print(f"{pack_written(packs, argv[4], weapon)} motions -> {argv[4]}/em10")
        import re4_effects
        re4_effects.write_pack(packs, argv[4], re4_effects.PLAYED_PACKS)
        print(f"RE4 effects ({', '.join(re4_effects.PLAYED_PACKS)}) -> {argv[4]}/effects")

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
