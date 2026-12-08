#!/usr/bin/env python3
"""Draws what tests/native_online_test.cpp recorded (ONLINE_TEST_PICS=DIR) as pictures, 2x, in a stand-in monospace font (not the game's): a check
of the layout (what fits, what lines up) before the game itself is run.   online_preview.py DIR"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def colour(rgba):
    # the game's packing: alpha, then half-values of blue, green, red
    a, b, g, r = (rgba >> 24) & 0xFF, (rgba >> 16) & 0xFF, (rgba >> 8) & 0xFF, rgba & 0xFF
    return min(255, r * 2), min(255, g * 2), min(255, b * 2), min(255, a * 2)


def draw(path, out, scale=2):
    image = Image.new("RGBA", (640 * scale, 448 * scale), (18, 22, 40, 255))
    fonts = {}
    for line in path.read_text().splitlines():
        parts = line.split(" ", 5 if line.startswith("T") else 5)
        if line.startswith("B "):
            x0, y0, x1, y1, rgba = map(int, line.split()[1:6])
            layer = Image.new("RGBA", image.size, (0, 0, 0, 0))
            ImageDraw.Draw(layer).rectangle([x0 * scale, y0 * scale, x1 * scale - 1, y1 * scale - 1], fill=colour(rgba))
            image = Image.alpha_composite(image, layer)
        elif line.startswith("T "):
            _, x, y, size, rgba, text = line.split(" ", 5)
            width = {0x12: 9, 0x14: 10, 0x18: 12}.get(int(size), 10)
            key = width * scale
            if key not in fonts:
                fonts[key] = ImageFont.truetype("/System/Library/Fonts/Menlo.ttc", int(key * 1.6))
            layer = Image.new("RGBA", image.size, (0, 0, 0, 0))
            ImageDraw.Draw(layer).text((int(x) * scale, int(y) * scale), text, font=fonts[key], fill=colour(int(rgba)))
            image = Image.alpha_composite(image, layer)
    image.save(out)


folder = Path(sys.argv[1])
for txt in sorted(folder.glob("*.txt")):
    draw(txt, txt.with_suffix(".png"))
    print(txt.with_suffix(".png"))
