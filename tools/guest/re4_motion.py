"""RE4 (PS2) motions: an emNN.dat pack's FCV entries, key-framed curves for a model's parts (bones).

An FCV: u16 the last frame, u8 the count of joints, per joint a u16 (bits 0-7 what it drives: 2 rotation, 4 position,
8 scale, 0x10/0x20 rotation too, 1 and 0x40 nothing; bits 8-11 a channel, 6 and 7 the camera's; bits 12-15 the key
layout), per joint a u8 (the part it drives), then on the next 4 byte boundary a word and per joint a u32 (where its keys
are, from the FCV's start). A joint's keys are three axes, one after another: u16 the count n, n u16 frames, n keys in the
joint's layout (KEYS: a value and the two tangents, as floats, or as 1/10000ths in 16 or 8 bits). Between two keys the
value is the cubic Hermite curve through them; past the last key it holds. Read from the decomp's game/motion.cpp
(MotionSetCore, HermiteInterpolation, Fcc_get_data_*: reference only); the PS2 files are little-endian.
"""
import math
import struct

# layout: (bytes a key, (format, offset) of the value, of the in-tangent, of the out-tangent); "f" a float, "h" and "b"
# 16 and 8 bit 1/10000ths
KEYS = {
    0: (12, ("f", 0), ("f", 4), ("f", 8)),
    1: (8, ("f", 0), ("h", 4), ("h", 6)),
    2: (6, ("f", 0), ("b", 4), ("b", 5)),
    4: (10, ("h", 0), ("f", 2), ("f", 6)),
    5: (6, ("h", 0), ("h", 2), ("h", 4)),
    6: (4, ("h", 0), ("b", 2), ("b", 3)),
    8: (9, ("b", 0), ("f", 1), ("f", 5)),
    9: (5, ("b", 0), ("h", 1), ("h", 3)),
    10: (3, ("b", 0), ("b", 1), ("b", 2)),
    15: (4, ("f", 0), None, None),
}
ROTATION, POSITION, SCALE = 2, 4, 8


def _number(data, at, form):
    if form == "f":
        return struct.unpack_from("<f", data, at)[0]
    if form == "h":
        return struct.unpack_from("<h", data, at)[0] * 0.0001
    return struct.unpack_from("<b", data, at)[0] * 0.0001


class Axis:
    def __init__(self, frames, values, ins, outs):
        self.frames, self.values, self.ins, self.outs = frames, values, ins, outs

    def at(self, frame):
        """the value at `frame`: a key's own, the Hermite curve between two, the last key's past the end"""
        f = self.frames
        if frame >= f[-1]:
            return self.values[-1]
        if frame <= f[0]:
            return self.values[0]
        i = max(k for k in range(len(f)) if f[k] <= frame)
        t = (frame - f[i]) / (f[i + 1] - f[i])
        t2, t3 = t * t, t * t * t
        h01 = -2 * t3 + 3 * t2
        h11 = t3 - t2
        h10 = h11 - t2 + t
        return self.values[i] * (1 - h01) + self.values[i + 1] * h01 + self.outs[i] * h10 + self.ins[i + 1] * h11


class Motion:
    """an FCV: `last` its last frame, `joints` [(what it drives, channel, part, (x, y, z) Axis)]"""

    def __init__(self, data):
        self.last, count = struct.unpack_from("<HB", data, 0)
        self.last &= 0x3FFF
        kinds = struct.unpack_from(f"<{count}H", data, 3)
        parts = data[3 + 2 * count:3 + 3 * count]
        table = ((3 + 3 * count + 3) & ~3) + 4
        self.joints = []
        for i, (info, part) in enumerate(zip(kinds, parts)):
            at = struct.unpack_from("<I", data, table + 4 * i)[0]
            layout = info >> 12
            if layout not in KEYS:
                raise ValueError(f"joint {i}: key layout {layout}, which the game doesn't have")
            size, value, tin, tout = KEYS[layout]
            axes = []
            for _ in range(3):
                n = struct.unpack_from("<H", data, at)[0]
                frames = struct.unpack_from(f"<{n}H", data, at + 2)
                keys = at + 2 + 2 * n
                values = [_number(data, keys + size * k + value[1], value[0]) for k in range(n)]
                ins = [_number(data, keys + size * k + tin[1], tin[0]) if tin else 0.0 for k in range(n)]
                outs = [_number(data, keys + size * k + tout[1], tout[0]) if tout else 0.0 for k in range(n)]
                axes.append(Axis(frames, values, ins, outs))
                at = keys + size * n
            self.joints.append((info & 0xFF, (info >> 8) & 0xF, part, axes))

    def pose(self, frame):
        """{part: {"ang": (x, y, z) radians, "pos": (x, y, z), "scale": (x, y, z)}} at `frame` (parts not driven: absent)"""
        out = {}
        for kind, channel, part, axes in self.joints:
            if channel in (6, 7) or kind in (1, 0x40):
                continue
            value = tuple(a.at(frame) for a in axes)
            if kind & ROTATION or kind & 0x30:
                out.setdefault(part, {})["ang"] = tuple(math.remainder(v, 2 * math.pi) for v in value)
            elif kind & POSITION:
                out.setdefault(part, {})["pos"] = value
            elif kind & SCALE:
                out.setdefault(part, {})["scale"] = value
        return out


# The IK chains' bend axis by the root joint's channel (ik.cpp's IKInit)
IK_AXES = {0: (0, 1, 0), 1: (0, -1, 0), 2: (1, 0, 0), 3: (-1, 0, 0), 4: (0, 0, 1), 5: (0, 0, -1)}


def _turn(ang):
    """the game's turn of Euler angles: Rz * Ry * Rx"""
    import numpy as np
    sx, sy, sz = (math.sin(a) for a in ang)
    cx, cy, cz = (math.cos(a) for a in ang)
    return np.array([[cz * cy, cz * sx * sy - sz * cx, cz * cx * sy + sz * sx],
                     [sz * cy, sz * sx * sy + cz * cx, sz * cx * sy - cz * sx],
                     [-sy, cy * sx, cy * cx]])


def _orient(z, other, other_is_y):
    """a turn whose z axis is `z` and whose y (or x) axis is `other`, made square (math_sub.cpp's SetOrientationZY/ZX)"""
    import numpy as np
    z = z / np.linalg.norm(z)
    o = np.asarray(other, float) / np.linalg.norm(other)
    if other_is_y:
        x = np.cross(o, z); x /= np.linalg.norm(x)
        y = np.cross(z, x); y /= np.linalg.norm(y)
    else:
        y = np.cross(z, o); y /= np.linalg.norm(y)
        x = np.cross(y, z); x /= np.linalg.norm(x)
    return np.column_stack([x, y, z])


def _about(axis, angle):
    """a turn by `angle` about `axis` (PSMTXRotAxisRad)"""
    import numpy as np
    x, y, z = np.asarray(axis, float) / np.linalg.norm(axis)
    c, s, t = math.cos(angle), math.sin(angle), 1 - math.cos(angle)
    return np.array([[t * x * x + c, t * x * y - s * z, t * x * z + s * y],
                     [t * x * y + s * z, t * y * y + c, t * y * z - s * x],
                     [t * x * z - s * y, t * y * z + s * x, t * z * z + c]])


def posed(bones, motion, frame):
    """[4x4 world matrix] of each bone at `frame` (model space, the model unmoved): each part's own turn and place from
    the motion (its rest offset when the motion doesn't place it), then the IK chains bent so their end reaches the place
    its keys give it in model space, turned as its keys say: legs (kinds 0x10/0x20: hip, knee, ankle; with 0x20 the keys
    are the toe's place) and arms (0x80 with 0x20: shoulder, elbow, wrist and the hand's end), ik.cpp's IKInit,
    InverseKinematics and ikCalc; the floor it finds under the foot, and the twist's wrap past a half turn kept from frame
    to frame, are left out"""
    import numpy as np
    pose = motion.pose(frame)
    count = len(bones)
    parents = [b[1] for b in bones]
    rest = [np.array(b[2], float) for b in bones]

    def local(i):
        m = np.eye(4)
        m[:3, :3] = _turn(pose.get(i, {}).get("ang", (0.0, 0.0, 0.0)))
        m[:3, 3] = pose.get(i, {}).get("pos", rest[i])
        return m

    world = [None] * count

    def place(i, fixed=()):
        if i not in fixed:
            world[i] = (world[parents[i]] @ local(i)) if parents[i] >= 0 else local(i)
        for child in range(count):
            if parents[child] == i:
                place(child, fixed)

    for root in (i for i in range(count) if parents[i] < 0):
        place(root)
    bind = [sum((rest[j] for j in _chain(parents, i)), np.zeros(3)) for i in range(count)]
    for kind, channel, part, _ in motion.joints:
        arm = kind & 0x80 and kind & 0x20
        if not kind & 0x30 or part + (3 if arm or kind & 0x20 else 2) >= count:
            continue
        # IKInit: kinds 0x10 and 0x20 a leg (hip, knee, ankle); 0x20 also flag 0x100: the ankle's keys are where the toe
        # lands (heel2toe); 0x80 with 0x20 an arm, its end two past the joint (the hand's end), solved to it, the wrist
        # carried by the forearm and the hand's twist shared back along the arm (InverseKinematics' 0x100 branch)
        hip, knee = part, part + 1
        end = part + 3 if arm else part + 2
        bend = _orient(bind[end] - bind[hip], IK_AXES[channel], True)
        up = bend @ np.array([1.0, 0.0, 0.0])
        thigh = np.linalg.norm(bind[knee] - bind[hip])
        shin = np.linalg.norm(bind[end] - bind[knee])
        goal = np.eye(4)
        goal[:3, :3] = _turn(pose.get(end, {}).get("ang", (0.0, 0.0, 0.0)))
        goal[:3, 3] = np.array(pose.get(end, {}).get("pos", bind[end]), float)
        target = goal[:3, 3]
        if kind & 0x20 and not arm:
            toe = part + 3
            target = target - goal[:3, :3] @ np.array(pose.get(toe, {}).get("pos", rest[toe]), float)
            goal[:3, 3] = target
        start = world[hip][:3, 3]
        reach = np.linalg.norm(target - start)
        a1 = a2 = 0.0
        if reach < thigh + shin:
            a1 = math.acos(max(-1.0, min(1.0, (thigh * thigh + reach * reach - shin * shin) / (2 * thigh * reach))))
            a2 = math.acos(max(-1.0, min(1.0, (reach * reach + shin * shin - thigh * thigh) / (2 * reach * shin))))
        aim = _orient(target - start, world[hip][:3, :3] @ up, False) @ bend.T
        world[hip][:3, :3] = aim @ _about(up, -a1)
        knee_place = world[hip] @ np.array([*rest[knee], 1.0])
        world[knee] = np.eye(4)
        world[knee][:3, :3] = aim @ _about(up, a2)
        world[knee][:3, 3] = knee_place[:3]
        if arm:
            wrist = part + 2
            world[wrist] = world[knee] @ local(wrist)
            world[end] = goal
            rel = np.linalg.inv(world[wrist]) @ world[end]
            a, b = rel[:3, 0], rel[:3, 2]
            c = np.cross(a, np.array([0.0, 1.0, 0.0]))
            if np.linalg.norm(c) > 1e-9:
                angle = math.acos(max(-1.0, min(1.0, float(c @ b) / (np.linalg.norm(c) * np.linalg.norm(b)))))
                if np.cross(c, b) @ a < 0:
                    angle = -angle
                for q, rate in ((wrist, 0.5), (knee, 0.25), (hip, 0.125)):
                    world[q][:3, :3] = _about(world[q][:3, 0], angle * rate) @ world[q][:3, :3]
        elif kind & 0x20:
            world[end] = goal
            world[end][:3, 3] = (world[knee] @ np.array([*(bind[end] - bind[knee]), 1.0]))[:3]
        else:
            world[end] = goal
        for child in range(count):
            if parents[child] == end:
                place(child)
    return world


def _chain(parents, i):
    while i >= 0:
        yield i
        i = parents[i]
