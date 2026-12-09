#!/usr/bin/env python3
"""Checks a picture of the window at 21:9 or 32:9 with HUD placement Edges and the performance counter and run timer switched on: the counter (green
text, top right) must stand at the picture's right edge and the timer (yellow text, top left) at its left edge. Both followed the rule only
partly once (the game draws its text after the boxes of the frame, so the counter's letters stayed in the middle).

    hud_edges_check.py PICTURE.png [--run GAME]

--run GAME takes the picture first (tools/display_shots.py: 2560x1080, aspect 21:9, Edges, counter and timer on) and checks it. Exit 0 when both
stand at their edges, 1 when not."""
import argparse
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))


def columns(picture, test):
    pixels = np.asarray(Image.open(picture).convert("RGB")).astype(int)
    top = pixels[: pixels.shape[0] // 8]
    r, g, b = top[..., 0], top[..., 1], top[..., 2]
    where = np.nonzero(test(r, g, b))[1]
    return (where.min() / pixels.shape[1], where.max() / pixels.shape[1]) if where.size > 40 else None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("picture")
    ap.add_argument("--run")
    a = ap.parse_args()
    picture = a.picture
    if a.run:
        import display_shots
        out = tempfile.mkdtemp()
        display_shots.take(a.run, out, aspect=2, hud=1, window="2560x1080", scale=4, scene="bar" if a.run == "file1" else "zoo", wait=25.0, name="hud-edges",
                           options="Display: Performance counter = On\nGameplay: Run timer = Top left\n", prekeys=["W"])
        picture = str(Path(out) / "hud-edges.png")
    counter = columns(picture, lambda r, g, b: (g > 200) & (g - r > 80) & (g - b > 60))
    timer = columns(picture, lambda r, g, b: (r > 200) & (g > 180) & (b < 170) & (r - b > 60))
    ok = True
    if counter is None or counter[1] < 0.97:
        print(f"FAIL the performance counter's text ends at {counter and round(counter[1], 3)} of the picture's width: not at the right edge")
        ok = False
    if timer is None or timer[0] > 0.03:
        print(f"FAIL the run timer's text starts at {timer and round(timer[0], 3)} of the picture's width: not at the left edge")
        ok = False
    if ok:
        print(f"ok: the counter ends at {counter[1]:.3f} and the timer starts at {timer[0]:.3f} of the picture's width")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
