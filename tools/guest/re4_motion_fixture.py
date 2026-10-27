#!/usr/bin/env python3
"""Test inputs for packs/re4/tests/re4_motion_test.cpp, from your RE4 disc (nothing of the game is kept in the repository):

    re4_motion_fixture.py RE4_ISO OUT_DIR

OUT_DIR gets bones.txt (the villager's skeleton: a line a bone, its parent and rest offset), and per motion of em10.dat
NNN.fcv (its bytes) and NNN.pose (re4_motion.posed's matrices: a line a frame, the frame then 16 numbers a bone)."""
import struct
import sys
from pathlib import Path

import re4_bin
import re4_catalog
import re4_enemies
import re4_motion

VILLAGER_BODY = 440        # em10.dat's type 0 body (re4_enemies.json)
MOTIONS = 12               # em10.dat's first FCVs (idle, walks, a stagger, crouches and leaps among them)
IK_KINDS = (140, 164, 260)  # and three of the other IK chains: arms and toe-led legs (kinds 0xA0, 0x20; a crouch, the
                           # walk holding a weapon), toe-led legs alone (260)


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 1
    packs = re4_enemies.Packs(argv[1])
    out = Path(argv[2])
    out.mkdir(parents=True, exist_ok=True)
    entries = packs.entries("em10.dat")
    data = next(node for name, node in packs.members if name == "em10.dat" and node.size).read()
    bones = re4_bin.read(entries[VILLAGER_BODY])[0][:34]
    (out / "bones.txt").write_text("".join(f"{b[1]} {b[2][0]!r} {b[2][1]!r} {b[2][2]!r}\n" for b in bones))
    fcvs = [i for i, tag in enumerate(re4_catalog.pack_tags(data)) if tag == "FCV"][:MOTIONS] + list(IK_KINDS)
    for i in fcvs:
        motion = re4_motion.Motion(entries[i])
        (out / f"{i:03d}.fcv").write_bytes(entries[i])
        lines = []
        for frame in (0.0, motion.last / 3 + 0.5, motion.last * 2 / 3, float(motion.last)):
            world = re4_motion.posed(bones, motion, frame)
            lines.append(" ".join([repr(frame)] + [repr(float(v)) for m in world for v in m.flatten()]))
        (out / f"{i:03d}.pose").write_text("\n".join(lines) + "\n")
    print(f"{len(fcvs)} motions -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
