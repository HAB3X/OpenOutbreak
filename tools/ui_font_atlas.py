#!/usr/bin/env python3
"""Cuts the game's own font into a glyph set for the preview (docs/research/ui-preview.md).

    ui_font_atlas.py GAME            # runs the game once with BH_FONT_SHEET=1, takes the picture, cuts the letters
    ui_font_atlas.py --from PICTURE  # cuts a picture of the sheet already taken

The glyphs are game art: they are written to ~/.cache/openoutbreak-preview/glyphs/ (one PNG a letter, white with the glyph's coverage as
alpha, and glyphs.json with the scale the picture was taken at) and are never part of the repository.
"""
import argparse
import json
import os
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
CACHE = Path.home() / ".cache" / "openoutbreak-preview"
SLOT = Path.home() / "Developer" / "outbreak-decomp" / "scratch-search" / "slot.py"
SIZE = 0x18
ADVANCE = SIZE // 2
COLS, FIRST, COUNT = 16, 0x20, 95


def shoot(game):
    shots = CACHE / "sheet" / "shots"
    if shots.exists():
        for f in shots.glob("*.png"):
            f.unlink()
    shots.mkdir(parents=True, exist_ok=True)
    discs = json.load(open(ROOT / "local.json"))
    cmd = [str(ROOT / "build" / f"biohazard-{game}"), "--disc", discs[game], "--patch", str(ROOT / "build" / f"english-{game}.patch"),
           "--headless", "--run-seconds", "40", "--mute", "--scale", "4", "--snapshot-every", "4", "--snapshots", str(shots),
           "--memcards", str(CACHE / "card"), "--settings", str(CACHE / "card")]
    if SLOT.exists():
        cmd = [sys.executable, str(SLOT), "-k", "dump", "-n", "1", "--"] + cmd
    subprocess.run(cmd, env={**os.environ, "BH_FONT_SHEET": "1"}, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=1800)
    pics = sorted(shots.glob("*.png"))
    if not pics:
        sys.exit("ui_font_atlas: the game took no picture")
    return pics[-6:]


def corners(img):
    """The four white marks: their bounding boxes in pixels (top-left, top-right, bottom-left, bottom-right), each looked for round where the
    picture's layout puts it (the picture is 640 x 448 units drawn 2.4 x 4 pixels a unit at --scale 4, a pillar of 268 pixels beside it)."""
    g = img.convert("L")
    w, h = g.size
    px = g.load()
    kx, ky = 2.4 * w / 2048.0, 4.0 * h / 1792.0
    ox, oy = 268.0 * w / 2048.0, 20.0 * h / 1792.0
    boxes = []
    for ux, uy in ((10, 10), (620, 10), (10, 430), (620, 430)):
        cx, cy = ox + (ux + 5) * kx, oy + (uy + 5) * ky
        xs, ys = [], []
        for y in range(int(cy - 40), int(cy + 40)):
            for x in range(int(cx - 40), int(cx + 40)):
                if 0 <= x < w and 0 <= y < h and px[x, y] > 50:
                    xs.append(x)
                    ys.append(y)
        if not xs:
            sys.exit("ui_font_atlas: a corner mark is missing from the picture")
        boxes.append((min(xs), min(ys), max(xs) + 1, max(ys) + 1))
    return boxes


def cut(pictures):
    # The movie playing behind the sheet moves, the letters do not: each pixel's lowest value over the pictures is the letters alone
    from PIL import ImageChops
    img = Image.open(pictures[0]).convert("RGB")
    for more in pictures[1:]:
        img = ImageChops.darker(img, Image.open(more).convert("RGB"))
    tl, tr, bl, br = corners(img)
    # picture units to pixels: the marks are 10 units wide, at x 10 and 620, y 10 and 430
    sx = (tr[0] - tl[0]) / 610.0
    sy = (bl[1] - tl[1]) / 420.0
    ox = tl[0] - 10 * sx
    oy = tl[1] - 10 * sy
    out = CACHE / "glyphs"
    out.mkdir(parents=True, exist_ok=True)
    gray = img.convert("L")
    for i in range(COUNT):
        ch = FIRST + i
        cx, cy = 20 + (i % COLS) * 36, 24 + (i // COLS) * 56
        box = (round(ox + (cx - 1) * sx), round(oy + (cy - 2) * sy), round(ox + (cx + ADVANCE + 1) * sx), round(oy + (cy + SIZE + 8) * sy))
        cell = gray.crop(box).convert("RGBA")
        alpha = gray.crop(box)
        glyph = Image.new("RGBA", cell.size, (255, 255, 255, 0))
        glyph.putalpha(alpha)
        glyph.save(out / f"{ch:02x}.png")
    json.dump({"sx": sx, "sy": sy, "size": SIZE, "advance": ADVANCE, "pad_x": 1, "pad_top": 2, "pad_bottom": 8}, open(out / "glyphs.json", "w"))
    print(f"{COUNT} glyphs in {out} (picture units to pixels: {sx:.3f} x {sy:.3f})")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", nargs="?", default="file2")
    ap.add_argument("--from", dest="source", nargs="+")
    a = ap.parse_args()
    CACHE.mkdir(parents=True, exist_ok=True)
    cut([Path(x) for x in a.source] if a.source else shoot(a.game))
    return 0


if __name__ == "__main__":
    sys.exit(main())
