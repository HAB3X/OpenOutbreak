#!/usr/bin/env python3
"""A room's ceilings for the RE4 enemies that walk them (em2d, the Novistador: Em2dGetCeiling, ToCeiling and C_Wait ask what
is over it, as RE4's SatMgr.hitCheck answers from its rooms' collision). Outbreak's collision files have walls and ground, no
ceiling; the room's own model has its ceilings where the camera sees them (measured: 32% of the bar's floor, at 3.5-4 m, and
29% of File 2's r0400300). So a room's ceiling is the room model's near-flat triangles over its floor (bh_nbd.room_triangles),
and where the model has none, a height the Studio gives the room (the room edit's "ceiling", in the room's units), else none.

    re4_ceilings.py GAME SCENARIO ROOM         the ceiling triangles a room's model gives, e.g. file1 1 r0010100

Written for the runtime as PACK/ceilings/wNNNMM00.bin (src/re4_ceilings.h reads it), little endian: the room's walls file's
first 40 bytes (its header: the runtime knows the room by them), a word 1 and the Studio's height (a float) or 0 and 0, the
triangles' count, then each triangle as 13 floats: three corners (x, y, z), the plane's normal (pointing down) and d
(n . p + d = 0).
"""
import math
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
import bh_archive as archive  # noqa: E402
import bh_collision  # noqa: E402
import bh_nbd  # noqa: E402

FLAT = 0.7          # a ceiling triangle's normal within 45 degrees of straight up or down
OVER_FLOOR = 150.0  # its lowest corner this far over the room's lowest floor (tables and counters are under it)


def _member(game, scenario, name):
    disc = archive.Archive(game)
    for dat in ("/NETBIO00.DAT", "/NETBIO01.DAT"):
        try:
            return disc.open(f"{dat}/r{scenario:03d}.afs/{name}").read()
        except FileNotFoundError:
            continue
    raise ValueError(f"{name}: not on the disc")


def triangles(model, floor):
    """[(corners, normal, d)] of a room model's (an .nbd's bytes) ceiling triangles: near flat, over `floor` + OVER_FLOOR, the
    normal turned to point down"""
    out = []
    for t in bh_nbd.room_triangles(model):
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = t
        if min(ay, by, cy) < floor + OVER_FLOOR:
            continue
        ux, uy, uz, vx, vy, vz = bx - ax, by - ay, bz - az, cx - ax, cy - ay, cz - az
        n = (uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx)
        length = math.sqrt(sum(k * k for k in n))
        if length < 1e-6 or abs(n[1]) / length < FLAT:
            continue
        sign = -1.0 if n[1] > 0 else 1.0
        n = tuple(sign * k / length for k in n)
        out.append((t, n, -(n[0] * ax + n[1] * ay + n[2] * az)))
    return out


def ceiling_bytes(game, scenario, room, studio_height=None):
    """The runtime's ceiling file of room `room` ("r0010100"): its walls file's header, the Studio's height, the model's triangles"""
    walls = _member(game, scenario, f"w{room[1:]}.bin")
    ground = bh_collision.Collision(_member(game, scenario, f"g{room[1:]}.bin"))
    floor = min(v[1] for t in ground.triangles for v in t.p) if ground.triangles else 0.0
    found = triangles(_member(game, scenario, f"{room}.nbd"), floor)
    out = bytearray(walls[:40])
    out += struct.pack("<If", 1 if studio_height is not None else 0, float(studio_height or 0.0))
    out += struct.pack("<I", len(found))
    for corners, n, d in found:
        out += struct.pack("<13f", *corners[0], *corners[1], *corners[2], *n, d)
    return bytes(out), len(found)


def write(folder, game, scenario, room, studio_height=None):
    """PACK/ceilings/wNNNMM00.bin of the room; the triangles' count"""
    data, count = ceiling_bytes(game, scenario, room, studio_height)
    out = Path(folder) / "ceilings"
    out.mkdir(parents=True, exist_ok=True)
    (out / f"w{room[1:]}.bin").write_bytes(data)
    return count


def main(argv):
    if len(argv) != 4:
        print(__doc__)
        return 1
    data, count = ceiling_bytes(argv[1], int(argv[2]), argv[3])
    print(f"{argv[3]}: {count} ceiling triangles from its model ({len(data):,} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
