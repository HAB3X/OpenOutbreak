"""An RE4 enemy as an Outbreak enemy's model and motions, on its own RE4 skeleton.

The skeleton: RE4's bones as Outbreak nodes laid out as Outbreak's enemies' are (E01's, the zombie's: an AHI chunk of a
0xC0000000 header, a 16 byte node, then a 268 byte record a node: flags 0x40000001 (a node no vertex hangs on) or
0x40000003, then index, parent, first child, next sibling, scale, turn, offset from the parent, -1 at +64, and at +68
the node's motion group: 0 the lower body, 1 the upper, 2 the head's and the rest). An enemy's motions come in pairs, a
lower body motion of a track a node from node 0 and an upper body one from node 10 (tools/bh_motion.py). So:
- nodes 0-9 are as an Outbreak enemy's: two roots, the hips' place (2), the pelvis (3, RE4's bone 0), then the thigh,
  knee and ankle of the leg on +x (RE4's 22-24) and of the leg on -x (18-20);
- nodes 10-21 too: the spine (RE4 1, 2), the arm on +x (11, 13, 14, 15), the arm on -x (5, 7, 8, 9), the neck (3) and
  the head (4) -- Outbreak's code may go by these nodes (a head, a hand);
- the other RE4 bones follow from node 22 (group 2): the shoulder twists (6, 12), the hands' ends (10, 16), the toes
  (21, 25), 17 (the legs' root), 26-33 and any past 33 (a robe's, a coat's).
Vertices keep RE4's own weights (re4_bin.read's), bone for node. Sizes are RE4's millimetres over 10 (Outbreak's
centimetres).

The motions: each frame of an RE4 motion posed (re4_motion.posed, the legs by RE4's IK), each node's turn taken from its
world matrix relative to its new parent's, as Outbreak's turn of Euler angles (Rz * Ry * Rx: the order its knockdown
motion lands on the floor with, and RE4's), the hips' place in node 2 (RE4's travel taken out: the game moves its
enemies). Keys every `step` frames, as straight lines (layout 0x21)."""
import math
import struct
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import bh_motion  # noqa: E402
import re4_motion  # noqa: E402

# node: (RE4 bone or None, parent node); nodes 0-21 as an Outbreak enemy's
LAYOUT = [(None, -1), (None, 0), ("hips", 1), (0, 2),
          (22, 3), (23, 4), (24, 5), (18, 3), (19, 7), (20, 8),
          (1, 2), (2, 10), (11, 11), (13, 12), (14, 13), (15, 14), (5, 11), (7, 16), (8, 17), (9, 18), (3, 11), (4, 20)]
EXTRA = [6, 12, 10, 16, 21, 25, 17, 26, 27, 28, 29, 30, 31, 32, 33]
LOWER, UPPER = 10, 10   # the lower body's nodes (0-9); the upper body's motion starts at node 10


def nodes(bones):
    """[(RE4 bone or None or "hips", parent node, motion group)] of an RE4 skeleton (re4_bin.read's bones)"""
    if len(bones) < 34:
        raise ValueError(f"{len(bones)} bones: not an RE4 Ganado's (34 and more)")
    out = [(bone, parent, 0 if i < LOWER else 1) for i, (bone, parent) in enumerate(LAYOUT)]
    node_of = {bone: i for i, (bone, _, _) in enumerate(out) if isinstance(bone, int)}
    for bone in EXTRA + list(range(34, len(bones))):
        parent = bones[bone][1]
        while parent not in node_of:      # 17's children are the thighs, laid out already: a bone's nearest laid out parent
            parent = bones[parent][1]
        node_of[bone] = len(out)
        out.append((bone, node_of[parent], 2))
    return out


def bind_places(bones):
    """each RE4 bone's place in the bind pose, in centimetres"""
    return [np.array(re4_motion_joint(bones, i)) / 10 for i in range(len(bones))]


def re4_motion_joint(bones, i):
    x = y = z = 0.0
    while i != -1:
        _, parent, (dx, dy, dz) = bones[i]
        x, y, z, i = x + dx, y + dy, z + dz, parent
    return x, y, z


def node_places(layout, bones):
    """each node's place in the bind pose (centimetres)"""
    places = bind_places(bones)
    return [np.zeros(3) if bone is None else places[0] if bone == "hips" else places[bone] for bone, _, _ in layout]


def skeleton_chunk(layout, bones):
    """the AHI chunk of the layout's nodes, in the bind pose (no turns)"""
    places = node_places(layout, bones)
    children = {i: [j for j, (_, p, _) in enumerate(layout) if p == i] for i in range(len(layout))}
    named = {bone for bone, _, _ in layout}
    records = [struct.pack("<III", 0, 1, 16) + bytes(4)]
    for i, (bone, parent, group) in enumerate(layout):
        kids = children[i]
        siblings = children.get(parent, []) if parent >= 0 else [i]
        after = siblings[siblings.index(i) + 1] if siblings.index(i) + 1 < len(siblings) else -1
        offset = places[i] - (places[parent] if parent >= 0 else 0)
        weighted = isinstance(bone, int)
        body = struct.pack("<4i", i, parent, kids[0] if kids else -1, after)
        body += struct.pack("<4f", 1, 1, 1, 1) + struct.pack("<4f", 0, 0, 0, 1) + struct.pack("<4f", *offset, 1)
        body += struct.pack("<ii", -1, group)
        body += bytes(256 - len(body))
        records.append(struct.pack("<III", 0x40000003 if weighted else 0x40000001, 1, 268) + body)
    payload = b"".join(records)
    return struct.pack("<III", 0xC0000000, len(records), 12 + len(payload)) + payload


def weights(layout, part_weights):
    """RE4 weights [(bone, 0..1)] as the layout's [(node, percent)] (17, the legs' root, on the pelvis)"""
    node_of = {bone: i for i, (bone, _, _) in enumerate(layout) if isinstance(bone, int)}
    out = {}
    for bone, amount in part_weights:
        node = node_of[bone]
        out[node] = out.get(node, 0.0) + amount * 100.0
    return sorted(out.items())


def _euler(m):
    """x, y, z with m = Rz * Ry * Rx"""
    y = math.asin(max(-1.0, min(1.0, -m[2][0])))
    return math.atan2(m[2][1], m[2][2]), y, math.atan2(m[1][0], m[0][0])


def motions(layout, bones, motion, step=2, travel=False):
    """(the lower body's Motion, the upper body's) of an RE4 motion (re4_motion.Motion) for the layout's skeleton"""
    frames = sorted(set(list(range(0, motion.last, step)) + [motion.last]))
    poses = [re4_motion.posed(bones, motion, f) for f in frames]
    keep_travel = travel
    travel = np.zeros(3) if keep_travel else (poses[-1][0][:3, 3] - poses[0][0][:3, 3]) / 10
    turns = {i: [] for i in range(len(layout))}
    hips = []
    for k, (frame, world) in enumerate(zip(frames, poses)):
        node_world = []
        for i, (bone, parent, _) in enumerate(layout):
            m = np.eye(4)
            if bone == "hips":
                m[:3, 3] = world[0][:3, 3] / 10 - travel * (frame / max(motion.last, 1))
            elif bone is not None:
                m[:3, :3] = world[bone][:3, :3]
                m[:3, 3] = world[bone][:3, 3] / 10
            node_world.append(m)
        for i, (bone, parent, _) in enumerate(layout):
            local = np.linalg.inv(node_world[parent]) @ node_world[i] if parent >= 0 else node_world[i]
            turns[i].append(_euler(local[:3, :3]))
        hips.append(node_world[2][:3, 3])

    def channel(bit, values):
        unwrapped, last = [], None
        for v in values:
            if last is not None and bit in (8, 16, 32):
                v = last + math.remainder(v - last, 2 * math.pi)
            unwrapped.append(v)
            last = v
        return bh_motion.Channel.made21(bit, list(zip(unwrapped, frames)))

    tracks = []
    for i, (bone, _, _) in enumerate(layout):
        if bone == "hips":
            tracks.append([channel(bit, [h[a] for h in hips]) for a, bit in enumerate((64, 128, 256))])
        elif bone is None:
            tracks.append([])
        else:
            tracks.append([channel(bit, [t[a] for t in turns[i]]) for a, bit in enumerate((8, 16, 32))])
    return bh_motion.Motion.made(tracks[:LOWER]), bh_motion.Motion.made(tracks[UPPER:])
