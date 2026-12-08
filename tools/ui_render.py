#!/usr/bin/env python3
"""Draws the preview's draw ops (build/ui_preview) as a picture, and checks them (docs/research/ui-preview.md).

    ui_render.py OPS.txt OUT.png [--scale N] [--background PICTURE] [--glyphs ATLAS_DIR] [--check]

OPS.txt: one line a box ("box x0 y0 x1 y1 rgba") or text ("text x y rgba size string"), in the picture's 640 x 448; rgba as the game's font takes
colours (red lowest, 0x80 a channel's own value). The text uses the game's own glyphs from ~/.cache/openoutbreak-preview/glyphs (tools/ui_font_atlas.py cuts them;
one picture a character, kept outside the repository, it is game art); otherwise a monospaced font at the game's letter width (half the size).
--check prints what looks wrong: text that runs out of its screen, boxes over the edge, more rows than the list shows.
"""
import argparse
import json
import os
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

W, H = 640, 448
FONTS = ["/System/Library/Fonts/Menlo.ttc", "/System/Library/Fonts/Monaco.ttf", "/Library/Fonts/Courier New.ttf",
         "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", "C:/Windows/Fonts/consola.ttf"]


def colour(c):
    r, g, b, a = c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF, (c >> 24) & 0xFF
    return min(255, r * 2), min(255, g * 2), min(255, b * 2), min(255, a * 2)


def read_ops(path):
    ops = []
    for line in open(path, encoding="utf-8", errors="replace"):
        f = line.rstrip("\n").split("\t")
        if f[0] == "box" and len(f) >= 6:
            ops.append(("box", int(f[1]), int(f[2]), int(f[3]), int(f[4]), int(f[5], 16)))
        elif f[0] == "text" and len(f) >= 6:
            ops.append(("text", int(f[1]), int(f[2]), int(f[3], 16), int(f[4]), "\t".join(f[5:])))
    return ops


def monospaced(px_advance):
    """A monospaced font whose letters advance px_advance pixels."""
    for path in FONTS:
        if os.path.exists(path):
            size = 40
            font = ImageFont.truetype(path, size)
            advance = font.getlength("M")
            return ImageFont.truetype(path, max(4, round(size * px_advance / advance))), path
    return ImageFont.load_default(), None


GLYPHS = Path.home() / ".cache" / "openoutbreak-preview" / "glyphs"


def load_glyphs(folder):
    """The game's own letters (tools/ui_font_atlas.py), or None."""
    folder = Path(folder) if folder else GLYPHS
    meta = folder / "glyphs.json"
    if not meta.exists():
        return None
    info = json.load(open(meta))
    letters = {}
    for code in range(0x20, 0x7F):
        f = folder / f"{code:02x}.png"
        if f.exists():
            letters[chr(code)] = Image.open(f).convert("RGBA")
    return info, letters


def draw_glyphs(img, x, y, text, size, rgba, loaded, scale):
    """Text drawn with the game's letters: each tinted by the colour and placed at the game's advance (half the size)."""
    info, letters = loaded
    f = size / info["size"]
    r, g, b, a = rgba
    for i, ch in enumerate(text):
        glyph = letters.get(ch) or letters.get("?")
        if glyph is None or ch == " ":
            continue
        w = max(1, round(glyph.size[0] / info["sx"] * f * scale))
        h = max(1, round(glyph.size[1] / info["sy"] * f * scale))
        small = glyph.resize((w, h), Image.LANCZOS)
        tint = Image.new("RGBA", small.size, (r, g, b, 255))
        alpha = small.getchannel("A").point(lambda v: v * a // 255)
        tint.putalpha(alpha)
        px = round((x + i * (size // 2) - info["pad_x"] * f) * scale)
        py = round((y - info["pad_top"] * f) * scale)
        img.alpha_composite(tint, (max(0, px), max(0, py)))


def render(ops, scale, background, glyphs):
    loaded = None if glyphs == "none" else load_glyphs(glyphs)
    img = Image.new("RGBA", (W * scale, H * scale), (0, 0, 0, 255))
    if background:
        img.paste(Image.open(background).convert("RGBA").resize((W * scale, H * scale)), (0, 0))
    layer = Image.new("RGBA", img.size, (0, 0, 0, 0))
    cache = {}
    for op in ops:
        if op[0] == "box":
            _, x0, y0, x1, y1, c = op
            r, g, b, a = colour(c)
            part = Image.new("RGBA", (max(0, (x1 - x0) * scale), max(0, (y1 - y0) * scale)), (r, g, b, a))
            if part.size[0] > 0 and part.size[1] > 0:
                base = img.crop((x0 * scale, y0 * scale, x1 * scale, y1 * scale))
                img.paste(Image.alpha_composite(base, part), (x0 * scale, y0 * scale))
        else:
            _, x, y, c, size, text = op
            advance = size // 2
            r, g, b, a = colour(c)
            if loaded is None and size not in cache:
                cache[size] = monospaced(advance * scale)[0]
            if loaded is not None:
                draw_glyphs(img, x, y, text, size, (r, g, b, a), loaded, scale)
                continue
            font = cache[size]
            for i, ch in enumerate(text):
                part = Image.new("RGBA", img.size, (0, 0, 0, 0))
                ImageDraw.Draw(part).text(((x + i * advance) * scale, y * scale), ch, font=font, fill=(r, g, b, a))
                img = Image.alpha_composite(img, part)
    return img.convert("RGB")


def check(ops):
    problems = []
    for op in ops:
        if op[0] == "text":
            _, x, y, c, size, text = op
            end = x + len(text) * (size // 2)
            if end > W - 8:
                problems.append(f"text runs off the picture ({end} > {W - 8}): {text[:40]!r} at {x},{y}")
            if y + size > H:
                problems.append(f"text below the picture: {text[:40]!r} at {x},{y}")
        else:
            _, x0, y0, x1, y1, c = op
            if x1 > W or y1 > H or x0 < 0 or y0 < 0:
                problems.append(f"box over the picture's edge: {x0},{y0},{x1},{y1}")
    # a text wider than the box it starts in: the narrowest box that holds its first letter and ends after it starts
    boxes = [o for o in ops if o[0] == "box" and (o[3] - o[1]) < W - 40]
    for op in ops:
        if op[0] != "text":
            continue
        _, x, y, c, size, text = op
        end = x + len(text) * (size // 2)
        holders = [b for b in boxes if b[1] <= x < b[3] and b[2] <= y < b[4] and (b[3] - b[1]) > 8 and (b[4] - b[2]) > 8]
        if holders:
            inner = min(holders, key=lambda b: (b[3] - b[1]) * (b[4] - b[2]))
            if end > inner[3] + 1:
                problems.append(f"text wider than its box ({end} > {inner[3]}): {text[:40]!r} at {x},{y}")
    return problems


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ops")
    ap.add_argument("out")
    ap.add_argument("--scale", type=int, default=3)
    ap.add_argument("--background")
    ap.add_argument("--glyphs")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    ops = read_ops(a.ops)
    if a.check:
        for p in check(ops):
            print("CHECK:", p)
    render(ops, a.scale, a.background, a.glyphs).save(a.out)
    print(f"{a.out}: {len(ops)} ops")


if __name__ == "__main__":
    sys.exit(main())
