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
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "ps2-native-runtime" / "tools"))
import bh_archive as archive  # noqa: E402
import bh_items  # noqa: E402
import bh_model  # noqa: E402
import bh_patchfile as patchfile  # noqa: E402
import bh_sld  # noqa: E402
import bh_studio_build  # noqa: E402
import outbreak_character  # noqa: E402
import re4_enemies  # noqa: E402
import tm2  # noqa: E402

GAME_BIN, GAME_BIN_ADDRESS = "/PROG/GAME.BIN", 0x540000
ATTACKS, ATTACK_SIZE = 0x6E7C90, 0x20         # +0x12 the attack's type (3 a gun), +0x13 its number
BASE_DAMAGE = 0x700090                        # s16 [128]: 0x578300's damage before an enemy kind's percentage
PERCENT_TABLES, ENEMY_KINDS = 0x707390, 70    # a pointer per enemy kind (0 none) to [128][3] (s16 percent, s16 flag), the
                                              # three distances: under 200, under 600, beyond (0x578300); File 1 has 70
                                              # enemy kinds (docs/research/other-games.md)
PARAMETERS, PARAMETER_SIZE, PARAMETER_COUNT = 0x6E5940, 0x44, 0x40   # +6 the weapon's own number
CLASSES_AT, CLASS_SIZE = 0x38, 0x18           # item0NN.dat: the class rows (File 1's bar: the game's 0x716980 from here)
CLASS_COUNT = 0x1C                            # item0NN.dat: the class rows' count (the bar 0x49, Below Freezing Point 0x3E)
KEVINS_CLASS, KEVINS_KIND = 0x12, 0x190       # the row checked to be Kevin's own handgun before anything is written

SCALE = 0.1                                   # RE4 millimetres to Outbreak centimetres (Leon ~1800 units tall, Kevin ~173)
SCENARIOS = (1, 2, 28, 35, 41)                # File 1's scenarios (NETBIO00.DAT's r0NN.afs)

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
    # the Punisher (0x21) in place of the Handgun SG (kind 1, class 0x24 of Hellfire, r035: OBJS35's object 1; weapon 2,
    # messages 9 and 0x89, "Handgun SG")
    {"re4_item": "0x21", "kind": 1, "like_number": 2, "message": 9, "number": 0x12},
    # the Killer7 (0x2A) in place of the Magnum Handgun (kind 3, class 0x25 of Hellfire: object 3; weapon 4, messages 0xB
    # and 0x8B, "Magnum Handgun", ".50 AE")
    {"re4_item": "0x2a", "kind": 3, "like_number": 4, "message": 0xB, "number": 0x10},
    # the Rocket Launcher (0x35) in place of the rocket launcher (kind 20, class 0x26 of Decisions, Decisions, r041: OBJS41's
    # object 20; weapon 0x14, an explosion's record; messages 0x16 and 0x96, "Rocket Launcher")
    {"re4_item": "0x35", "kind": 20, "like_number": 0x14, "message": 0x16, "number": 0x17},
    # the Rifle (0x2E) in place of the assault rifle (kind 14, class 0x25 of Decisions: object 14; weapon 0xF, messages 0x14
    # and 0x94, "Assault Rifle"); its automatic fire is held back by src/guest_weapons.cpp
    {"re4_item": "0x2e", "kind": 14, "like_number": 0xF, "message": 0x14, "number": 0x19},
]


def game_bin_ranges(arc, number, like, damage, far):
    """[(disc offset, bytes, 0)]: weapon `number` made a copy of weapon `like` (its record, parameters and every enemy
    kind's percentages, each keeping its own number) with base damage `damage`. An enemy kind's percentage is its nearest
    distance's at every distance (Outbreak's handgun loses 20% beyond 200 and 40% beyond 600: File 1's zombies, kind 1: 100,
    80, 60), as RE4's damage doesn't fall with distance, but for the shotguns': beyond 6 m (36,000,000 squared millimetres,
    GetWepDmVal, decomp em_dm_val.cpp:124) theirs is `far` of the near damage. Outbreak's third distance is beyond 600
    centimetres, the same 6 m (0x578300's bands: under 200, under 600, beyond)"""
    node = arc.open(GAME_BIN)
    data = node.read()

    def at(address):
        return address - GAME_BIN_ADDRESS

    out = []
    record = bytearray(data[at(ATTACKS + ATTACK_SIZE * like):at(ATTACKS + ATTACK_SIZE * (like + 1))])
    if record[0x13] != like or record[0x12] not in (3, 6):
        raise ValueError(f"GAME.BIN's attack record {like} is numbered {record[0x13]}, type {record[0x12]}: not a gun's (3) or "
                         f"an explosion's (6, the rocket launcher's)")
    record[0x13] = number
    out.append((node.offset + at(ATTACKS + ATTACK_SIZE * number), bytes(record), 0))
    out.append((node.offset + at(BASE_DAMAGE + 2 * number), struct.pack("<h", damage), 0))
    for kind in range(ENEMY_KINDS):
        table = struct.unpack_from("<I", data, at(PERCENT_TABLES + 4 * kind))[0]
        if table == 0:
            continue
        if not GAME_BIN_ADDRESS <= table < GAME_BIN_ADDRESS + len(data):
            raise ValueError(f"enemy kind {kind}'s percentage table {table:#x} isn't in GAME.BIN")
        row = data[at(table + 12 * like):at(table + 12 * (like + 1))]
        # each distance keeps its own second halfword (the flag: the HANDGUN's 0, 0, 0; the magnum's 2, 2, 1)
        near = struct.unpack_from("<h", row, 0)[0]
        percents = (near, near, round(near * (far or 1.0)))
        row = b"".join(struct.pack("<h", percent) + row[4 * band + 2:4 * band + 4] for band, percent in enumerate(percents))
        out.append((node.offset + at(table + 12 * number), row, 0))
    if not number < PARAMETER_COUNT:
        raise ValueError(f"weapon {number}: the parameter table has {PARAMETER_COUNT}")
    params = bytearray(data[at(PARAMETERS + PARAMETER_SIZE * like):at(PARAMETERS + PARAMETER_SIZE * (like + 1))])
    if params[6] != like:
        raise ValueError(f"weapon {like}'s parameters say {params[6]}")
    params[6] = number
    # +0xC is Outbreak's critical: its percent chance of a hit doing twice the damage (0x636990, called by the hit routines
    # for the damage's multiplier: the HANDGUN 3, Kevin's .45 2; the character's +0xBB0 added). RE4 has no such chance on any
    # hit: its criticals are head hits' (em10SetDmVal), so the RE4 weapon has none of Outbreak's
    struct.pack_into("<f", params, 0xC, 0.0)
    out.append((node.offset + at(PARAMETERS + PARAMETER_SIZE * number), bytes(params), 0))
    return out


def class_of(item_dat, kind, number):
    """the offset in item0NN.dat of the weapon class of item kind `kind`, which has weapon number `number`; None when the
    scenario has none. The class rows' section starts at 0x18 with [3, the row count, ...] and the rows 0x20 on (the bar's
    file: 0x49 rows, the game's 0x716980 from 0x38 on)"""
    kevin = CLASSES_AT + CLASS_SIZE * KEVINS_CLASS
    if struct.unpack_from("<H", item_dat, kevin + 0x12)[0] != KEVINS_KIND:
        raise ValueError(f"item0NN.dat: class {KEVINS_CLASS:#x} isn't Kevin's handgun: the class rows aren't at {CLASSES_AT:#x}")
    found = None
    for row in range(struct.unpack_from("<I", item_dat, CLASS_COUNT)[0]):
        at = CLASSES_AT + CLASS_SIZE * row
        if struct.unpack_from("<I", item_dat, at)[0] & 1 and struct.unpack_from("<H", item_dat, at + 0x12)[0] == kind:
            if found is not None:
                raise ValueError(f"two weapon classes of kind {kind:#x}")
            found = at
    if found is not None and item_dat[found + 0xE] != number:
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


def messages_with(arc, bases, record, name, description, data=None):
    """romdata.afs's itmsg.dat as the base patches (the English patch) leave it, with records `record` (the name) and `record`
    + 0x80 (the description) the RE4 weapon's English text, written as the English patch writes its own (bytes inverted,
    `\n` a new line). A whole member: compose lays a later patch's bytes only where an earlier one hasn't changed them. The
    HANDGUN's are records 8 and 0x88: the status screen shows their text, "Handgun" and "Official-issue gun of the R.P.D.
    Uses 9mm Parabellum rounds" (the English patch's), for the bar's HANDGUN"""
    if data is None:      # the first weapon's: the file as the base patches leave it
        node = dict(arc.open("/NETBIO00.DAT/romdata.afs").members())["itmsg.dat"]
        data = bytearray(node.read())
        for base in bases:
            for offset, chunk, variant in patchfile.read_patch(base):
                if variant == 0 and node.offset <= offset < node.offset + node.size:
                    data[offset - node.offset:offset - node.offset + len(chunk)] = chunk
    data = bytearray(data)
    lines = description.split("\n")
    while len("\n".join(lines)) >= MESSAGE_TEXT and len(lines) > 1:
        lines.pop()       # RE4's whole lines that fit Outbreak's 60 byte field (the Shotgun's second line doesn't)
    for at, words in ((record, name), (record + DESCRIPTIONS, "\n".join(lines))):
        raw = words.encode("ascii")
        if len(raw) >= MESSAGE_TEXT:
            raise ValueError(f"{words!r}: longer than an item message's {MESSAGE_TEXT - 1} bytes")
        data[MESSAGE_RECORD * at + 4:MESSAGE_RECORD * at + 4 + MESSAGE_TEXT] = bytes(255 - b for b in raw).ljust(MESSAGE_TEXT, b"\0")
    return bytes(data)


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


def weapon_into_objects(objs, kind, parts):
    """OBJS bytes with object `kind`'s mesh made the RE4 weapon `parts` ([(positions, normals, uvs, strips, image)] in RE4
    millimetres): scaled, its grip put where the old object's was, on the old mesh's first bone (one piece), each texture a
    new picture of the model's TEX (in the format of the picture the old mesh shows) with a material of its own"""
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
    target, source = grip(old_positions), grip([p for part in scaled for p in part])
    shift = tuple(t - s for t, s in zip(target, source))
    positions, normals, uvs, strips = [], [], [], []
    for (pos, nrm, uv, part_strips, image), moved in zip(parts, scaled):
        name = len(entries)
        stream = bh_sld.pack(tm2.restyle(template, image))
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


def build(iso, out, bases, weapons=WEAPONS):
    import json
    catalog = {w["item"]: w for w in json.loads((Path(__file__).parent / "re4_weapons.json").read_text())}
    packs = re4_enemies.Packs(iso)
    game = "file1"
    arc = archive.Archive(game)
    report, ranges, new_members = [], [], {}
    messages = None
    for spec in weapons:
        weapon = catalog[spec["re4_item"]]
        capacity = weapon["levels"]["capacity"][0]
        damage = weapon["damage_vs_ganado"][0]
        model = weapon["model"]
        parts = re4_enemies.by_texture(packs, model["pack"][:-4], [{"entry": model["bin"], "texture": model["tpl"]}])
        far = weapon["beyond_6m_firepower"][0] / weapon["levels"]["firepower"][0] if "beyond_6m_firepower" in weapon else None
        ranges += game_bin_ranges(arc, spec["number"], spec["like_number"], damage, far)
        messages = messages_with(arc, bases, spec["message"], weapon["name"], weapon["description"], messages)
        made = []
        for scenario in SCENARIOS:
            pack = f"r{scenario:03d}.afs"
            members = dict(arc.open(f"/NETBIO00.DAT/{pack}").members())
            dat = members[f"item{scenario:03d}.dat"]
            at = class_of(dat.read(), spec["kind"], spec["like_number"])
            if at is None:
                continue                     # the scenario has no such weapon
            objs_name = next(n for n in members if n.upper() == f"OBJS{scenario:02d}.NBD")
            objs = new_members.get((pack, objs_name)) or members[objs_name].read()
            new_members[(pack, objs_name)] = weapon_into_objects(objs, spec["kind"], parts)
            ranges += [(dat.offset + at + 8, struct.pack("<H", capacity), 0), (dat.offset + at + 0xE, bytes([spec["number"]] * 2), 0)]
            ranges += loaded_rounds(game, scenario, spec["kind"], capacity)
            made.append(scenario)
        report.append(f"{weapon['name']}: kind {spec['kind']:#x}'s class is weapon {spec['number']:#x} in "
                      f"scenarios {made}: magazine {capacity}, damage {damage}")
    new_members[("romdata.afs", "itmsg.dat")] = messages
    # the sound bank loaded with the weapon in hand is weaponNN.snd of its number (0x1D6EF0): each RE4 weapon's is made a copy
    # of the Outbreak weapon's it replaces (RE4's own banks aren't decoded), so it sounds as that one did
    sounds = dict(arc.open("/NETBIO01.DAT/adxsnd.afs").members())
    for spec in weapons:
        own, like = f"weapon{spec['number']:02d}.snd", f"weapon{spec['like_number']:02d}.snd"
        if own not in sounds or like not in sounds:
            raise ValueError(f"no {own} or {like} in adxsnd.afs to give the weapon its sounds")
        new_members[("adxsnd.afs", own)] = sounds[like].read()
    own = str(out) + ".data"
    patchfile.write_patch(own, ranges)
    report += bh_studio_build.compose(game, {}, str(out), list(bases) + [own], members=new_members)
    Path(own).unlink()
    return report


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 1
    print("\n".join(build(argv[1], argv[2], argv[3:])))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
