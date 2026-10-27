#!/usr/bin/env python3
"""Resident Evil 4's room objects ("etc" models: boxes, barrels, doors, windows, lanterns, torches, ladders, racks...) read
from the room packs, catalogued and rendered.

    re4_objects.py catalog RE4_ISO DECOMP_DIR OUT.json     every etc model of every room pack, named from the decomp
    re4_objects.py sheet RE4_ISO CATALOG.json SHEET.png    each catalogued model rendered, front, on one sheet

A room pack (BIO4DAT.AFS's rNNN.dat) is a pack as the enemies' are (u32 count, offsets from 0x10, then a 4-letter tag per
entry). Its ETM entry is the room's etc archive and its ETS entry the list placing them (the decomp's game.cpp hands the two to
EtcModelDataLoad and EtcModelListSet). The etc archive (EtcModel.cpp's EtcArc, read so on every room pack of the disc): u32
count, the files from 0x20, each a 0x40 byte header (u32 size to the next file, the name at 0x20) and its data. An etc model is
a BIN (re4_bin) named etIIVV.bin, II the etc id (include/etc_model.h's ETCMODEL_ID). Each one's texture is, as the decomp's
Et*_init functions fetch it (EtcModel.cpp, et00.cpp, emwindow.cpp's window table): a TPL file of the archive, or the TPL of an
effect model (EspGetEfmTplAddr) registered by an effect file of the archive (eff_sys.cpp's ESP_EFF_HEADER: u32 0xB, offsets,
the effect models' id table at +0x14 and their offset table at +0x2C; an effect model entry: x0, then the model's, the TPL's,
the motion's and another offset, each from the entry). Every etc file has one content on the whole disc (checked: the 121 BIN
names of the 165 room packs).
"""
import hashlib
import json
import math
import re
import struct
import sys
from pathlib import Path

from PIL import Image, ImageDraw

import preview
import re4_bin
import re4_tpl
from re4_enemies import Packs

ROOM_PACK = re.compile(r"r[0-9a-f]{3}[a-d]?\.dat")

# the romanised words of the decomp's etc id names, in English (the rest of each name is kept: numbers, BARREL, DOOR...)
WORDS = {"WOODBOX": "wooden box", "SML": "small", "MDL": "medium", "TANA": "shelf", "HASIGO": "ladder", "TAIMATU": "torch",
         "DENKYUU": "light bulb", "DRAM": "drum", "TUBO": "pot", "A": "A", "S": "small", "L": "large", "YOROI": "armour",
         "ZOU": "statue", "DEKA": "big", "ITA": "board", "GUS": "gas", "BOMBE": "cylinder", "BARRED": "barred gate",
         "SP": "special", "AUTO": "automatic", "DOWN": "drop", "BOMB": "explosive", "NEST": "nest", "MEDAL": "medal"}


def pack_entries(data):
    """[(tag, bytes)] of a pack's entries"""
    n = struct.unpack_from("<I", data, 0)[0]
    offs = list(struct.unpack_from(f"<{n}I", data, 0x10)) + [len(data)]
    tags = [data[0x10 + 4 * n + 4 * i:0x10 + 4 * n + 4 * i + 4].rstrip(b"\0").decode("latin-1") for i in range(n)]
    return [(tags[i], data[offs[i]:offs[i + 1]]) for i in range(n)]


def etc_archive(data):
    """{file name: bytes} of a room's etc archive (its ETM entry)"""
    count, at, out = struct.unpack_from("<I", data, 0)[0], 0x20, {}
    for _ in range(count):
        size = struct.unpack_from("<I", data, at)[0]
        if size < 0x40 or at + size > len(data):
            raise ValueError(f"etc archive: a file at {at:#x} of {size} bytes runs past the archive's {len(data)}")
        out[data[at + 0x20:at + 0x40].split(b"\0")[0].decode("latin-1")] = data[at + 0x40:at + size]
        at += size
    return out


def effect_model_tpl(eff, efm):
    """the TPL bytes of effect model `efm` registered by the effect file `eff`, or None when it registers none of that id"""
    head = struct.unpack_from("<12I", eff, 0)
    if head[0] != 0xB:
        raise ValueError(f"an effect file starts {head[0]:#x}, not 0xB")
    ids, table = head[5], head[11]
    for i in range(struct.unpack_from("<I", eff, ids)[0]):
        if struct.unpack_from("<H", eff, ids + 4 + 8 * i)[0] == efm:
            entry = table + struct.unpack_from("<I", eff, table + 4 + 4 * i)[0]
            return eff[entry + struct.unpack_from("<I", eff, entry + 8)[0]:]
    return None


def scenery(data):
    """a room's scenery (its SMD entry): {"works": [{"pos", "ang", "scale", "bin", "tpl"}], "bins": [BIN bytes], "tpls": [TPL bytes]}.

    The header is the decomp's cSmd (include/scroll.h): u8 version, u8 flag (bit 0: a group table before the works), u16 count of
    works, then the offsets of the BIN, TPL and motion tables, each a table of offsets from itself (cSmd::getBinPtr). A work is
    64 bytes on the PS2 (the GameCube's is 0x48): position, angles (radians) and scale as four floats each (the 4th 1.0), then
    the BIN, TPL and motion numbers (bytes 0x30-0x32), in the decomp's cSmdWork order. Measured on the disc's 160 version 0x40
    SMDs: every one has flag 0 and 64 bytes a work up to its BIN table, every work's 4th floats are 1.0, its BIN and TPL numbers
    are within the tables (18957 works). The other 4 rooms' SMDs (r313, r314: version 0; r322, r323: 0x31) aren't read."""
    version, flag, count = struct.unpack_from("<BBH", data, 0)
    if version != 0x40 or flag & 1:
        raise ValueError(f"an SMD of version {version:#x}, flag {flag}: not the layout read here")
    bin_table, tpl_table, mot_table = struct.unpack_from("<3I", data, 4)
    if bin_table - 0x10 != 64 * count:
        raise ValueError(f"an SMD of {count} works whose BIN table is at {bin_table:#x}, not after them")
    table = lambda at: [at + struct.unpack_from("<I", data, at + 4 * i)[0] for i in range(struct.unpack_from("<I", data, at)[0] // 4)]
    bins, tpls = table(bin_table), [o for o in table(tpl_table) if o != tpl_table]
    ends = sorted(set(bins + tpls + [tpl_table, len(data)] + ([mot_table] if mot_table else [])))
    works = []
    for i in range(count):
        at = 0x10 + 64 * i
        works.append({"pos": struct.unpack_from("<3f", data, at), "ang": struct.unpack_from("<3f", data, at + 16),
                      "scale": struct.unpack_from("<3f", data, at + 32), "bin": data[at + 0x30], "tpl": data[at + 0x31]})
    return {"works": works, "bins": [data[o:next(e for e in ends if e > o)] for o in bins], "tpls": [data[o:] for o in tpls]}


# Scenery pieces offered as objects, named by looking at their pictures (r100's pieces on one sheet): (room, BIN number, label)
SCENERY = [("r100.dat", 91, "Village house"), ("r100.dat", 19, "Wooden shed"), ("r100.dat", 9, "Wooden barn"),
           ("r100.dat", 17, "Stone gateway"), ("r100.dat", 0, "Rail fence"), ("r100.dat", 10, "Plank fence"),
           ("r100.dat", 62, "Broken fence"), ("r100.dat", 139, "Dead tree"), ("r100.dat", 144, "Bare tree"),
           ("r100.dat", 60, "Typewriter")]


class Rooms:
    """the etc archives and scenery of every room pack on the disc, read once each"""

    def __init__(self, packs):
        self.packs = packs
        self.names = sorted(n for n, node in packs.members if ROOM_PACK.fullmatch(n) and node.size)
        self.cache = {}

    def entries(self, room):
        if room not in self.cache:
            self.cache[room] = pack_entries(next(node for n, node in self.packs.members if n == room and node.size).read())
        return self.cache[room]

    def etc(self, room):
        return next((etc_archive(b) for tag, b in self.entries(room) if tag == "ETM"), {})

    def scenery(self, room):
        return scenery(next(b for tag, b in self.entries(room) if tag == "SMD"))


def texture_sources(decomp):
    """{BIN name: (texture source, evidence)} as the decomp's etc model code fetches them: ("tpl", file) or ("efm", id, [effect
    files the function loads])"""
    out = {}
    game = decomp / "src" / "game"
    src = (game / "EtcModel.cpp").read_text()
    line_of = lambda text, at: f"{text}:{src.count(chr(10), 0, at) + 1}"
    for m in re.finditer(r"\n// Etc id ([0-9A-Fa-f]+):", src):
        body = src[m.start():src.index("\n}\n", m.start())]
        bins, tpls = re.findall(r'"(\w+\.bin)"', body), re.findall(r'"(\w+\.tpl)"', body)
        efm = re.findall(r"EspGetEfmTplAddr\((0x[0-9A-Fa-f]+)", body)
        effs = re.findall(r'"(\w+\.eff)"', body)
        where = line_of("src/game/EtcModel.cpp", m.start() + 1)
        if len(tpls) == len(bins):
            out.update({b: (("tpl", t), where) for b, t in zip(bins, tpls)})
        elif len(tpls) == 1 and not efm:
            out.update({b: (("tpl", tpls[0]), where) for b in bins})
        elif len(efm) == 1 and not tpls:
            out.update({b: (("efm", int(efm[0], 16), effs), where) for b in bins})
        else:
            raise ValueError(f"{where}: {bins} with textures {tpls} and effect models {efm}: no one reading")
    for path in ("et00.cpp", "emwindow.cpp"):
        text = (game / path).read_text()
        for m in re.finditer(r'"(\w+\.bin)",\s*"(\w+\.tpl)"', text):
            out.setdefault(m.group(1), (("tpl", m.group(2)), f"src/game/{path}:{text.count(chr(10), 0, m.start()) + 1}"))
    return out


def doors(decomp):
    """{BIN name: (evidence, door type)} of the etc models the decomp makes doors of: the Et*_init functions whose comment says
    they create a door enemy (cEmDoor), which the player opens by hand with Open2 (emdoor.cpp); the type is SetDoor's (cModel::
    type: which creak Open2 plays)"""
    src = (decomp / "src" / "game" / "EtcModel.cpp").read_text()
    out = {}
    for m in re.finditer(r"\n// Etc id ([0-9A-Fa-f]+): creates a door enemy \(cEmDoor\)", src):
        body = src[m.start():src.index("\n}\n", m.start())]
        kind = re.search(r"SetDoor\(bin, tpl, &d->pos, &d->ang, (\d+), d->type\)", body)
        if kind is None:
            raise ValueError(f"EtcModel.cpp:{src.count(chr(10), 0, m.start() + 1) + 1}: a door function without SetDoor's type")
        for b in re.findall(r'"(\w+\.bin)"', body):
            out.setdefault(b, (f"src/game/EtcModel.cpp:{src.count(chr(10), 0, m.start() + 1) + 1}", int(kind.group(1))))
    return out


# The creak a door opened by hand makes (emdoor.cpp emDoor_R1_Open2): at its motion's frame 15, Leon's own bank's (pl00.snd,
# SndCall's block 1) sound 0x41 for the door types 1, 2, 4, 5 and 7, 0x42 for the others
DOOR_CREAK = {"bank": "pl00.snd", "block": 1, "frame": 15, "types": {1: 0x41, 2: 0x41, 4: 0x41, 5: 0x41, 7: 0x41}, "else": 0x42,
              "evidence": "src/game/emdoor.cpp:1559"}
# The sound of a door kicked or bashed open (cEmDoor::setOpen, mode 0): Leon's bank's (block 1) 0x19 for types 0 and 6, 0x1C for
# 1, 2, 4, 5 and 7; type 3's is its room's block 6, 0x2C
DOOR_KICKED = {"block": 1, "types": {1: 0x1C, 2: 0x1C, 4: 0x1C, 5: 0x1C, 7: 0x1C}, "else": 0x19, "room_types": {3: (6, 0x2C)},
               "evidence": "src/game/emdoor.cpp:2590"}
# The sound of a door rattled by a blow that doesn't open it (cEmDoor::setShock, mode 0, an enemy's bash: em10SetDamageDoor):
# Leon's bank's (block 1) 0x18 for types 0 and 6, 0x1B for 1, 2, 4, 5 and 7; type 3's is its room's block 6, 0x2B
DOOR_SHOCKED = {"block": 1, "types": {1: 0x1B, 2: 0x1B, 4: 0x1B, 5: 0x1B, 7: 0x1B}, "else": 0x18, "room_types": {3: (6, 0x2B)},
                "evidence": "src/game/emdoor.cpp:2732"}


# A door opened by hand plays the player archive's motion 0x1F on the door (emdoor.cpp emDoor_R1_Open2: MotionSetCore(...,
# PL_ARC_PTR(pG->pPlayer, 0x1F), ...), mirrored by its side). On the PS2 that is entry 27 of Leon's pack, pl00.dat: the enemy
# packs' entries are the decomp's numbers less 4 (re4_catalog.py), and entry 27 is the one FCV of the pack that turns a single
# part about y alone, from 0 at frame 10 to -90 degrees at its last frame, 55 (the door's creak is played at frame 15)
DOOR_MOTION = ("pl00.dat", 0x1F - 4)


def door_swing(packs, step=2):
    """(last frame, [the door's turn about y at frames 0, step, 2 step ... and the last, in radians]) of RE4's hand-opened door"""
    import re4_motion

    pack, entry = DOOR_MOTION
    tag, data = pack_entries(next(node for n, node in packs.members if n == pack and node.size).read())[entry]
    if tag != "FCV":
        raise ValueError(f"{pack} entry {entry} is a {tag}, not the door's motion")
    motion = re4_motion.Motion(data)
    if len(motion.joints) != 1 or motion.joints[0][2] != 0:
        raise ValueError(f"{pack} entry {entry} drives {len(motion.joints)} joints, not the door's one part")
    axes = motion.joints[0][3]
    frames = list(range(0, motion.last, step)) + [motion.last]
    if any(abs(axes[0].at(f)) > 1e-6 or abs(axes[2].at(f)) > 1e-6 for f in frames):
        raise ValueError(f"{pack} entry {entry} turns about x or z too, not as a door")
    return motion.last, [axes[1].at(f) for f in frames]


# A window the player goes through (emwindow.cpp): WindowData's rows (cModel::type) whose `field` is 1 make a scenario field
# on each side (cEmWindow::init: SceAtCreateFieldAt, the quad x +-500 by z +-1000 mm round the window, facing 0 and -pi with
# 1.3962635 either way), which the player's windowCheck (pl_class.cpp) looks for 1000 mm ahead of him; the rows with field 0
# can't be gone through (init's SetEnableFence(0, 0)). A row's BIN is the window broken (its unbroken model is a placeholder
# of one degenerate triangle, left out of the catalogue: its glass is drawn otherwise), so the BINs of those rows are the
# windows that can be placed and gone through. WINDOW07's player can't go through it until it's broken (ChkWindow), as its
# BIN is.
WINDOW_FIELD_X, WINDOW_FIELD_Z = 500.0, 1000.0
WINDOW_FACING_RANGE = 1.3962635


def windows(decomp):
    """{BIN name: {"type", "size_mm", "frame_mm", "evidence"}} of the windows the player goes through: WindowData's rows with
    `field` 1 (their type, sizeX and sizeY, and the 200 mm frame round the glass where the row's `frame` is 1)"""
    src = (decomp / "src" / "game" / "emwindow.cpp").read_text()
    start = src.index("WindowDataRow WindowData[")
    rows = re.findall(r'\{ (\d+), (\d+), (\d+), (\d+), "([\w.]*)", "([\w.]*)", ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, (\d+), (\d+), (\d+), '
                      r'(\d+), (\d+) \}', src[start:src.index("};", start)])
    line = src.count("\n", 0, start) + 2
    out = {}
    for row, r in enumerate(rows):
        if r[0] == "1":
            out[r[4]] = {"type": row, "size_mm": [float(r[6]), float(r[7])], "frame_mm": 200.0 if r[11] == "1" else 0.0,
                         "evidence": f"src/game/emwindow.cpp:{line + row}"}
    if len(rows) != 29:
        raise ValueError(f"emwindow.cpp: {len(rows)} WindowData rows read, not its 29")
    return out


# Going through a broken window: pl_class.cpp's actionSelect offers, for a window windowCheck finds broken (ChkStatus bit 0, as
# every window placed here is), the jump over (ACT_JUMP_OVER, fanceOn), not ExeWindowEvent's dive through the glass (for an
# unbroken one). fanceOn (windowCheck left m_Work0 0) sets routine 0xC, sub 5, and PlFanceFlag; pl_R1_Fance (player.cpp) then
# plays Leon's motion 0x55 with its sequence 0x56 (sub bit 4: the narrow climb; the sequence steps it a frame at a time, its
# events the sounds), moved by the motion's travel from a motion base (cMotBase) set at PlFancePos, 400 mm out from the window
# on his side (windowCheck: the window's place plus 400 x ChkWindow's normal, which points to the side he's on), facing across
# it; he's eased onto the base over its first 10 frames (cMotBase::move: a 1/n of the way a frame, turned by up to pi/n), then
# moved by the travel himself. From frame 30 a move key ends it (Leon's pl_type 0; Ada's, pl_type 2, 60). Ada (and Ashley and
# Krauser: pl_type 1, 2, 4) plays 0x53 with 0x54, the wide climb, whatever the window. The motions are the decomp's numbers of
# the player's own pack (re4_player_motion.BODIES has where each is on the PS2).
JUMP_OVER = {"motion": {"leon": 0x55, "ada": 0x53}, "base_mm": 400.0, "ease_frames": 10, "free_from": {"leon": 30, "ada": 60},
             "evidence": "src/game/player.cpp:1221",
             # its feet's sounds (SndCall's block 5 of the room's bank: footSeCheck adds the floor's sound set, here the first)
             "sounds": [{"block": 5, "number": 0xE, "frame": 28}, {"block": 5, "number": 0xD, "frame": 30}]}


def travel(data, step):
    """(last frame, [(x, z) mm] of an FCV's travel at frames 0, step, 2 step ... and the last): its null joint's place (the joint
    of kind 1, motion.cpp's Null_pos, which MotionGetSpeed takes the travel from)"""
    import re4_motion

    motion = re4_motion.Motion(data)
    nulls = [axes for kind, channel, part, axes in motion.joints if kind == 1]
    if len(nulls) != 1:
        raise ValueError(f"a motion of {len(nulls)} null joints, not one")
    frames = list(range(0, motion.last, step)) + [motion.last]
    return motion.last, [(nulls[0][0].at(f), nulls[0][2].at(f)) for f in frames]


# A rack the player pushes (pl_push.cpp, emrack.cpp): the etc models the decomp makes cEmRack of (EtcModel.cpp's Et*_init
# "creates a rack enemy (cEmRack) rack type N"); SetRack sizes each type (Size_x, Size_y, Size_z) and gives its collision those
# less 100 mm across and deep (its atari's m_radius and m_radius2: half its width and depth); catchCheck takes every type but 4.
# Holding the action key (ACT_PUSH with ACTCTR_NO_TRG: act_btn.cpp fires it while the key is held) with the player moved 300 mm
# forward touching the rack's box, on one of its four sides, starts pl_R1_ObjPush (player.cpp): Leon takes hold (his motion 0x20,
# turned toward the pushed side by up to pi/12 a frame: plAdjust), then pushes (0x21, again each time it ends) while the rack
# plays 0x59 turned to the push (pushTarget), both moved by their motions' travel; it stops when the rack is blocked (a wall
# across its front or along a side, scrHitCheck, or an enemy within its half depth and 800 mm ahead, emSandCheck: Leon plays
# 0x31) and he lets go (0x22) when the key is let go. The motions are the decomp's numbers of the player's own pack (the rack's
# too: PL_ARC_PTR(pG->pPlayer, 0x59)); re4_player_motion.BODIES has where each is on the PS2.
PUSH = {"motions": {"hold": 0x20, "push": 0x21, "release": 0x22, "stuck": 0x31}, "rack_motion": 0x59,
        "reach_mm": 300.0, "sand_mm": 800.0, "evidence": "src/game/player.cpp:1157",
        # the push's sound each time it starts (SndCall(6, 0x55): block 6 of the room's bank)
        "sound": {"block": 6, "number": 0x55}}


# The lever switch (emswitch.cpp, cEmSwitch; EtcModel.cpp's Et0e_init makes it of et0e00.bin): its part 1, the handle (the
# vertices on its bone 1, whose place is the model's origin), stands up open (turned 0 about its x) and is pulled down closed
# (1.3613569 about its x), 10 degrees a frame (emSwitch_R1_Open and Close), the lever's sound (SndCall(6, 0x23): block 6 of its
# room's bank) as it starts; the action key toggles it (emSwitchOperationActEvtCk: the player within 1500 mm across, his height
# + 1000 within 1000 mm of the lever's, facing it within a quarter of a half turn, and in front of it within a quarter turn of
# its facing). It starts open (SetEmSwitch: Status 1). Pulled, RE4's player plays no motion and isn't held (the action button's
# callback, emSwitchActOpen and Close, only starts the lever: act_btn.cpp). With setAutoOpen (Mode 3) it swings back open once
# it's down. The handle turns about the model's origin (bone 1 is at bone 0's place), a positive turn tipping its top toward
# the lever's +z (math_sub.cpp's RotMatrix about x: y to (0, cos, sin)), the side the player stands on. The model is a wall
# plate, its back at z 0, the origin its middle: RE4's rooms put the lever (ETS records, id 0x0E: ang at +0, pos at +0x10, id
# at +0x20) 1314 to 2026 mm over the floors of the AEV areas round it (11 of the 13 placements with an area within 1.5 m; r204's
# and one of r31c's are 4 m and more over theirs, not their floor); their median 1653 (r30d's four) is where the Studio puts it
LEVER = {"bin": "et0e00.bin", "handle_bone": 1, "closed_turn": 1.3613569, "turn_step": 0.17453292, "reach_mm": 1500.0,
         "height_mm": 1000.0, "facing_range": math.pi / 4, "front_range": math.pi / 2, "sound": {"block": 6, "number": 0x23},
         "springs_back": 3, "lift_mm": 1653.0, "evidence": "src/game/emswitch.cpp:129"}


def racks(decomp):
    """{BIN name: {"type", "half_mm", "height_mm", "evidence"}} of the racks the player pushes (PUSH)"""
    etc = (decomp / "src" / "game" / "EtcModel.cpp").read_text()
    rack = (decomp / "src" / "game" / "emrack.cpp").read_text()
    body = rack[rack.index("cEmRack* SetRack("):]
    body = body[:body.index("em->hp_max")]
    sizes = {}
    for cases, x, y, z in re.findall(r"((?:\s*case \d+:)+(?:\s*default:)?)\s*w->Size_x = ([\d.]+)f;\s*w->Size_y = ([\d.]+)f;\s*w->Size_z = ([\d.]+)f;", body):
        for n in re.findall(r"case (\d+):", cases):
            sizes[int(n)] = (float(x), float(y), float(z))
    out = {}
    for m in re.finditer(r"creates a rack enemy \(cEmRack\) rack type (\d+) from (\w+\.bin)", etc):
        kind = int(m.group(1))
        if kind == 4:
            continue
        x, y, z = sizes[kind]
        out[m.group(2)] = {"type": kind, "half_mm": [x - 100.0, z - 100.0], "height_mm": y,
                           "evidence": f"src/game/EtcModel.cpp:{etc.count(chr(10), 0, m.start()) + 1}"}
    if len(sizes) != 6:
        raise ValueError(f"emrack.cpp: {len(sizes)} rack types sized, not SetRack's 6")
    return out


# A crank the player turns (st2/r202.cpp r202_operateCrank: the castle wall's; r208's, r20d's and r225's cranks are turned the
# same way): a room object of r202's own pack (ROOM_ARC_PTR 0x2A its BIN, 0x2B its TPL; a room pack's entries are the decomp's
# numbers less 4, as the enemy packs' are: r202.dat's entries 0x26 and 0x27 are a BIN and a TPL). The player is put at
# (516.5, 0, -500) mm of the crank, facing its turn less pi/2, and plays the room's motion 0x21 while the crank plays 0x2C (one
# part, turned about z), both looped through one of eight sequences by speed (0x22-0x29 and 0x2D-0x34: frames 0 to 150 at 1,
# 1.25 ... 2.75 a game frame). Each game frame `accel` counts up to 8, after which `spd` falls by 5 (not below 0); the action
# key pressed adds `accel` to `spd` (at most 159) and starts `accel` again; the speed's level is spd / 20 (at most 7), and the
# wall rises (level + 1) x 3 mm a game frame until it's back up its 7539 mm. The cancel key leaves it, the wall where it got to.
# It's started by r202's scenario area 2 (SceAtDataSet_exec(2, ...)): the room's AEV record numbered 2, a quad round the crank
# fired by the action key (trg_type 8) with the point 550 mm in front of the player in it (hit_type bit 0: sce_at.cpp's
# front); the crank stands at r202_crankPos, (19974, 11555, -21476), unturned.
CRANK = {"name": "r202_crank", "label": "Crank", "room": "r202.dat", "bin": 0x2A - 4, "tpl": 0x2B - 4, "player_motion": 0x21 - 4,
         "crank_motion": 0x2C - 4, "player_speeds": [0x22 - 4 + k for k in range(8)], "crank_speeds": [0x2D - 4 + k for k in range(8)],
         "stand_mm": [516.5, -500.0], "turn": -math.pi / 2, "rise_mm": 7539.0, "pos_mm": [19974.0, 11555.0, -21476.0], "area": 2,
         "front_mm": 550.0, "evidence": "src/st2/r202.cpp:526",
         # its sounds (r202.snd's block 6): 0x35 and 7 as the player's motion crosses its frames 0, 50 and 100, 8 once it's all
         # the way round
         "sounds": {"turn": [0x35, 7], "turn_frames": [0, 50, 100], "done": 8, "bank": "r202.snd", "block": 6}}


def scenario_areas(data):
    """{number: {"floor", "height", "quad": [(x, z)] * 4, "trigger"}} of a room's AEV entry's quad areas (the decomp's SCE_AT_DATA,
    0xA0 bytes each on the PS2 after a 16 byte head: the magic 'AEV', u16 0x104 and the u16 count: the area (be, type, floor, height, radius,
    four x and z) from +4, the number at +0x36, the trigger bits at +0x38; read so on r202.dat's 26)"""
    if data[:3] != b"AEV":
        raise ValueError("not an AEV")
    count = struct.unpack_from("<H", data, 6)[0]
    out = {}
    for i in range(count):
        r = 0x10 + 0xA0 * i
        if data[r + 5] != 1:      # an xz4 area (type 1); others (cylinders) aren't read here
            continue
        floor, height = struct.unpack_from("<2f", data, r + 8)
        points = struct.unpack_from("<8f", data, r + 20)
        out[data[r + 0x36]] = {"floor": floor, "height": height, "quad": [(points[2 * k], points[2 * k + 1]) for k in range(4)],
                               "trigger": data[r + 0x38]}
    return out


# While the crank turns, RE4 cuts to r202's camera 3 (CamCtrl.CutCall(3), back with Comeback(0) after): its room's camera file
# (the pack's CAM entry, cam_ctrl.h: "B40x", the cut, area and lerp counts, then 16 byte area-cut links whose +0xC points at the
# cut; a cut's +1 its number, +0x10 its key frames (u16), +0x20 the key count, +0x24 and +0x28 the eyes and the points looked at
# (16 bytes each on the PS2), +0x30 the fields of view)
CRANK_CUT = 3


def camera_cut(data, number):
    """{"keys": [{"frame", "eye_mm", "look_mm", "fov"}]} of a room's camera file's cut `number`"""
    if data[:3] != b"B40":
        raise ValueError("not a room camera file (B40x)")
    for i in range(data[5]):
        cut = struct.unpack_from("<I", data, 16 + 16 * i + 12)[0]
        if data[cut + 1] != number:
            continue
        frames_at, count = struct.unpack_from("<I", data, cut + 0x10)[0], struct.unpack_from("<i", data, cut + 0x20)[0]
        eyes, looks, _, fovs = struct.unpack_from("<4I", data, cut + 0x24)
        frames = struct.unpack_from(f"<{count}H", data, frames_at)
        return {"keys": [{"frame": frames[k], "eye_mm": list(struct.unpack_from("<3f", data, eyes + 16 * k)),
                          "look_mm": list(struct.unpack_from("<3f", data, looks + 16 * k)),
                          "fov": struct.unpack_from("<f", data, fovs + 4 * k)[0]} for k in range(count)]}
    raise ValueError(f"no camera cut {number}")


def sequence_speed(data):
    """the frames a game frame a SEQ steps its motion by (u16 count, then a 4 byte step each: u16 events, u16 the frame in 64ths),
    when it steps it evenly (a ValueError when not)"""
    count = struct.unpack_from("<H", data, 0)[0]
    frames = [struct.unpack_from("<H", data, 4 + 4 * k + 2)[0] / 64 for k in range(count)]
    steps = {round(b - a, 6) for a, b in zip(frames, frames[1:])}
    if len(steps) != 1:
        raise ValueError(f"a sequence stepping by {sorted(steps)}, not evenly")
    return steps.pop()


def crank_turn(data, step):
    """(last frame, [the crank's turn about its z at frames 0, step ... and the last, radians]) of its motion (one part)"""
    import re4_motion

    motion = re4_motion.Motion(data)
    if len(motion.joints) != 1 or motion.joints[0][2] != 0:
        raise ValueError(f"the crank's motion drives {len(motion.joints)} joints, not its one part")
    axes = motion.joints[0][3]
    frames = list(range(0, motion.last, step)) + [motion.last]
    if any(abs(axes[0].at(f)) > 1e-6 or abs(axes[1].at(f)) > 1e-6 for f in frames):
        raise ValueError("the crank's motion turns it about x or y too")
    return motion.last, [axes[2].at(f) for f in frames]


def crank_item(rooms):
    """the catalogue's item of the crank (CRANK): its model a BIN and a TPL of its room's pack"""
    entries = rooms.entries(CRANK["room"])
    if entries[CRANK["bin"]][0] != "BIN" or entries[CRANK["tpl"]][0] != "TPL":
        raise ValueError(f"{CRANK['room']} entries {CRANK['bin']} and {CRANK['tpl']} aren't a BIN and a TPL")
    speeds = [sequence_speed(entries[k][1]) for k in CRANK["player_speeds"]]
    area = scenario_areas(next(b for tag, b in entries if tag == "AEV"))[CRANK["area"]]
    if area["trigger"] != 8:
        raise ValueError(f"{CRANK['room']}'s area {CRANK['area']} isn't fired by the action key (its trigger {area['trigger']})")
    x0, y0, z0 = CRANK["pos_mm"]
    if speeds != [sequence_speed(entries[k][1]) for k in CRANK["crank_speeds"]]:
        raise ValueError("the crank's speeds aren't the player's")
    cut = camera_cut(next(b for tag, b in entries if tag == "CAM"), CRANK_CUT)
    camera = [{"frame": k["frame"], "fov": k["fov"], "eye_mm": [round(a - b, 1) for a, b in zip(k["eye_mm"], CRANK["pos_mm"])],
               "look_mm": [round(a - b, 1) for a, b in zip(k["look_mm"], CRANK["pos_mm"])]} for k in cut["keys"]]
    item = {"name": CRANK["name"], "label": CRANK["label"], "named": "r202.cpp's crank",
            "piece": {"room": CRANK["room"], "bin": CRANK["bin"], "tpl": CRANK["tpl"]}, "rooms": [CRANK["room"]],
            "behaviour": {"kind": "crank", "speeds": speeds, "axle_mm": round(y0 - area["floor"], 1),
                          "trigger_mm": [[round(x - x0, 1), round(z - z0, 1)] for x, z in area["quad"]],
                          "camera": camera, "evidence": CRANK["evidence"]}}
    points = [p for positions, *_ in model(rooms, item) for p in positions]
    item["triangles"] = sum(len(t) for *_, t, _ in model(rooms, item))
    item["size_mm"] = [round(max(p[k] for p in points) - min(p[k] for p in points)) for k in range(3)]
    return item


def id_names(decomp):
    """{etc id: its ETCMODEL_ID name}"""
    text = (decomp / "include" / "etc_model.h").read_text()
    block = text[text.index("enum ETCMODEL_ID {"):]
    block = block[:block.index("};")]
    return {int(n): name for name, n in re.findall(r"\bETC_(\w+)\s*=\s*(\d+),", block) if name != "ID_MAX"}


def label(name):
    """an English label of an ETCMODEL_ID name (WOODBOX_SML -> Wooden box small)"""
    words = []
    for w in name.split("_"):
        stem, number = re.fullmatch(r"([A-Z]+?)([0-9][0-9A-F]*)?", w).groups()
        words += [WORDS.get(stem, stem.lower())] + ([number.lower()] if number else [])
    text = " ".join(words)
    return text[:1].upper() + text[1:]


def catalog(packs, decomp):
    rooms = Rooms(packs)
    sources, names, door_bins, window_bins, rack_bins = texture_sources(decomp), id_names(decomp), doors(decomp), windows(decomp), racks(decomp)
    found = {}
    for room in rooms.names:
        for name, data in rooms.etc(room).items():
            if not name.endswith(".bin"):
                continue
            digest = hashlib.sha1(data).hexdigest()
            item = found.setdefault(name, {"bin": name, "sha1": digest, "rooms": []})
            if item["sha1"] != digest:
                raise ValueError(f"{name}: two different files of this name ({item['rooms'][0]} and {room})")
            item["rooms"].append(room)
    out = []
    for name, item in sorted(found.items()):
        if name in sources:
            (source, where) = sources[name]
        elif name[:-4] + ".tpl" in rooms.etc(item["rooms"][0]):
            # ETC_IRON_DOOR26 and 27 (et68, et69) were added on the PS2 and have no function in the GameCube decomp: their
            # archive's TPL of the same name, as each of the 96 BINs the decomp fetches with a TPL of their own name is
            source, where = ("tpl", name[:-4] + ".tpl"), "same-named TPL (no decomp function: a PS2 addition)"
        else:
            print(f"{name}: no etc model function of the decomp fetches it and no TPL is named like it: left out")
            continue
        archive = rooms.etc(item["rooms"][0])
        if source[0] == "tpl":
            texture = {"tpl": source[1]}
        else:
            eff = next((e for e in source[2] if e in archive and effect_model_tpl(archive[e], source[1]) is not None), None)
            if eff is None:
                print(f"{name}: effect model {source[1]:#x} isn't registered by {source[2]} in {item['rooms'][0]}: left out")
                continue
            texture = {"eff": eff, "efm": source[1]}
        bones, parts = re4_bin.read(archive[name])
        triangles = sum(len(p["tris"]) for p in parts)
        if triangles < 4:      # the unbroken windows' placeholders: one degenerate triangle (their glass is drawn otherwise)
            print(f"{name}: {triangles} triangles: left out")
            continue
        points = [v[0] for p in parts for v in p["verts"]]
        size = [round(max(p[k] for p in points) - min(p[k] for p in points)) for k in range(3)]
        etc_id = int(name[2:4], 16) if re.fullmatch(r"et[0-9a-f]{4}\.bin", name) else None
        kind = names.get(etc_id) if etc_id is not None else None
        out.append({"name": name[:-4], "bin": name, "texture": texture, "etc_id": etc_id, "id_name": kind,
                    "label": (label(kind) + ("" if name[4:6] == "00" else f" (part {int(name[4:6], 16)})")) if kind else name[:-4],
                    "evidence": where, "triangles": triangles, "bones": len(bones), "size_mm": size,
                    "rooms": item["rooms"], "sha1": item["sha1"]})
        # (not the parts a door function also fetches, such as Et09's obm4c00, nor the drop doors, which are kicked down, not
        # swung open: emdoor.cpp's type 2 "falling door ... opened by kicking")
        if name in door_bins and name.startswith("et") and "DOWN" not in (kind or ""):
            out[-1]["behaviour"] = {"kind": "door", "evidence": door_bins[name][0], "door_type": door_bins[name][1]}
        if name in window_bins:
            out[-1]["behaviour"] = {"kind": "window", **window_bins[name]}
        if name in rack_bins:
            out[-1]["behaviour"] = {"kind": "rack", **rack_bins[name]}
        if name == LEVER["bin"]:
            out[-1]["behaviour"] = {"kind": "lever", "evidence": LEVER["evidence"]}
    for room, number, name in SCENERY:
        smd = rooms.scenery(room)
        work = next((i for i, w in enumerate(smd["works"]) if w["bin"] == number), None)
        if work is None:
            raise ValueError(f"{room}: no work places scenery BIN {number}")
        w = smd["works"][work]
        item = {"name": f"{room[:-4]}_s{number:03d}", "label": name, "named": "by looking", "scenery": {"room": room, "bin": number,
                "work": work, "scale": list(w["scale"]), "tpl": w["tpl"]}, "rooms": [room]}
        points = [p for positions, *_ in model(rooms, item) for p in positions]
        item["triangles"] = sum(len(t) for *_, t, _ in model(rooms, item))
        item["size_mm"] = [round(max(p[k] for p in points) - min(p[k] for p in points)) for k in range(3)]
        out.append(item)
    out.append(crank_item(rooms))
    out.append(floor_switch_item(rooms))
    return out


# r212's floor switches (st2/r212.cpp, r212_SetSwitchInfo): four plates (the room's scenery works 0xD, 0xF, 0x10 and, on the PS2
# disc, 0x11 over area 4: the decomp's table names 0x12, which is the room's floor here), each pressed while the player, Ashley or
# one of the room's two armour statues (ETS id 0x30, ETC_YOROI, pushed as racks) is in its scenario area (2 to 5: SceAtCheckHitModel,
# a model in the area as AreaHitCheck finds it). A plate pressed sinks 60 mm at once with the room's sound 8 (RoomSeCall: SndCall
# block 6), and rises again with 9 when let go; a statue on one sinks 60 mm with it. All four pressed at once (hitNow & 0xF) sets
# the room's flag for good (RsfSet) and the shutter opens (r212_Puzzle)
FLOOR_SWITCH = {"room": "r212.dat", "work": 0xD, "area": 2, "sink_mm": 60.0,
                "sounds": {"bank": "r212.snd", "block": 6, "pressed": 8, "released": 9}, "evidence": "src/st2/r212.cpp:250"}


def floor_switch_item(rooms):
    """the catalogue's floor switch (FLOOR_SWITCH): the plate of work 0xD of r212's scenery, with its area (the plate-local quad,
    mm) and where it stands over its area's floor"""
    switch = FLOOR_SWITCH
    room = switch["room"]
    smd = rooms.scenery(room)
    w = smd["works"][switch["work"]]
    if any(abs(a) > 1e-6 for a in w["ang"]) or any(abs(k - 1.0) > 1e-6 for k in w["scale"]):
        raise ValueError(f"{room}: floor switch work {switch['work']:#x} is turned or scaled")
    area = scenario_areas(next(b for tag, b in rooms.entries(room) if tag == "AEV"))[switch["area"]]
    item = {"name": f"{room[:-4]}_s{w['bin']:03d}", "label": "Floor switch", "named": "by its code",
            "scenery": {"room": room, "bin": w["bin"], "work": switch["work"], "scale": list(w["scale"]), "tpl": w["tpl"]},
            "rooms": [room]}
    points = [p for positions, *_ in model(rooms, item) for p in positions]
    item["triangles"] = sum(len(t) for *_, t, _ in model(rooms, item))
    item["size_mm"] = [round(max(p[k] for p in points) - min(p[k] for p in points)) for k in range(3)]
    lowest = min(p[1] for p in points)
    item["behaviour"] = {"kind": "floor switch", "quad_mm": [[round(x - w["pos"][0], 1), round(z - w["pos"][2], 1)] for x, z in area["quad"]],
                         "height_mm": area["height"], "below_floor_mm": round(area["floor"] - (w["pos"][1] + lowest), 1),
                         "sink_mm": switch["sink_mm"], "sounds": switch["sounds"], "evidence": switch["evidence"]}
    return item


def texture_set(archive, texture):
    """[PIL image] of an object's TPL"""
    tpl = archive[texture["tpl"]] if "tpl" in texture else effect_model_tpl(archive[texture["eff"]], texture["efm"])
    return [re4_tpl.image(tpl, t) for t in re4_tpl.textures(tpl)]


def model(rooms, item, bone=None, without=False):
    """[(positions, normals, uvs, strips, triangles, texture image)] of a catalogued object, a texture each (RE4's millimetres,
    y up; the uvs as the texture's width and height, so 0..1 across it and beyond where it repeats). A part's texture is its
    part record's second byte, as the enemies' are (re4_enemies._parts). A scenery piece is its BIN at the scale its work gives it
    (not turned or moved: where it goes is the Studio's to say), textured by its work's TPL of the room's SMD. With `bone`, only
    the triangles whose corners all hang on that bone (their heaviest weight's), or with `without` all the others: the two
    split a model into a part that moves on its own and the rest"""
    if "piece" in item:
        entries = rooms.entries(item["piece"]["room"])
        tpl = entries[item["piece"]["tpl"]][1]
        images = [re4_tpl.image(tpl, t) for t in re4_tpl.textures(tpl)]
        b, scale = entries[item["piece"]["bin"]][1], (1.0, 1.0, 1.0)
    elif "scenery" in item:
        piece = item["scenery"]
        smd = rooms.scenery(piece["room"])
        tpl = smd["tpls"][piece["tpl"]]
        images = [re4_tpl.image(tpl, t) for t in re4_tpl.textures(tpl)]
        b, scale = smd["bins"][piece["bin"]], piece["scale"]
    else:
        archive = rooms.etc(item["rooms"][0])
        images = texture_set(archive, item["texture"])
        b, scale = archive[item["bin"]], (1.0, 1.0, 1.0)
    records = struct.unpack_from("<I", b, 0x0C)[0]
    groups = {}
    for i, p in enumerate(re4_bin.read(b)[1]):
        if not p["verts"]:
            continue
        t = b[records + 16 * i + 1]
        if t >= len(images):
            raise ValueError(f"{item['bin']}: part {i} names texture {t} of {len(images)}")
        positions, normals, uvs, strips, tris, _ = groups.setdefault(t, ([], [], [], [], [], images[t]))
        base = len(positions)
        positions += [tuple(c * k for c, k in zip(v[0], scale)) for v in p["verts"]]
        normals += [v[1] for v in p["verts"]]
        uvs += [(v[2][0] / 256, v[2][1] / 256) for v in p["verts"]]
        if bone is None:
            strips += [[base + i for i in s] for s in p["strips"]]
            tris += [tuple(base + i for i in t) for t in p["tris"]]
        else:
            on = [max(w, key=lambda bw: bw[1])[0] == bone if w else bone == 0 for w in p["weights"]] if p["weights"] else [bone == 0] * len(p["verts"])
            tris += [tuple(base + i for i in t) for t in p["tris"] if all(on[i] for i in t) != without]
    return list(groups.values())


MM_PER_UNIT = 10      # RE4's models are in millimetres (re4_bin); Outbreak's rooms in centimetres (a person 170 tall, Studio's viewport.js)


def room_geometry(rooms, item, bone=None, without=False):
    """the object as geometry for an Outbreak room object (bh_nbd.make_mesh_node): {"positions" in centimetres, standing on
    y 0 and centred on x and z as the Studio's own models are (objimport.js), "uvs", "triangles", "textures" [PIL image],
    "triangle_textures" (each triangle's texture's place in that list)}; `bone` and `without` as model's"""
    positions, uvs, triangles, textures, owners = [], [], [], [], []
    for pos, _, uv, _, tris, image in model(rooms, item, bone, without):
        base = len(positions)
        positions += pos
        uvs += uv
        triangles += [tuple(base + v for v in t) for t in tris]
        owners += [len(textures)] * len(tris)
        textures.append(image)
    lo = [min(p[k] for p in positions) for k in range(3)]
    hi = [max(p[k] for p in positions) for k in range(3)]
    # a door keeps RE4's origin, its hinge (every door model runs from x 0 to -1299 or so), a crank its axle and a lever its
    # handle's pivot: each turns about it
    turns = item.get("behaviour", {}).get("kind") in ("door", "crank", "lever")
    centre = (0.0, 0.0, 0.0) if turns else ((lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2)
    return {"positions": [tuple((p[k] - centre[k]) / MM_PER_UNIT for k in range(3)) for p in positions], "uvs": uvs,
            "triangles": triangles, "textures": textures, "triangle_textures": owners}


def sheet(packs, items, path, cell=220, cols=10):
    rooms = Rooms(packs)
    cells = []
    for item in items:
        got = [(pos, uvs, tris, image) for pos, _, uvs, _, tris, image in model(rooms, item)]
        tmp = Path(path).with_suffix(".cell.png")
        preview.render(got, str(tmp), size=cell, yaw_list=(30,))
        cells.append((f"{item['name']} {item['label']}", Image.open(tmp).copy()))
        tmp.unlink()
    out = Image.new("RGB", (cell * cols, cell * math.ceil(len(cells) / cols)), (20, 20, 24))
    draw = ImageDraw.Draw(out)
    for k, (text, image) in enumerate(cells):
        x, y = (k % cols) * cell, (k // cols) * cell
        out.paste(image, (x, y))
        draw.text((x + 4, y + 4), text[:34], fill=(255, 255, 0))
    out.save(path)
    return len(cells)


def main(argv):
    if len(argv) != 5 or argv[1] not in ("catalog", "sheet"):
        print(__doc__)
        return 1
    packs = Packs(argv[2])
    if argv[1] == "catalog":
        items = catalog(packs, Path(argv[3]))
        Path(argv[4]).write_text(json.dumps(items, indent=1))
        print(len(items), "objects")
    else:
        print(sheet(packs, json.loads(Path(argv[3]).read_text()), argv[4]), "objects rendered")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
