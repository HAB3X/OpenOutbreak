#!/usr/bin/env python3
"""Leon's motions (Resident Evil 4: his pack, pl00.dat, and the rooms' etc archives) on Outbreak's player characters, put in
Kevin's motion banks.

    re4_player_motion.py RE4_ISO OUT_DIR      each motion baked for Kevin (ID_lower.bin, ID_upper.bin)

Leon's skeleton's first 34 bones are laid out as the Ganados' are (0 the pelvis, 1-4 the spine, neck and head, 5-10 and
11-16 the arms on -x and +x, 17 the legs' root, 18-21 and 22-25 the legs: their bind places read so from pl00.dat entry 0),
and Kevin's costume's 22 body nodes as an Outbreak enemy's (P00_00.nbd's AHI: two roots, the hips at 110 cm, the pelvis, the
legs on +x and -x from node 4 and 7, the spine 10 and 11, the arms on +x and -x from 12 and 16, the neck 20 and the head 21,
every node without a rest turn). So outbreak_enemy's layout bakes a Leon motion onto Kevin node for node: world matrices
from re4_motion.posed, each node's turn relative to its parent's, Rz * Ry * Rx, whole-number keys, the upper body cut to
the 12 tracks a player's upper body motion has, the travel forward from the planted foot in node 1. The hips' place is
scaled from Leon's pelvis height to Kevin's hips (114 to 110 cm), so Kevin's feet stay on the floor. Node 1's travel is left
out: RE4 moves Leon by a motion's null joint (motion.cpp's MotionAddSpeed), never by his feet, and the runtime does that.

Kevin's motion banks are romdata.afs's pl00_tbl.bin and pl00_pc_NNN.bin (22 of them; pl00_pc_000.bin is his bank 2 in the bar).
A player bank keeps five entries per motion id (lower body, upper body, face, two hands; the loaded bank's byte +1 is 5
(0x4A8180 in the bar) and its id-to-index halfwords step by 5), id = table * 100 + group, and the game's bank loader (GAME.BIN
0x1D4880) makes a handle for every entry that isn't -1, whatever Kevin's action table names: pl00_pc_000.bin's ids are exactly
the 100-107, 300-302 and 370-379 Kevin has in the bar. So each motion goes in as a new id (KEVIN_MOTIONS), free in all 22 banks
and named by none of Kevin's actions (0x6DE230 in File 1's memory): its lower and upper body motions added at the end of each
bank (word aligned, as the banks' motions are), the id's group naming them and its face and hands left -1, as groups 100-102 are
on the disc. Nothing else in a bank moves.
"""
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import bh_archive as archive  # noqa: E402
import bh_motion  # noqa: E402
import outbreak_enemy  # noqa: E402
import re4_bin  # noqa: E402
import re4_motion  # noqa: E402
import re4_objects  # noqa: E402

LEON_PACK = "pl00.dat"
LEON_MODEL = 0
# emdoor.cpp plemDoorOpen: Leon plays the player archive's motion 0x1E while the door plays 0x1F; the PS2 pack's entries are
# the decomp's numbers less 4 (re4_objects.DOOR_MOTION)
DOOR_OPEN = 0x1E - 4
# Kevin's motion ids for them, table * 100 + group: table 1's groups 20, 22 and 23, -1 in pl00_tbl.bin and all 21 pl00_pc_NNN.bin
# banks (their table 1 has 200 entries, 40 groups) and named by none of the 580 entries of Kevin's action table (0x6DE230-
# 0x6DFD60, read from the bar's memory: it names 100-109, 115, 121 and 150-186 of table 1). Each: where Leon's motion is, a
# pack's entry or a room etc archive's file
KEVIN_DOOR_MOTION = 120
KEVIN_MOTIONS = {KEVIN_DOOR_MOTION: ("pack", DOOR_OPEN),
                 122: ("etc", re4_objects.VAULTS["back"]["motion"]),
                 123: ("etc", re4_objects.VAULTS["front"]["motion"])}
VAULT_MOTIONS = {"back": 122, "front": 123}
GROUP = 5                   # a player bank's entries per motion id: lower body, upper body, face, two hands
KEVIN_HIPS = 110.0          # P00_00.nbd node 2's height (cm)
UPPER_TRACKS = 12           # a player's upper body motion: nodes 10-21 (Kevin's banks)


def leon(packs):
    """Leon's bones (re4_bin.read's) and his pack's entries"""
    entries = re4_objects.pack_entries(next(node for n, node in packs.members if n == LEON_PACK and node.size).read())
    return re4_bin.read(entries[LEON_MODEL][1])[0], entries


def leon_motion(packs, source):
    """the FCV of Leon's motion at `source` (KEVIN_MOTIONS')"""
    kind, where = source
    if kind == "etc":
        return re4_objects.vault_motion(re4_objects.Rooms(packs), where)
    tag, data = leon(packs)[1][where]
    if tag != "FCV":
        raise ValueError(f"{LEON_PACK} entry {where} is a {tag}, not a motion")
    return data


def for_kevin(packs, data, step=2):
    """(lower, upper) bh_motion.Motion of Leon's motion `data` (an FCV) on Kevin's skeleton"""
    bones = leon(packs)[0]
    layout = outbreak_enemy.nodes(bones)
    lower, upper = outbreak_enemy.motions(layout, bones, re4_motion.Motion(data), step=step, whole=True, upper_tracks=UPPER_TRACKS)
    pelvis = re4_bin.joint(bones, 0)[1] / 10
    return _for_kevin_lower(lower, KEVIN_HIPS / pelvis), upper


def _for_kevin_lower(motion, ratio):
    """the lower body motion with node 1's travel left out and node 2's place (the hips') scaled by `ratio`"""
    tracks = [list(t) for t in motion.tracks]
    tracks[1] = []
    scaled = []
    for c in tracks[2]:
        if c.kind[0] != "place":
            scaled.append(c)
            continue
        values = [(k[0] * c.unit * ratio, k[1]) for k in c.keys]
        scaled.append(bh_motion.Channel.made11(c.bit, values) if c.layout == 0x11 else bh_motion.Channel.made21(c.bit, values))
    tracks[2] = scaled
    return bh_motion.Motion.made(tracks)


def kevin_motions(packs):
    """{motion id: (lower, upper) bh_motion.Motion} of KEVIN_MOTIONS"""
    return {motion_id: for_kevin(packs, leon_motion(packs, source)) for motion_id, source in KEVIN_MOTIONS.items()}


def kevin_banks(game, packs):
    """{("romdata.afs", member): bytes} of Kevin's motion banks with KEVIN_MOTIONS added"""
    motions = {motion_id: tuple(m.encode() for m in pair) for motion_id, pair in kevin_motions(packs).items()}
    out = {}
    for name, node in archive.Archive(game).open("/NETBIO00.DAT/romdata.afs").members():
        low = name.lower()
        if not (low == "pl00_tbl.bin" or low.startswith("pl00_pc_")):
            continue
        data = bytearray(node.read())
        for motion_id, (lower, upper) in motions.items():
            table, group = divmod(motion_id, 100)
            at, count = bh_motion.tables(data)[table]
            if count < GROUP * (group + 1):
                raise ValueError(f"{name}: table {table} has {count} entries, no motion {motion_id}")
            first = at + 4 * GROUP * group
            if any(o != -1 for o in struct.unpack_from(f"<{GROUP}i", data, first)):
                raise ValueError(f"{name}: motion {motion_id} is taken")
            data += bytes(-len(data) % 4)
            struct.pack_into("<2i", data, first, len(data), len(data) + len(lower))
            data += lower + upper
        out[("romdata.afs", name)] = bytes(data)
    return out


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 1
    from re4_enemies import Packs

    packs = Packs(argv[1])
    out = Path(argv[2])
    out.mkdir(parents=True, exist_ok=True)
    for motion_id, (lower, upper) in kevin_motions(packs).items():
        print(f"{motion_id} ({KEVIN_MOTIONS[motion_id]}): {len(lower.tracks)} + {len(upper.tracks)} tracks, {lower.size} + {upper.size} "
              f"bytes, {max(lower.last, upper.last)} frames")
        (out / f"{motion_id}_lower.bin").write_bytes(lower.encode())
        (out / f"{motion_id}_upper.bin").write_bytes(upper.encode())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
