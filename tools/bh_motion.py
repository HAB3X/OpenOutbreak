#!/usr/bin/env python3
"""Reads the games' motion banks (romdata.afs's eNN_tbl.bin for enemy type NN, and the like): key-framed curves for a
model's skeleton nodes (the AHI's).

    bh_motion.py GAME MEMBER      the bank's tables and each motion's tracks, e.g. file1 e01_tbl.bin

Found from the files (File 1's e01_tbl.bin, the zombie's) and checked by posing E01_00.NBD with them (a lunge and grab, a
fall onto the back, arms raised to grab; nothing from the games' code yet):
- the bank: u32 0, u32 n, u32 unk_0x08, u32 where a list of n motions is, then seven tables, each a u32 count and where
  its count u32 offsets of motions are (-1 none). Every enemy bank on File 1 reads so (e01: 2 at 0x48, tables of 120,
  20, 100, 120 and 40 from 0x50).
- a motion: 20 bytes [0x80000002 or 0x80000001 (unk: what the 1 and 2 mean), track count, size, unk_0x0C, unk_0x10], then a track per skeleton node in order. A
  motion moves either the lower body (10 tracks: nodes 0-9, the root and the legs) or the upper (12 or 13 tracks: nodes
  10-21 or 10-22); the tables hold them in pairs, lower then upper.
- a track: a node [flags, count, size] (12 bytes) of `count` channels; its flags' low bits say which: 1, 2, 4 scale x y z,
  8, 16, 32 turn x y z, 64, 128, 256 place x y z.
- a channel: [flags (bits 16-23 its key layout, the low bits its channel), key count, size], then the keys:
  0x11 (s16 value, u16 frame), 0x21 (float value, float frame), 0x12 (s16 value, u16 frame, s16 in and out tangents), 0x22 (four floats: value, frame,
  in and out tangents). Whole-number values are 1/65536ths of a turn and 1/16ths of a centimetre; floats are radians and
  centimetres (the zombie's root at 107.6 cm, his hips at 110). Between keys: the cubic Hermite curve, the tangents per
  frame; 0x11 and 0x21 are straight lines; past the last key the value holds.
"""
import math
import struct
import sys

import bh_archive as archive

TURN = 2 * math.pi / 65536
PLACE = 1 / 16
CHANNELS = {1: ("scale", 0), 2: ("scale", 1), 4: ("scale", 2), 8: ("turn", 0), 16: ("turn", 1), 32: ("turn", 2),
            64: ("place", 0), 128: ("place", 1), 256: ("place", 2)}


class Channel:
    def __init__(self, data, at):
        flags, count, size = struct.unpack_from("<III", data, at)
        self.kind, self.layout = CHANNELS[flags & 0xFFFF], (flags >> 16) & 0xFF
        body = at + 12
        if self.layout == 0x11:
            self.keys = [(*struct.unpack_from("<hH", data, body + 4 * k), None, None) for k in range(count)]
        elif self.layout == 0x21:
            self.keys = [(*struct.unpack_from("<2f", data, body + 8 * k), None, None) for k in range(count)]
        elif self.layout == 0x12:
            self.keys = [struct.unpack_from("<hHhh", data, body + 8 * k) for k in range(count)]
        elif self.layout == 0x22:
            self.keys = [struct.unpack_from("<4f", data, body + 16 * k) for k in range(count)]
        else:
            raise ValueError(f"channel at {at:#x}: key layout {self.layout:#x}, not one seen")
        whole = self.layout >> 4 == 1
        self.unit = 1.0 if not whole else TURN if self.kind[0] == "turn" else PLACE if self.kind[0] == "place" else 1.0
        self.last = self.keys[-1][1]

    def at(self, frame):
        k = self.keys
        if frame <= k[0][1]:
            return k[0][0] * self.unit
        if frame >= k[-1][1]:
            return k[-1][0] * self.unit
        for (v0, f0, _, out0), (v1, f1, in1, _) in zip(k, k[1:]):
            if f0 <= frame <= f1:
                t = (frame - f0) / (f1 - f0)
                if out0 is None:
                    return (v0 + (v1 - v0) * t) * self.unit
                t2, t3, span = t * t, t * t * t, f1 - f0
                return ((2 * t3 - 3 * t2 + 1) * v0 + (t3 - 2 * t2 + t) * out0 * span + (-2 * t3 + 3 * t2) * v1
                        + (t3 - t2) * in1 * span) * self.unit


class Motion:
    """`tracks`: a list (one a node, in order) of [Channel]"""

    def __init__(self, data, at):
        flags, count, self.size = struct.unpack_from("<III", data, at)
        self.kind = flags & 0xFF
        if flags not in (0x80000001, 0x80000002):
            raise ValueError(f"motion at {at:#x}: flags {flags:#x}")
        self.tracks, p = [], at + 20
        for _ in range(count):
            tflags, tcount, tsize = struct.unpack_from("<III", data, p)
            channels, q = [], p + 12
            for _ in range(tcount):
                channels.append(Channel(data, q))
                q += struct.unpack_from("<I", data, q + 8)[0]
            self.tracks.append(channels)
            p += tsize
        if p != at + self.size:
            raise ValueError(f"motion at {at:#x}: its tracks end at {p:#x}, not at its size")
        self.last = max((c.last for t in self.tracks for c in t), default=0)

    def pose(self, frame, first_node=0):
        """{node: {"turn": [x, y, z] radians, "place": [...], "scale": [...]}} (None where a channel is missing)"""
        out = {}
        for i, channels in enumerate(self.tracks):
            for c in channels:
                out.setdefault(first_node + i, {}).setdefault(c.kind[0], [None, None, None])[c.kind[1]] = c.at(frame)
        return out


def tables(data):
    """[(where, count)] of the bank's lists of motion offsets: the first list, then the seven tables"""
    n, _, first = struct.unpack_from("<3I", data, 4)
    pairs = struct.unpack_from("<14I", data, 16)
    return [(first, n)] + [(pairs[2 * k + 1], pairs[2 * k]) for k in range(7)]


def bank(data):
    """[(list, index, Motion)] of the bank's motions (list 0 the first list, 1-7 the tables)"""
    out = []
    for t, (at, count) in enumerate(tables(data)):
        for i, offset in enumerate(struct.unpack_from(f"<{count}i", data, at)):
            if offset != -1:
                out.append((t, i, Motion(data, offset)))
    return out


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 1
    members = archive.Archive(argv[1]).open("/NETBIO00.DAT/romdata.afs").members()
    data = next(node for name, node in members if name == argv[2]).read()
    for t, i, m in bank(data):
        print(f"list {t} motion {i}: {len(m.tracks)} tracks, frames 0-{m.last:g}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
