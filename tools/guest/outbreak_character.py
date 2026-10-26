"""A guest model as an Outbreak character model (.nbd): the guest's meshes and textures on a costume's skeleton.

A costume .nbd (Characters.swift and CharacterModel.swift in the launcher describe it) is a table of chunks (TEX, AMO, AHI, each
16 bytes: tag, offset, size, count), the chunks 64-byte aligned. TEX is `count` textures, each a u32 size and the games' LZ
stream (bh_sld) of a TIM2. AMO is a tree of nodes of 12 byte headers [flags, count, size]: kind 1 (the model) holds a type 2
descriptor, kind 2 (its meshes), kind 9 (a type 19 record per material) and kind 10 (a 268 byte entry per material); a mesh
(kind 4) holds kind 5 (its strips: type 3 and type 4 arrays of strips, each n then n vertex numbers), type 5 (its materials: the model's),
type 6 (each strip's material, an index into type 5), 7 positions, 8 normals, 10 texture coordinates, 11 colours (4 floats a
vertex), 12 bone weights (a vertex's n, then n times bone and percent) and 16 (the skeleton's bones its weights name). Material
i is drawn with texture i. AHI, the skeleton, is the costume's own, so the game's animations move the guest.

The guest's vertices are given to the skeleton's bones by nearness: each vertex to the bone whose segment (the bone's joint
to its children's) is nearest, blended with the second nearest when that is nearly as near.
"""
import math
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import bh_nbd  # noqa: E402
import bh_sld  # noqa: E402
import tm2  # noqa: E402


# A mesh's strips come in two arrays (the only kind 5 children on either disc, type 3 first): type 3 holds the strips whose every
# vertex hangs on one and the same bone, type 4 every other strip (both discs' models: 44267 type 3 strips, all of them one bone;
# 43816 type 4, none of them one bone). The longest strips on File 1 are 59 vertices (type 3) and 88 (type 4); longer ones are
# split so the game is only given what it's known to draw.
RIGID_STRIPS, BLENDED_STRIPS = 3, 4
LONGEST = {RIGID_STRIPS: 59, BLENDED_STRIPS: 88}


def _array(kind, count, payload):
    return struct.pack("<III", kind << 16, count, 12 + len(payload)) + payload


def _node(kind, children):
    body = b"".join(children)
    return struct.pack("<III", kind, len(children), 12 + len(body)) + body


def _align(data, n):
    return data + bytes(-len(data) % n)


def _nodes(data, at, end):
    """[(flags, count, start, end)] of the nodes directly in [at, end)"""
    out = []
    while at + 12 <= end:
        flags, count, size = struct.unpack_from("<III", data, at)
        if size < 12 or at + size > end:
            raise ValueError(f"a node at {at:#x} runs past its parent")
        out.append((flags, count, at, at + size))
        at += size
    return out


class Skeleton:
    """the costume's bones as joints (rest pose) and the segments vertices are weighed against"""

    def __init__(self, template, skip=()):
        chunks = {c[0]: c for c in bh_nbd.chunks(template)}
        _, offset, size, _ = chunks["AHI"]
        bones = bh_nbd.skeleton(template, offset, size)
        # a node flagged 0x40000001 (Kevin's 0, 1, 2 and 22) isn't one a vertex can hang on: his own weights never name one,
        # and his head's vertices given to node 22 instead of bone 21 flew apart in the game. Only 0x40000003 bones are used
        kinds = [struct.unpack_from("<I", template, record - 12)[0] & 0xF for record in bh_nbd.bone_records(template, offset, size)]
        skip = set(skip) | {i for i, kind in enumerate(kinds) if kind != 3}
        place = bh_nbd.world(bones)
        self.joints = [place(i, (0.0, 0.0, 0.0)) for i in range(len(bones))]
        self.parents = [b[0] for b in bones]
        children = {i: [j for j, p in enumerate(self.parents) if p == i and j not in skip] for i in range(len(bones))}
        self.segments = []
        for i in range(len(bones)):
            if i in skip:
                continue
            ends = [self.joints[j] for j in children[i] if _dist(self.joints[j], self.joints[i]) > 1e-3]
            tip = tuple(sum(c) / len(ends) for c in zip(*ends)) if ends else self.joints[i]
            self.segments.append((i, self.joints[i], tip))

    def weights(self, point):
        """[(bone, percent)]: the nearest bone, and the second when it's within 1.3 times as near"""
        near = sorted((_segment_distance(point, a, b), bone) for bone, a, b in self.segments)
        (d0, b0), (d1, b1) = near[0], near[1]
        if d1 > 1.3 * max(d0, 0.5):
            return [(b0, 100.0)]
        w0 = 1.0 / max(d0, 0.5) ** 2
        w1 = 1.0 / max(d1, 0.5) ** 2
        return [(b0, 100.0 * w0 / (w0 + w1)), (b1, 100.0 * w1 / (w0 + w1))]


def _dist(a, b):
    return math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)))


def _segment_distance(p, a, b):
    ab = [y - x for x, y in zip(a, b)]
    ap = [y - x for x, y in zip(a, p)]
    length = sum(c * c for c in ab)
    t = 0.0 if length < 1e-9 else max(0.0, min(1.0, sum(x * y for x, y in zip(ap, ab)) / length))
    return _dist(p, [x + t * c for x, c in zip(a, ab)])


def _split(strip, longest):
    """`strip` as strips of at most `longest` vertices, each starting on an even vertex so its triangles keep their facing"""
    step = (longest - 2) & ~1
    return [strip[at:at + longest] for at in range(0, max(len(strip) - 2, 1), step)]


def _strip_arrays(strips, weights):
    """(the kind 5 node's arrays, each strip's material in their order): type 3 the one-bone strips, type 4 the rest, the long
    ones split; `strips` are [(material, vertex numbers)]"""
    by_type = {RIGID_STRIPS: [], BLENDED_STRIPS: []}
    for material, strip in strips:
        bones = {tuple(bone for bone, _ in weights[v]) for v in strip}
        kind = RIGID_STRIPS if len(bones) == 1 and len(next(iter(bones))) == 1 else BLENDED_STRIPS
        by_type[kind] += [(material, piece) for piece in _split(strip, LONGEST[kind])]
    arrays = [_array(kind, len(group), b"".join(struct.pack(f"<{len(s) + 1}I", len(s), *s) for _, s in group))
              for kind, group in by_type.items() if group]
    return arrays, [material for group in by_type.values() for material, _ in group]


def _mesh(positions, normals, uvs, strips, skeleton):
    """a kind 4 mesh node; `strips` are [(the model's material it's drawn with, vertex numbers)]"""
    weights = [skeleton.weights(p) for p in positions]
    palette = sorted({bone for w in weights for bone, _ in w})
    index = {bone: i for i, bone in enumerate(palette)}
    strip_arrays, strip_materials = _strip_arrays(strips, weights)
    materials = sorted(set(strip_materials))     # type 5; type 6 numbers a strip's material by its place in it
    weight_bytes = b"".join(struct.pack("<I", len(w)) + b"".join(struct.pack("<If", index[bone], pct) for bone, pct in w)
                            for w in weights)
    return _node(4, [
        _node(5, strip_arrays),
        _array(5, len(materials), struct.pack(f"<{len(materials)}I", *materials)),
        _array(6, len(strip_materials), struct.pack(f"<{len(strip_materials)}I", *(materials.index(m) for m in strip_materials))),
        _array(7, len(positions), b"".join(struct.pack("<3f", *p) for p in positions)),
        _array(8, len(normals), b"".join(struct.pack("<3f", *n) for n in normals)),
        _array(10, len(uvs), b"".join(struct.pack("<2f", *uv) for uv in uvs)),
        _array(11, len(positions), struct.pack("<4f", 0.0, 0.0, 0.0, 255.0) * len(positions)),
        _array(12, len(positions), weight_bytes),
        _array(16, len(palette), b"".join(struct.pack("<I", b) for b in palette)),
    ])


def build(template, parts, skip_bones=()):
    """A character .nbd: the template costume's skeleton (AHI) and its material and texture formats, with `parts`
    [(positions, normals, uvs, strips, PIL image)] (positions in the template's space, centimetres, standing as it does), a
    material and texture each"""
    chunks = {c[0]: c for c in bh_nbd.chunks(template)}
    _, tex_at, _, tex_count = chunks["TEX"]
    if tex_count < 1:
        raise ValueError("the template has no texture to take the format from")
    first = struct.unpack_from("<I", template, tex_at)[0]
    tim2_template = bh_sld.unpack(template[tex_at + 4:tex_at + 4 + first])
    _, amo_at, amo_size, _ = chunks["AMO"]
    model = _nodes(template, amo_at, amo_at + amo_size)
    if len(model) != 1 or model[0][0] != 1:
        raise ValueError("the template's AMO isn't one model node")
    inside = _nodes(template, model[0][2] + 12, model[0][3])
    by_kind = {}
    for flags, count, start, end in inside:
        by_kind.setdefault(flags & 0xFFFF if (flags >> 16) & 0xFF == 0 else ("array", (flags >> 16) & 0xFF), []).append((start, end))
    descriptor = template[by_kind[("array", 2)][0][0]:by_kind[("array", 2)][0][1]]
    material_start, material_end = by_kind[9][0]
    material_record = _nodes(template, material_start + 12, material_end)[0]
    extra_start, extra_end = by_kind[10][0]
    extra_entry = _nodes(template, extra_start + 12, extra_end)[0]

    skeleton = Skeleton(template, skip=set(skip_bones))
    # The guest is one mesh, the template's first, with a material per part (as Kevin's body carries his two), and the
    # template's other meshes are kept as placeholders that draw nothing. The game goes by the costume's meshes' places: Kevin's
    # body split into a mesh per material lost the half put second, and his legs, moved from the fourth mesh to the fifth,
    # weren't drawn; the same body as his one first mesh was drawn whole.
    positions, normals, uvs, strips = [], [], [], []
    for i, (pos, nrm, uv, part_strips, _) in enumerate(parts):
        base = len(positions)
        positions += pos
        normals += nrm
        uvs += uv
        strips += [(i, [base + v for v in s]) for s in part_strips]
    meshes = [_mesh(positions, normals, uvs, strips, skeleton)]
    template_meshes = struct.unpack_from("<I", template, by_kind[2][0][0] + 4)[0]
    root = skeleton.segments[0][1]
    meshes += [_mesh([root] * 3, [(0.0, 1.0, 0.0)] * 3, [(0.0, 0.0)] * 3, [(0, [0, 1, 2])], skeleton)] * (template_meshes - 1)
    mesh_node = _node(2, meshes)
    n = len(parts)
    # the descriptor is the template's as it is: its bytes aren't the mesh or material counts (every File 1 costume holds
    # 00 02 04 02, 00 17 04 02 or 00 1f 07 02, with 3 to 32 meshes and 2 to 6 materials)
    # material i's record ends with its number, and its kind 10 entry's first word is its texture's (Kevin's two differ only
    # there: 0 and 1); copying the first for every material drew every mesh with texture 0
    record = template[material_record[2]:material_record[3]]
    entry = template[extra_entry[2]:extra_entry[3]]
    materials = _node(9, [record[:-4] + struct.pack("<I", i) for i in range(n)])
    extras = _node(10, [entry[:12] + struct.pack("<I", i) + entry[16:] for i in range(n)])
    amo = _node(1, [descriptor, mesh_node, materials, extras])

    tex = b""
    for *_, image in parts:
        stream = bh_sld.pack(tm2.restyle(tim2_template, image))
        tex += struct.pack("<I", len(stream)) + stream
    _, ahi_at, ahi_size, _ = chunks["AHI"]
    ahi = template[ahi_at:ahi_at + ahi_size]

    out = bytearray(0x80)
    table = []
    for name, data, count in (("TEX", tex, n), ("AMO", amo, 0), ("AHI", ahi, 0)):
        out = bytearray(_align(bytes(out), 64))
        table.append((name, len(out), len(data), count))
        out += data
    for k, (name, offset, size, count) in enumerate(table):
        struct.pack_into("<4sIII", out, 16 * k, name.encode(), offset, size, count)
    return bytes(_align(bytes(out), 64))
