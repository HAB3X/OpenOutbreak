#!/usr/bin/env python3
"""Leon's motions (Resident Evil 4, pl00.dat) on Outbreak's player characters, put in Kevin's motion banks.

    re4_player_motion.py RE4_ISO OUT_DIR      the door-open motion baked for Kevin (door_lower.bin, door_upper.bin)

Leon's skeleton's first 34 bones are laid out as the Ganados' are (0 the pelvis, 1-4 the spine, neck and head, 5-10 and
11-16 the arms on -x and +x, 17 the legs' root, 18-21 and 22-25 the legs: their bind places read so from pl00.dat entry 0),
and Kevin's costume's 22 body nodes as an Outbreak enemy's (P00_00.nbd's AHI: two roots, the hips at 110 cm, the pelvis, the
legs on +x and -x from node 4 and 7, the spine 10 and 11, the arms on +x and -x from 12 and 16, the neck 20 and the head 21,
every node without a rest turn). So outbreak_enemy's layout bakes a Leon motion onto Kevin node for node: world matrices
from re4_motion.posed, each node's turn relative to its parent's, Rz * Ry * Rx, whole-number keys, the upper body cut to
the 12 tracks a player's upper body motion has, the travel forward from the planted foot in node 1. The hips' place is
scaled from Leon's pelvis height to Kevin's hips (114 to 110 cm), so Kevin's feet stay on the floor.

Kevin's motion banks are romdata.afs's pl00_tbl.bin and pl00_pc_NNN.bin (22 of them; pl00_pc_000.bin is his bank 2 in the
bar). A player bank keeps five entries per motion id (lower body, upper body, face, two hands; the loaded bank's byte +1 is 5
(0x4A8180 in the bar) and its id-to-index halfwords step by 5), id = table * 100 + group, and the game's bank loader (GAME.BIN 0x1D4880) makes a
handle for every entry that isn't -1, whatever Kevin's action table names: pl00_pc_000.bin's ids are exactly the 100-107,
300-302 and 370-379 Kevin has in the bar. So the motion goes in as a new id, KEVIN_DOOR_MOTION, free in all 22 banks and
named by none of Kevin's actions (0x6DE230 in File 1's memory): its lower and upper body motions added at the end of each
bank (word aligned, as the banks' motions are), the id's group naming them and its face and hands left -1, as groups 100-102
are on the disc. Nothing else in a bank moves.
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
# Kevin's motion id table * 100 + group: table 1's group 20, -1 in pl00_tbl.bin and all 21 pl00_pc_NNN.bin banks (their table 1
# has 200 entries, 40 groups) and named by none of the 580 entries of Kevin's action table (0x6DE230-0x6DFD60)
KEVIN_DOOR_MOTION = 120
GROUP = 5                   # a player bank's entries per motion id: lower body, upper body, face, two hands
KEVIN_HIPS = 110.0          # P00_00.nbd node 2's height (cm)
UPPER_TRACKS = 12           # a player's upper body motion: nodes 10-21 (Kevin's banks)


def leon(packs):
    """Leon's bones (re4_bin.read's) and his pack's entries"""
    entries = re4_objects.pack_entries(next(node for n, node in packs.members if n == LEON_PACK and node.size).read())
    return re4_bin.read(entries[LEON_MODEL][1])[0], entries


def for_kevin(packs, entry, step=2):
    """(lower, upper) bh_motion.Motion of Leon's motion `entry` (an FCV of pl00.dat) on Kevin's skeleton"""
    bones, entries = leon(packs)
    tag, data = entries[entry]
    if tag != "FCV":
        raise ValueError(f"{LEON_PACK} entry {entry} is a {tag}, not a motion")
    layout = outbreak_enemy.nodes(bones)
    lower, upper = outbreak_enemy.motions(layout, bones, re4_motion.Motion(data), step=step, whole=True, upper_tracks=UPPER_TRACKS)
    pelvis = re4_bin.joint(bones, 0)[1] / 10
    return _hips_scaled(lower, KEVIN_HIPS / pelvis), upper


def _hips_scaled(motion, ratio):
    """the motion with node 2's place (the hips') scaled by `ratio`"""
    tracks = [list(t) for t in motion.tracks]
    scaled = []
    for c in tracks[2]:
        if c.kind[0] != "place":
            scaled.append(c)
            continue
        values = [(k[0] * c.unit * ratio, k[1]) for k in c.keys]
        scaled.append(bh_motion.Channel.made11(c.bit, values) if c.layout == 0x11 else bh_motion.Channel.made21(c.bit, values))
    tracks[2] = scaled
    return bh_motion.Motion.made(tracks)


def kevin_banks(game, packs, entry, motion_id=KEVIN_DOOR_MOTION):
    """{("romdata.afs", member): bytes} of Kevin's motion banks with Leon's motion `entry` added as `motion_id`"""
    lower, upper = (m.encode() for m in for_kevin(packs, entry))
    table, group = divmod(motion_id, 100)
    out = {}
    for name, node in archive.Archive(game).open("/NETBIO00.DAT/romdata.afs").members():
        low = name.lower()
        if not (low == "pl00_tbl.bin" or low.startswith("pl00_pc_")):
            continue
        data = bytearray(node.read())
        at, count = bh_motion.tables(data)[table]
        if count < GROUP * (group + 1):
            raise ValueError(f"{name}: table {table} has {count} entries, no motion {motion_id}")
        first = at + 4 * GROUP * group
        if any(o != -1 for o in struct.unpack_from(f"<{GROUP}i", data, first)):
            raise ValueError(f"{name}: motion {motion_id} is taken")
        data += bytes(-len(data) % 4)
        struct.pack_into("<2i", data, first, len(data), len(data) + len(lower))
        out[("romdata.afs", name)] = bytes(data + lower + upper)
    return out


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 1
    from re4_enemies import Packs

    packs = Packs(argv[1])
    lower, upper = for_kevin(packs, DOOR_OPEN)
    print(f"Leon's door-open motion for Kevin: {len(lower.tracks)} + {len(upper.tracks)} tracks, {lower.size} + {upper.size} bytes, "
          f"{max(c.last for t in lower.tracks for c in t)} frames")
    banks = kevin_banks("file1", packs, DOOR_OPEN)
    print(f"{len(banks)} banks given motion {KEVIN_DOOR_MOTION}")
    out = Path(argv[2])
    out.mkdir(parents=True, exist_ok=True)
    (out / "door_lower.bin").write_bytes(lower.encode())
    (out / "door_upper.bin").write_bytes(upper.encode())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
