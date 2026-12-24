#!/usr/bin/env python3
"""Pictures and a table of the character models on a disc: every NPC body (N<n>.NBD), player costume (P<c>_<k>.nbd), zombie body (EP<c>_<k>.nbd)
and high detail head or body (HN, HP, HE) in romdata.afs, drawn front on and side on in their rest pose, with a contact sheet per kind.

    bh_gallery.py GAME OUTDIR [KIND ...]      KIND is npc, player, zombie, headnpc, headplayer, headenemy (default: all)
    bh_gallery.py --sheets GAME OUTDIR        redraws the contact sheets from the pictures already made, each cell named with the model id the
                                              cheat list gives it (NPC file N<n> is model id n+1: loader.c's "N%02d.NBD" of unkBB4 - 1)

Writes OUTDIR/GAME/<file>.png, OUTDIR/GAME-<kind>-sheet<n>.png and OUTDIR/GAME-models.json (file, size, meshes, triangles, pictures, bounding box).
The pictures are a software drawing (no game run): the model's own picture on each triangle, lit flat from the camera, no skeleton pose. They are
data from the owner's disc, so they stay in /private/tmp, never in a commit.
"""
import base64
import io
import json
import re
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bh_characters as chars  # noqa: E402

KINDS = {
    "npc": r"N\d+\.NBD",
    "player": r"P\d+_\d+\.nbd",
    "zombie": r"EP\d+_\d+\.nbd",
    "headnpc": r"HN\d+(_N)?\.NBD",
    "headplayer": r"HP\d+(_N)?\.nbd",
    "headenemy": r"HE\d+(_\d+)?(_N)?\.NBD",
}
CELL = 160          # one cell of a contact sheet
VIEW = 256          # one picture of a model
PER_ROW = 8
ROWS = 6


def decode(json_model):
    """[(positions Nx3, uv Nx2, [(material, indices Mx3)])] of a character_json result"""
    out = []
    for m in json_model["meshes"]:
        p = np.frombuffer(base64.b64decode(m["p"]), "<f4").reshape(-1, 3)
        uv = np.frombuffer(base64.b64decode(m["uv"]), "<f4").reshape(-1, 2)
        groups = [(g["m"], np.frombuffer(base64.b64decode(g["i"]), "<u4").reshape(-1, 3)) for g in m["groups"]]
        out.append((p, uv, groups))
    return out


def textures(game, name, tids):
    result = []
    for key in tids:
        try:
            png = chars.picture_png(game, key)
            result.append(np.asarray(Image.open(io.BytesIO(png)).convert("RGBA")))
        except Exception:
            result.append(None)
    return result


def draw(meshes, texs, side=False, size=VIEW):
    """An orthographic picture of the meshes, seen from the front (+z) or the side (+x), the figure fitted to the picture, z-buffered"""
    pts = np.concatenate([m[0] for m in meshes])
    if side:
        pts = pts[:, [2, 1, 0]]
    lo, hi = pts.min(0), pts.max(0)
    height = max(hi[1] - lo[1], 1.0)
    width = max(hi[0] - lo[0], 1.0)
    scale = min((size - 16) / height, (size - 16) / width)
    cx = (lo[0] + hi[0]) / 2
    image = np.zeros((size, size, 4), np.uint8)
    depth = np.full((size, size), -1e9, np.float32)
    for pos, uv, groups in meshes:
        q = pos[:, [2, 1, 0]] if side else pos
        sx = size / 2 + (q[:, 0] - cx) * scale
        sy = size - 8 - (q[:, 1] - lo[1]) * scale
        sz = q[:, 2]
        for material, tris in groups:
            tex = texs[material] if material < len(texs) else None
            for a, b, c in tris:
                x0, y0, x1, y1, x2, y2 = sx[a], sy[a], sx[b], sy[b], sx[c], sy[c]
                area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
                if abs(area) < 1e-6:
                    continue
                xa, xb = int(max(min(x0, x1, x2), 0)), int(min(max(x0, x1, x2), size - 1))
                ya, yb = int(max(min(y0, y1, y2), 0)), int(min(max(y0, y1, y2), size - 1))
                if xb < xa or yb < ya:
                    continue
                gx, gy = np.meshgrid(np.arange(xa, xb + 1) + 0.5, np.arange(ya, yb + 1) + 0.5)
                w0 = ((x1 - gx) * (y2 - gy) - (x2 - gx) * (y1 - gy)) / area
                w1 = ((x2 - gx) * (y0 - gy) - (x0 - gx) * (y2 - gy)) / area
                w2 = 1 - w0 - w1
                inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
                if not inside.any():
                    continue
                z = w0 * sz[a] + w1 * sz[b] + w2 * sz[c]
                region = depth[ya:yb + 1, xa:xb + 1]
                ok = inside & (z > region)
                if not ok.any():
                    continue
                u = w0 * uv[a, 0] + w1 * uv[b, 0] + w2 * uv[c, 0]
                v = w0 * uv[a, 1] + w1 * uv[b, 1] + w2 * uv[c, 1]
                if tex is not None:
                    th, tw = tex.shape[:2]
                    col = tex[(v % 1.0 * th).astype(int).clip(0, th - 1), (u % 1.0 * tw).astype(int).clip(0, tw - 1)]
                else:
                    col = np.full(ok.shape + (4,), 200, np.uint8)
                    col[..., 3] = 255
                solid = ok & (col[..., 3] > 8)
                image[ya:yb + 1, xa:xb + 1][solid] = col[solid]
                region[solid] = z[solid]
    return Image.fromarray(image, "RGBA")


def model_info(meshes, tids, size):
    pts = np.concatenate([m[0] for m in meshes])
    return {"size": size, "meshes": len(meshes), "triangles": int(sum(len(g[1]) for m in meshes for g in m[2])), "pictures": len(tids),
            "min": [round(float(x), 1) for x in pts.min(0)], "max": [round(float(x), 1) for x in pts.max(0)]}


def sheet(items, path, title):
    """A contact sheet: items = [(label, Image)]"""
    n = PER_ROW * ROWS
    pages = [items[i:i + n] for i in range(0, len(items), n)] or [[]]
    for number, page in enumerate(pages, 1):
        img = Image.new("RGB", (PER_ROW * CELL, ROWS * (CELL + 14) + 18), (40, 44, 52))
        d = ImageDraw.Draw(img)
        d.text((4, 3), f"{title} page {number}/{len(pages)}", fill=(230, 230, 230))
        for i, (label, im) in enumerate(page):
            x, y = (i % PER_ROW) * CELL, 18 + (i // PER_ROW) * (CELL + 14)
            small = im.resize((CELL, CELL), Image.LANCZOS)
            img.paste(small, (x, y), small)
            d.text((x + 3, y + CELL), label, fill=(255, 220, 120))
        img.save(str(path).replace(".png", f"{number}.png"))


def model_labels():
    """{model id: name} of src/cheats.cpp's ModelLabels (bungholio's Player 1 Character Model Modifier list)"""
    text = (Path(__file__).resolve().parent.parent / "src" / "cheats.cpp").read_text()
    start = text.index("const char* const ModelLabels[]")
    return {int(m.group(1), 16): m.group(2) for m in re.finditer(r'"([0-9a-f]{4}) ([^"]+)"', text[start:text.index("nullptr};", start)])}


def cell_label(name):
    """The sheet's text for a model file: an NPC file also gets its model id and the cheat list's name"""
    m = re.fullmatch(r"N(\d+)\.NBD", name, re.I)
    if not m:
        return name.rsplit(".", 1)[0]
    mid = int(m.group(1)) + 1
    return f"N{int(m.group(1)):02d} {mid:04x} {model_labels().get(mid, '')}"[:24]


def resheet(game, out):
    """Contact sheets from the per-model pictures (the left half of each is the front view), one set per kind, cells named by cell_label"""
    info = json.loads((out / f"{game}-models.json").read_text())
    for kind in KINDS:
        names = [n for n, v in info.items() if v["kind"] == kind and "error" not in v]
        items = []
        for name in names:
            both = Image.open(out / game / (name.rsplit(".", 1)[0] + ".png")).convert("RGBA")
            items.append((cell_label(name), both.crop((0, 0, VIEW, VIEW))))
        if items:
            sheet(items, out / f"{game}-{kind}-sheet.png", f"{game} {kind}")


def main(argv):
    if len(argv) == 4 and argv[1] == "--sheets":
        resheet(argv[2], Path(argv[3]))
        return 0
    if len(argv) < 3:
        print(__doc__)
        return 2
    game, out = argv[1], Path(argv[2])
    kinds = argv[3:] or list(KINDS)
    (out / game).mkdir(parents=True, exist_ok=True)
    members = chars._members(game)
    info = {}
    for kind in kinds:
        names = sorted((n for n in members if re.fullmatch(KINDS[kind], n, re.I)), key=lambda s: [int(x) if x.isdigit() else x for x in re.split(r"(\d+)", s.upper())])
        items = []
        for name in names:
            try:
                model = chars.character_json(game, name)
                meshes = decode(model)
                if not meshes:
                    raise ValueError("no drawable mesh")
                texs = textures(game, name, model["tids"])
                front, side = draw(meshes, texs), draw(meshes, texs, side=True)
                both = Image.new("RGBA", (VIEW * 2, VIEW), (0, 0, 0, 0))
                both.paste(front, (0, 0))
                both.paste(side, (VIEW, 0))
                bg = Image.new("RGBA", both.size, (70, 76, 90, 255))
                bg.alpha_composite(both)
                bg.convert("RGB").save(out / game / (name.rsplit(".", 1)[0] + ".png"))
                info[name] = {"kind": kind, **model_info(meshes, model["tids"], members[name.upper()].size)}
                items.append((name, front))
                print(game, name, info[name]["triangles"], flush=True)
            except Exception as e:
                info[name] = {"kind": kind, "size": members[name.upper()].size, "error": f"{type(e).__name__}: {e}"}
                print(game, name, "ERROR", e, flush=True)
        sheet(items, out / f"{game}-{kind}-sheet.png", f"{game} {kind}")
    (out / f"{game}-models.json").write_text(json.dumps(info, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
