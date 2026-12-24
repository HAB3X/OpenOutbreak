#!/usr/bin/env python3
"""Compares two sets of pictures of the same moments and says which differ: the check for a change to how the game is drawn (a renderer
piece replaced, a quality row switched on) against pictures of the way that already works.

    picture_diff.py REFERENCE NEW [options]

REFERENCE and NEW are two PNG files, or two folders: every .png under REFERENCE is compared with the file of the same relative path
under NEW (a playtest.py run's shots/, a --snapshots folder, a --gs-replay folder). A picture missing from NEW is a failure.

Options:
  --tolerance N     a pixel differs when any colour channel is more than N apart (0-255; default 8)
  --allow P         a picture passes while at most P percent of its pixels differ (default 0.5)
  --region X0,Y0,X1,Y1   compare only this part, as fractions of the picture (0,0 top left; 1,1 bottom right); default all of it
  --ignore X0,Y0,X1,Y1   leave this part out (a clock, a counter); may be given more than once
  --out DIR         for each picture that fails: DIR/<name>.png with the reference, the new picture and their difference side by side
  --verbose         a line for every picture, not only the failures

Pictures of different sizes are compared at the smaller one's size: the larger is averaged down when it is a whole number of times
bigger (a 4x picture against a 1x one), otherwise resized. So a sharper picture of the same scene passes when its pixels average to
the reference's, and fails where something moved, changed colour or is missing.

The same check for a recording of the GS's side played back by two builds (--gs-replay) is the runtime's tools/compare_replays.py,
which also compares the pictures' hashes.

Prints one line for each failure and a last line with the counts. Exit 0: every picture passed. 1: some differ or are missing.
2: nothing to compare. Needs Pillow and NumPy."""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image


def box(text):
    """'x0,y0,x1,y1' as four fractions, checked"""
    values = [float(v) for v in text.split(",")]
    if len(values) != 4 or not (0 <= values[0] < values[2] <= 1 and 0 <= values[1] < values[3] <= 1):
        raise argparse.ArgumentTypeError(f"not a box of fractions x0,y0,x1,y1: {text}")
    return tuple(values)


def at_size(image, size):
    """IMAGE at SIZE (width, height): averaged down, or resized when it is not a whole number of times bigger"""
    if image.size == size:
        return image
    return image.resize(size, Image.BOX if image.width % size[0] == 0 and image.height % size[1] == 0 else Image.BILINEAR)


def pixels_of(fraction_box, width, height):
    x0, y0, x1, y1 = fraction_box
    return int(round(x0 * width)), int(round(y0 * height)), int(round(x1 * width)), int(round(y1 * height))


def compare(reference, new, tolerance=8, region=None, ignore=()):
    """Two pictures compared. Returns (percent of the compared pixels that differ, the mean difference of a channel over them, the
    differing pixels' bounding box in the compared size or None, and the two pictures and the mask of differing pixels as arrays)"""
    size = (min(reference.width, new.width), min(reference.height, new.height))
    a = np.asarray(at_size(reference.convert("RGB"), size), dtype=np.int16)
    b = np.asarray(at_size(new.convert("RGB"), size), dtype=np.int16)
    counted = np.zeros(a.shape[:2], dtype=bool)
    x0, y0, x1, y1 = pixels_of(region or (0, 0, 1, 1), *size)
    counted[y0:y1, x0:x1] = True
    for part in ignore:
        x0, y0, x1, y1 = pixels_of(part, *size)
        counted[y0:y1, x0:x1] = False
    total = int(counted.sum())
    if total == 0:
        raise ValueError("the region and the ignored parts leave nothing to compare")
    apart = np.abs(a - b)
    differs = (apart.max(axis=2) > tolerance) & counted
    ys, xs = np.nonzero(differs)
    bounds = (int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1) if len(xs) else None
    return 100.0 * len(xs) / total, float(apart[counted].mean()), bounds, a, b, differs


def side_by_side(a, b, differs, path):
    """The reference, the new picture and where they differ (white on the darkened reference), in one PNG"""
    marked = (a // 3).astype(np.uint8)
    marked[differs] = 255
    sheet = np.concatenate([a.astype(np.uint8), b.astype(np.uint8), marked], axis=1)
    path.parent.mkdir(parents=True, exist_ok=True)
    Image.fromarray(sheet).save(path)


def pairs(reference, new):
    """(name, reference file, new file or None) for the two files, or for every .png under the reference folder"""
    if reference.is_file():
        return [(reference.name, reference, new if new.is_file() else None)]
    found = []
    for file in sorted(reference.rglob("*.png")):
        name = file.relative_to(reference)
        found.append((str(name), file, new / name if (new / name).is_file() else None))
    return found


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("reference", type=Path)
    ap.add_argument("new", type=Path)
    ap.add_argument("--tolerance", type=int, default=8)
    ap.add_argument("--allow", type=float, default=0.5)
    ap.add_argument("--region", type=box)
    ap.add_argument("--ignore", type=box, action="append", default=[])
    ap.add_argument("--out", type=Path)
    ap.add_argument("--verbose", action="store_true")
    a = ap.parse_args(argv)

    found = pairs(a.reference, a.new)
    if not found:
        print(f"picture_diff: no pictures under {a.reference}")
        return 2
    failed = missing = 0
    for name, reference, new in found:
        if new is None:
            missing += 1
            print(f"MISSING  {name}")
            continue
        with Image.open(reference) as r, Image.open(new) as n:
            percent, mean, bounds, ra, na, differs = compare(r, n, a.tolerance, a.region, a.ignore)
        passed = percent <= a.allow
        if not passed:
            failed += 1
            if a.out is not None:
                side_by_side(ra, na, differs, a.out / Path(name).with_suffix(".png"))
        if not passed or a.verbose:
            where = f", inside {bounds[0]},{bounds[1]} to {bounds[2]},{bounds[3]}" if bounds else ""
            print(f"{'ok      ' if passed else 'DIFFERS '} {name}: {percent:.2f}% of pixels differ (mean {mean:.2f}){where}")
    print(f"picture_diff: {len(found)} pictures, {len(found) - failed - missing} the same, {failed} differ, {missing} missing "
          f"(tolerance {a.tolerance}, allowed {a.allow}%)")
    return 1 if failed or missing else 0


if __name__ == "__main__":
    sys.exit(main())
