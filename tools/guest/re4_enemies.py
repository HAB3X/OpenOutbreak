#!/usr/bin/env python3
"""Resident Evil 4 enemies assembled from their packs (re4_catalog.py's catalog): a type's models, each with its textures.

    re4_enemies.py RE4_ISO CATALOG.json SHEET.png     every type rendered, front, on one sheet
"""
import json
import math
import struct
import sys
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "ps2-native-runtime" / "tools"))
import bh_archive as archive  # noqa: E402
import disc as discmod  # noqa: E402
import preview  # noqa: E402
import re4_bin  # noqa: E402
import re4_tpl  # noqa: E402


class Packs:
    """BIO4DAT.AFS's packs, read once each"""

    def __init__(self, iso):
        d = discmod.Disc(iso)
        entry = next(e for path, e in d.walk() if path == "/DATA/BIO4DAT.AFS")
        self.members = archive.Node(d, entry["lba"] * 2048, entry["size"], "BIO4DAT.AFS").members()
        self.cache = {}

    def entries(self, name):
        if name not in self.cache:
            data = next(node for n, node in self.members if n == name and node.size).read()
            n = struct.unpack_from("<I", data, 0)[0]
            offs = list(struct.unpack_from(f"<{n}I", data, 0x10)) + [len(data)]
            self.cache[name] = [data[offs[i]:offs[i + 1]] for i in range(n)]
        return self.cache[name]


def _parts(packs, module, models):
    """(texture key, texture image or None, part) for each part with vertices of each model; the key is (the TPL's entry,
    the texture's number in it), the part record's second byte the number"""
    entries = packs.entries(f"{module}.dat")
    textures = {}
    for m in models:
        if m["texture"] not in textures:
            tpl = entries[m["texture"]]
            textures[m["texture"]] = [re4_tpl.image(tpl, t) for t in re4_tpl.textures(tpl)]
        images = textures[m["texture"]]
        b = entries[m["entry"]]
        bones, parts = re4_bin.read(b)
        records = struct.unpack_from("<I", b, 0x0C)[0]
        for i, p in enumerate(parts):
            if p["verts"]:
                t = b[records + 16 * i + 1]
                yield (m["texture"], t), images[t] if t < len(images) else None, p


def meshes(packs, module, models):
    """(positions, uvs, triangles, texture image) for each part of each model"""
    return [([v[0] for v in p["verts"]], [(v[2][0] / 256, v[2][1] / 256) for v in p["verts"]], p["tris"], image)
            for _, image, p in _parts(packs, module, models)]


def _turn(ang):
    """the game's turn matrix of Euler angles (radians): Rz * Ry * Rx (math_sub.cpp's RotMatrix in the decomp)"""
    sx, sy, sz = (math.sin(a) for a in ang)
    cx, cy, cz = (math.cos(a) for a in ang)
    return ((cz * cy, cz * sx * sy - sz * cx, cz * cx * sy + sz * sx),
            (sz * cy, sz * sx * sy + cz * cx, sz * cx * sy - cz * sx),
            (-sy, cy * sx, cy * cx))


def held(packs, module, model, texture, body, bone, offset, ang):
    """[(positions, normals, uvs, strips, texture image, grip)]: the weapon `model` (entry, textured by `texture`) as the
    enemy whose body is entry `body` holds it in the bind pose: turned by `ang`, moved by `offset` and put on `bone` (a
    cEmWep on its parent part, emwep.cpp's setParentMatCalc); the grip is the bone's joint"""
    entries = packs.entries(f"{module}.dat")
    grip = re4_bin.joint(re4_bin.read(entries[body])[0], bone)
    turn = _turn(ang)
    place = lambda v: tuple(g + sum(r * c for r, c in zip(row, v)) + o for g, row, o in zip(grip, turn, offset))
    parts = by_texture(packs, module, [{"entry": model, "texture": texture}])
    return [([place(p) for p in positions], [tuple(sum(r * c for r, c in zip(row, n)) for row in turn) for n in normals],
             uvs, strips, image, grip) for positions, normals, uvs, strips, image in parts]


def by_texture(packs, module, models, with_weights=False):
    """[(positions, normals, uvs, strips, texture image)]: the models' parts gathered a texture each (positions in RE4's
    millimetres, y up, the face towards +z); with_weights adds each vertex's RE4 [(bone, weight)] as a sixth"""
    groups = {}
    for key, image, p in _parts(packs, module, models):
        if image is None:
            raise ValueError(f"{module}: a part names texture {key[1]} of TPL entry {key[0]}, which has fewer")
        positions, normals, uvs, strips, _, weights = groups.setdefault(key, ([], [], [], [], image, []))
        base = len(positions)
        positions += [v[0] for v in p["verts"]]
        normals += [v[1] for v in p["verts"]]
        uvs += [(v[2][0] / 256, v[2][1] / 256) for v in p["verts"]]
        strips += [[base + i for i in s] for s in p["strips"]]
        weights += p["weights"]
    return [g if with_weights else g[:5] for g in groups.values()]


def main(argv):
    if len(argv) != 4:
        print(__doc__)
        return 1
    packs = Packs(argv[1])
    catalog = json.loads(Path(argv[2]).read_text())
    cells = []
    for module, info in catalog.items():
        for number, models in info["types"].items():
            got = meshes(packs, module, [m for m in models if not m["optional"]])
            if not got:
                print(f"{module} type {number}: none of its models {[m['entry'] for m in models]} has vertices")
                continue
            path = Path(argv[3]).with_suffix(".cell.png")
            preview.render(got, str(path), size=260, yaw_list=(0,))
            cells.append((f"{module} type {number}", Image.open(path).copy()))
            path.unlink()
    cols = 8
    sheet = Image.new("RGB", (260 * cols, 260 * math.ceil(len(cells) / cols)), (20, 20, 24))
    draw = ImageDraw.Draw(sheet)
    for k, (label, cell) in enumerate(cells):
        sheet.paste(cell, ((k % cols) * 260, (k // cols) * 260))
        draw.text(((k % cols) * 260 + 4, (k // cols) * 260 + 4), label, fill=(255, 255, 0))
    sheet.save(argv[3])
    print(len(cells), "types")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
