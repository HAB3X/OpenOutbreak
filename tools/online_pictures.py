#!/usr/bin/env python3
"""The Online screens' pictures with the game's own glyphs: what tests/native_online_test.cpp recorded (ONLINE_TEST_PICS=DIR) drawn by tools/ui_render.py
from the glyph set in ~/.cache/openoutbreak-preview/glyphs (tools/ui_font_atlas.py cuts it from the game). Writes NAME.png beside each NAME.txt, at 2x by default,
and prints what ui_render's check finds (text out of its box, and the like).     online_pictures.py DIR [--scale N]"""
import argparse
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ui_render  # noqa: E402


def ops_of(txt):
    ops = []
    for line in txt.read_text(errors="replace").splitlines():
        if line.startswith("B "):
            x0, y0, x1, y1, rgba = map(int, line.split()[1:6])
            ops.append(("box", x0, y0, x1, y1, rgba))
        elif line.startswith("T "):
            _, x, y, size, rgba, text = line.split(" ", 5)
            ops.append(("text", int(x), int(y), int(rgba), int(size), text))
    return ops


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder")
    ap.add_argument("--scale", type=int, default=2)
    a = ap.parse_args()
    for txt in sorted(Path(a.folder).glob("*.txt")):
        ops = ops_of(txt)
        for problem in ui_render.check(ops):
            print(f"{txt.stem}: {problem}")
        ui_render.render(ops, a.scale, None, None).save(txt.with_suffix(".png"))
        print(txt.with_suffix(".png"))


if __name__ == "__main__":
    sys.exit(main())
