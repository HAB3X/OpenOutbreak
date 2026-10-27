#!/usr/bin/env python3
"""Reads the games' motion banks (romdata.afs's eNN_tbl.bin for enemy type NN, and the like): key-framed curves for a
model's skeleton nodes (the AHI's).

    bh_motion.py GAME MEMBER      the bank's tables and each motion's tracks, e.g. file1 e01_tbl.bin

Found from the files (File 1's e01_tbl.bin, the zombie's) and checked by posing E01_00.NBD with them (a lunge and grab, a
fall onto the back, arms raised to grab; nothing from the games' code yet):
- the bank: u32 0, u32 n, u32 unk_0x08, u32 where a list of n motions is, then seven tables, each a u32 count and where
  its count u32 offsets of motions are (-1 none). Every enemy bank on File 1 reads so (e01: 2 at 0x48, tables of 120,
  20, 100, 120 and 40 from 0x50).
- which motion an enemy plays: its record (File 1 0x3FFCA0 + n * 0xD90) holds its action at +0x520 (u16) and its banks'
  places from +0x514; the game's set-action code (GAME.BIN 0x578250) looks the action up in a 12 byte entry of its kind's
  table (pointers at 0x6F4B70, a kind by the record's +3 byte): byte 0 the bank (+0x514 + 4 * it), the s16 at +8 the
  motion, numbered table * 100 + pair: the pair's lower body motion is the table's entry 2 * pair, its upper 2 * pair + 1.
  The zombie (kind 1): walking (action 5) 110, standing (1) 101, a lunge (8) 113, coming in (82) 411, hit (20) 301,
  knocked back (41) 319, lying (51) 342, waiting (97) 506 (seen in the bar: the action against its speed and hit points).
- a motion: 20 bytes [0x80000001 (its keys floats) or 0x80000002 (whole numbers), track count, size, unk_0x0C,
  unk_0x10] (both discs: 1823 motions of float keys, all 1; 90949 of whole-number keys, all 2; none mixed), then a track per skeleton node in order. A
  motion moves either the lower body (10 tracks: nodes 0-9, the root and the legs) or the upper (12 or 13 tracks: nodes
  10-21 or 10-22); the tables hold them in pairs, lower then upper.
- a track: a node [flags (0x80000000 and its channels' bits), count, size] (12 bytes) of `count` channels; the bits: 1, 2, 4 scale x y z,
  8, 16, 32 turn x y z, 64, 128, 256 place x y z.
- a channel: [flags (0x80000000, bits 16-23 its key layout, the low bits its channel), key count, size], then the keys:
  0x11 (s16 value, u16 frame), 0x21 (float value, float frame), 0x12 (s16 value, u16 frame, s16 in and out tangents), 0x22 (four floats: value, frame,
  in and out tangents). Whole-number values are 1/16384ths of a turn, 1/16ths of a centimetre and 1/16ths of a scale (16 the
  most common scale key, 1.0): four bits of fraction, and in the bar Kevin's arms turned by 4096 hang straight down, a
  quarter turn, his standing motion's arms down at 1/16384 and near a T-pose at 1/65536; floats are radians and
  centimetres (the zombie's root at 107.6 cm, his hips at 110). Between keys: the cubic Hermite curve, the tangents per
  frame; 0x11 and 0x21 are straight lines; past the last key the value holds.
"""
import math
import struct
import sys

import bh_archive as archive

TURN = 2 * math.pi / 16384
PLACE = 1 / 16
LAYOUTS = {0x11: "<hH", 0x21: "<2f", 0x12: "<hHhh", 0x22: "<4f"}
FIELDS = {layout: len(struct.unpack(form, bytes(struct.calcsize(form)))) for layout, form in LAYOUTS.items()}
CHANNELS = {1: ("scale", 0), 2: ("scale", 1), 4: ("scale", 2), 8: ("turn", 0), 16: ("turn", 1), 32: ("turn", 2),
            64: ("place", 0), 128: ("place", 1), 256: ("place", 2)}


class Channel:
    def __init__(self, data, at):
        flags, count, size = struct.unpack_from("<III", data, at)
        self.bit, self.layout = flags & 0xFFFF, (flags >> 16) & 0xFF
        self.kind = CHANNELS[self.bit]
        if flags >> 24 != 0x80 or self.layout not in LAYOUTS:
            raise ValueError(f"channel at {at:#x}: flags {flags:#x}, not as seen")
        form = LAYOUTS[self.layout]
        step = struct.calcsize(form)
        if size != 12 + step * count:
            raise ValueError(f"channel at {at:#x}: size {size}, not its {count} keys'")
        self.keys = [struct.unpack_from(form, data, at + 12 + step * k) for k in range(count)]
        if FIELDS[self.layout] == 2:
            self.keys = [(*k, None, None) for k in self.keys]
        whole = self.layout >> 4 == 1
        self.unit = 1.0 if not whole else TURN if self.kind[0] == "turn" else PLACE if self.kind[0] == "place" else 1.0
        self.last = self.keys[-1][1]

    def encode(self):
        form = LAYOUTS[self.layout]
        keys = b"".join(struct.pack(form, *k[:FIELDS[self.layout]]) for k in self.keys)
        return struct.pack("<III", 0x80000000 | self.layout << 16 | self.bit, len(self.keys), 12 + len(keys)) + keys

    @classmethod
    def made(cls, bit, keys):
        """a channel of float keys [(value, frame, in tangent, out tangent)] (radians, centimetres; tangents per frame)"""
        c = cls.__new__(cls)
        c.bit, c.layout, c.kind, c.unit = bit, 0x22, CHANNELS[bit], 1.0
        c.keys = [tuple(float(v) for v in k) for k in keys]
        c.last = c.keys[-1][1]
        return c

    @classmethod
    def made11(cls, bit, keys):
        """a channel of keys [(value, frame)] (radians, centimetres) kept as whole numbers joined by straight lines (layout
        0x11: 1/16384ths of a turn, 1/16ths of a centimetre), half the room of floats"""
        c = cls.__new__(cls)
        c.bit, c.layout, c.kind = bit, 0x11, CHANNELS[bit]
        c.unit = TURN if c.kind[0] == "turn" else PLACE if c.kind[0] == "place" else 1.0
        c.keys = [(max(-32768, min(32767, round(v / c.unit))), int(round(f)), None, None) for v, f in keys]
        c.last = c.keys[-1][1]
        return c

    @classmethod
    def made21(cls, bit, keys):
        """a channel of float keys [(value, frame)] joined by straight lines (layout 0x21)"""
        c = cls.made(bit, [(v, f, 0.0, 0.0) for v, f in keys])
        c.layout, c.keys = 0x21, [(float(v), float(f), None, None) for v, f in keys]
        return c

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
        self.at, self.kind = at, flags & 0xFF
        if flags not in (0x80000001, 0x80000002):
            raise ValueError(f"motion at {at:#x}: flags {flags:#x}")
        self.unk = struct.unpack_from("<2I", data, at + 12)
        self.tracks, p = [], at + 20
        for _ in range(count):
            tflags, tcount, tsize = struct.unpack_from("<III", data, p)
            channels, q = [], p + 12
            for _ in range(tcount):
                channels.append(Channel(data, q))
                q += struct.unpack_from("<I", data, q + 8)[0]
            if tflags != 0x80000000 | sum(c.bit for c in channels):
                raise ValueError(f"motion at {at:#x}: a track's flags {tflags:#x} aren't its channels'")
            self.tracks.append(channels)
            p += tsize
        if p != at + self.size:
            raise ValueError(f"motion at {at:#x}: its tracks end at {p:#x}, not at its size")
        self.last = max((c.last for t in self.tracks for c in t), default=0)

    def encode(self):
        tracks = b""
        for channels in self.tracks:
            body = b"".join(c.encode() for c in channels)
            tracks += struct.pack("<III", 0x80000000 | sum(c.bit for c in channels), len(channels), 12 + len(body)) + body
        return struct.pack("<5I", 0x80000000 | self.kind, len(self.tracks), 20 + len(tracks), *self.unk) + tracks

    @classmethod
    def made(cls, tracks):
        """a motion of `tracks` (one a node, in order: [Channel]), the head's unknown words 0 as in every bank"""
        floats = {c.layout >> 4 == 2 for t in tracks for c in t}
        if len(floats) > 1:
            raise ValueError("a motion's keys are all floats or all whole numbers (the head says which)")
        m = cls.__new__(cls)
        m.kind, m.unk, m.tracks = 1 if floats == {True} else 2, (0, 0), tracks
        m.size = len(m.encode())
        m.last = max((c.last for t in tracks for c in t), default=0)
        return m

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


def rebuilt(data, replace):
    """The bank `data` with motions replaced: `replace` maps a motion's offset in the bank to its new Motion (every table
    entry naming that offset gets it; one Motion given for several offsets is laid out once). The motions are laid out again where they were (one after another, as on the discs)
    in their old order, the tables' offsets made to follow; everything else in the bank stays where it is (pl00_pc_000.bin
    has 20 KB after its motions, unk what). A ValueError when the new motions don't fit the old ones' room"""
    offsets = sorted({o for at, count in tables(data) for o in struct.unpack_from(f"<{count}i", data, at) if o != -1})
    start, end = offsets[0], offsets[-1] + Motion(data, offsets[-1]).size
    body, moved, placed = bytearray(), {}, {}
    for o in offsets:
        motion = replace.get(o)
        if motion is not None and id(motion) in placed:     # one motion given for several: laid out once
            moved[o] = placed[id(motion)]
            continue
        moved[o] = start + len(body)
        if motion is not None:
            placed[id(motion)] = moved[o]
        body += (motion or Motion(data, o)).encode()
    if len(body) > end - start:
        raise ValueError(f"the motions need {len(body)} bytes, they had {end - start}")
    out = bytearray(data[:start]) + body + bytes(end - start - len(body)) + data[end:]
    for at, count in tables(data):
        for i in range(count):
            o = struct.unpack_from("<i", out, at + 4 * i)[0]
            if o != -1:
                struct.pack_into("<i", out, at + 4 * i, moved[o])
    return bytes(out)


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
