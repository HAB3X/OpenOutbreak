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

from PIL import Image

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


def _mesh_nodes(data):
    """[(start, end)] of the model's mesh (kind 4) nodes"""
    chunks = {c[0]: c for c in bh_nbd.chunks(data)}
    _, at, size, _ = chunks["AMO"]
    model = _nodes(data, at, at + size)[0]
    meshes = next(n for n in _nodes(data, model[2] + 12, model[3]) if n[0] == 2)
    return [(start, end) for _, _, start, end in _nodes(data, meshes[2] + 12, meshes[3])]


def _weighted_bones(data):
    """the bones the model's vertices hang on: each mesh's weights name bones through its type 16 array"""
    named = set()
    for start, end in _mesh_nodes(data):
        arrays = {(flags >> 16) & 0xFF: (count, at + 12) for flags, count, at, _ in _nodes(data, start + 12, end)}
        palette = struct.unpack_from(f"<{arrays[16][0]}I", data, arrays[16][1])
        count, at = arrays[12]
        for _ in range(count):
            n = struct.unpack_from("<I", data, at)[0]
            named |= {palette[struct.unpack_from("<I", data, at + 4 + 8 * j)[0]] for j in range(n)}
            at += 4 + 8 * n
    return named


class Skeleton:
    """the costume's bones as joints (rest pose) and the segments vertices are weighed against"""

    def __init__(self, template, skip=()):
        chunks = {c[0]: c for c in bh_nbd.chunks(template)}
        _, offset, size, _ = chunks["AHI"]
        bones = bh_nbd.skeleton(template, offset, size)
        # Only the bones the costume's own vertices hang on are used. Kevin's never name his nodes 0, 1, 2 and 22 (flagged
        # 0x40000001: his head's vertices given to node 22 flew apart in the game) or bone 20, his neck: the women's heads,
        # given mostly to bone 20, were drawn tipped back with their faces up, where his own head is on bones 21 and 27
        named = _weighted_bones(template)
        skip = set(skip) | {i for i in range(len(bones)) if i not in named}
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

    def holder(self, point):
        """the bone whose joint is nearest `point`, of those used (of joints in the same place, the one nearest the root:
        Kevin's hand, 19, and its first finger, 28, share theirs)"""
        def depth(bone):
            n = 0
            while self.parents[bone] >= 0:
                bone, n = self.parents[bone], n + 1
            return n
        return min((round(_dist(point, self.joints[bone]), 3), depth(bone), bone) for bone, _, _ in self.segments)[2]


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


def _mesh(positions, normals, uvs, strips, weights):
    """a kind 4 mesh node; `strips` are [(the model's material it's drawn with, vertex numbers)], `weights` a vertex's
    [(bone, percent)]"""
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


# A mesh is drawn from at most this many bones' matrices (its palette): the game's own models use up to 32 (E07_00's), and an
# RE4 dog's 34 wasn't drawn at all (docs/research/re4-enemy-roster.md)
PALETTE_MOST = 32


def _palette_meshes(positions, normals, uvs, strips, weights):
    """[(positions, normals, uvs, strips, weights)] of meshes each drawn from PALETTE_MOST bones or fewer: all in one when they
    fit; else the strips, in order, each with the mesh whose bones they add fewest to, a new mesh when none can take them, each
    mesh with its own copy of the vertices it uses"""
    if len({bone for w in weights for bone, _ in w}) <= PALETTE_MOST:
        return [(positions, normals, uvs, strips, weights)]
    groups = []      # [(its bones, its strips)]
    for material, strip in strips:
        bones = {bone for v in strip for bone, _ in weights[v]}
        if len(bones) > PALETTE_MOST:
            raise ValueError(f"a strip hangs on {len(bones)} bones, more than a mesh's {PALETTE_MOST}")
        fits = [g for g in groups if len(g[0] | bones) <= PALETTE_MOST]
        if fits:
            group = min(fits, key=lambda g: len(bones - g[0]))
            group[0].update(bones)
            group[1].append((material, strip))
        else:
            groups.append((set(bones), [(material, strip)]))
    out = []
    for _, group_strips in groups:
        number = {}
        for _, strip in group_strips:
            for v in strip:
                number.setdefault(v, len(number))
        order = sorted(number, key=number.get)
        out.append(([positions[v] for v in order], [normals[v] for v in order], [uvs[v] for v in order],
                    [(material, [number[v] for v in strip]) for material, strip in group_strips], [weights[v] for v in order]))
    return out


def _pages(images, width, height):
    """The images laid on as few width x height pages as shelves of them fill (tallest first): ([(page, x, y)] an image,
    [PIL page])"""
    order = sorted(range(len(images)), key=lambda i: (-images[i].height, -images[i].width, i))
    places, shelves = [None] * len(images), []     # shelves: [page, y, height, x used]
    pages = 0
    for i in order:
        w, h = images[i].size
        if w > width or h > height:
            raise ValueError(f"a texture of {w}x{h} is bigger than the costume's {width}x{height} pictures")
        shelf = next((s for s in shelves if s[2] >= h and s[3] + w <= width), None)
        if shelf is None:
            page_shelves = [s for s in shelves if s[0] == pages - 1]
            y = max((s[1] + s[2] for s in page_shelves), default=height)
            if pages == 0 or y + h > height:
                pages, y = pages + 1, 0
            shelf = [pages - 1, y, h, 0]
            shelves.append(shelf)
        places[i] = (shelf[0], shelf[3], shelf[1])
        shelf[3] += w
    sheets = [Image.new("RGBA", (width, height), (0, 0, 0, 255)) for _ in range(pages)]
    for image, (page, x, y) in zip(images, places):
        sheets[page].paste(image.convert("RGBA"), (x, y))
    return places, sheets


def build(template, parts, skip_bones=(), skeleton=None, pictures=None, pages=None):
    """A character .nbd: the template costume's skeleton (AHI) and its material and texture formats, with `parts`
    [(positions, normals, uvs, strips, PIL image, held at[, weights])] (positions in the template's space, centimetres,
    standing as it does; texture coordinates within 0..1). A part held at a point (a weapon at its grip; None for none)
    hangs whole on the bone nearest it, so it moves as one piece with the hand; the others' vertices each on the bones
    nearest them. With `skeleton` (an AHI chunk of the guest's own bones) the model has that skeleton instead and every
    part brings its own weights: a vertex's [(bone, percent)]. `pictures` (a TIM2) is the format the textures are drawn in
    when not the template's first picture's (an enemy's 128x128 pages are too small for RE4's 256x256 textures). `pages`
    caps the count of pictures: the textures are made smaller by halves until they fit (an enemy's model has as many
    pages as the game keeps room for: a zombie's one, its textures in the second and third read from other pictures in
    the game, the font among them)."""
    chunks = {c[0]: c for c in bh_nbd.chunks(template)}
    _, tex_at, _, tex_count = chunks["TEX"]
    if tex_count < 1:
        raise ValueError("the template has no texture to take the format from")
    first = struct.unpack_from("<I", template, tex_at)[0]
    tim2_template = pictures or bh_sld.unpack(template[tex_at + 4:tex_at + 4 + first])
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

    skeleton_chunk, own_skeleton = skeleton, skeleton is not None
    skeleton = None if own_skeleton else Skeleton(template, skip=set(skip_bones))
    # The guest is one mesh, the template's first, with a material per part (as Kevin's body carries his two), and the
    # template's other meshes are kept as placeholders that draw nothing. The game goes by the costume's meshes' places: Kevin's
    # body split into a mesh per material lost the half put second, and his legs, moved from the fourth mesh to the fifth,
    # weren't drawn; the same body as his one first mesh was drawn whole.
    # The parts' textures share pages the size of the template's pictures (RE4's are 16 colour, up to 256x256; a page
    # is a 256 colour picture), a material a page. A vertex given again with the same place, normal and texture coordinate
    # (RE4's strips repeat theirs where they meet) is the one vertex.
    picture = tm2.pictures(tim2_template)[0]
    images = [part[4] for part in parts]
    if pages is not None:     # a page-capped model's textures halved till each fits a page (a 128x128 zombie page)
        while any(im.width > picture.width or im.height > picture.height for im in images):
            images = [im.resize((max(1, im.width // 2), max(1, im.height // 2))) for im in images]
    places, sheets = _pages(images, picture.width, picture.height)
    while pages is not None and len(sheets) > pages:
        if min(min(im.size) for im in images) <= 8:
            raise ValueError(f"the textures don't fit {pages} pages of {picture.width}x{picture.height}")
        images = [im.resize((max(1, im.width // 2), max(1, im.height // 2))) for im in images]
        places, sheets = _pages(images, picture.width, picture.height)
    vertices, number = [], {}
    strips = []
    for part, image, (page, x, y) in zip(parts, images, places):
        pos, nrm, uv, part_strips, _, held_at = part[:6]
        given = part[6] if len(part) > 6 else None
        if own_skeleton != (given is not None):
            raise ValueError("with the guest's own skeleton every part brings its weights, and only then")
        w, h = image.size
        moved = [((x + u * w) / picture.width, (y + v * h) / picture.height) for u, v in uv]
        holder = None if held_at is None else skeleton.holder(held_at)
        own = []
        for k, vertex in enumerate(zip(pos, nrm, moved)):
            bind = tuple(map(tuple, given[k])) if given is not None else holder
            key = (*map(tuple, vertex), bind)
            if key not in number:
                number[key] = len(vertices)
                vertices.append((*vertex, bind))
            own.append(number[key])
        strips += [(page, [own[v] for v in s]) for s in part_strips]
    positions, normals, uvs, binds = (list(column) for column in zip(*vertices))
    if own_skeleton:
        weights = [list(b) for b in binds]
    else:
        weights = [skeleton.weights(p) if bone is None else [(bone, 100.0)] for p, bone in zip(positions, binds)]
    meshes = [_mesh(*mesh) for mesh in _palette_meshes(positions, normals, uvs, strips, weights)]
    template_meshes = struct.unpack_from("<I", template, by_kind[2][0][0] + 4)[0]
    root, root_weights = (positions[0], weights[0]) if own_skeleton else (skeleton.segments[0][1], None)
    root_weights = root_weights or skeleton.weights(root)
    meshes += [_mesh([root] * 3, [(0.0, 1.0, 0.0)] * 3, [(0.0, 0.0)] * 3, [(0, [0, 1, 2])], [root_weights] * 3)
               ] * max(template_meshes - len(meshes), 0)
    mesh_node = _node(2, meshes)
    n = len(sheets)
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
    for image in sheets:
        stream = bh_sld.pack(tm2.restyle(tim2_template, image))
        tex += struct.pack("<I", len(stream)) + stream
    _, ahi_at, ahi_size, _ = chunks["AHI"]
    ahi = skeleton_chunk if own_skeleton else template[ahi_at:ahi_at + ahi_size]

    out = bytearray(0x80)
    table = []
    for name, data, count in (("TEX", tex, n), ("AMO", amo, 0), ("AHI", ahi, 0)):
        out = bytearray(_align(bytes(out), 64))
        table.append((name, len(out), len(data), count))
        out += data
    for k, (name, offset, size, count) in enumerate(table):
        struct.pack_into("<4sIII", out, 16 * k, name.encode(), offset, size, count)
    return bytes(_align(bytes(out), 64))
