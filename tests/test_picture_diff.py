#!/usr/bin/env python3
"""Checks of tools/picture_diff.py on pictures made here: no game, no disc.

    python3 tests/test_picture_diff.py
"""
import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

try:
    import numpy  # noqa: F401
    from PIL import Image, ImageDraw
except ImportError as missing:
    # (ctest's skip: the tool needs both, and this Python has not got them)
    print(f"skipped: {missing}; install Pillow and NumPy for {sys.executable}")
    sys.exit(77)

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import picture_diff as D  # noqa: E402


def scene(scale=1, shadow_at=40, colour=(96, 112, 128)):
    """A floor with a dark square on it (a shadow), drawn at a scale"""
    image = Image.new("RGB", (160 * scale, 112 * scale), colour)
    ImageDraw.Draw(image).rectangle([shadow_at * scale, 30 * scale, (shadow_at + 40) * scale - 1, 70 * scale - 1], fill=(68, 84, 100))
    return image


def run(*argv):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        code = D.main([str(v) for v in argv])
    return code, out.getvalue()


class Compare(unittest.TestCase):
    def test_same_picture(self):
        percent, mean, bounds, *_ = D.compare(scene(), scene())
        self.assertEqual((percent, mean, bounds), (0.0, 0.0, None))

    def test_sharper_picture_of_the_same_scene_passes(self):
        percent, _, bounds, *_ = D.compare(scene(), scene(4))
        self.assertEqual((percent, bounds), (0.0, None))

    def test_moved_shadow_is_found_where_it_is(self):
        percent, _, bounds, *_ = D.compare(scene(), scene(shadow_at=44))
        # (4 columns uncovered on the left, 4 covered on the right, 40 rows each)
        self.assertAlmostEqual(percent, 100.0 * 320 / (160 * 112))
        self.assertEqual(bounds, (40, 30, 84, 70))

    def test_tolerance(self):
        nearly = scene(colour=(100, 112, 128))
        self.assertEqual(D.compare(scene(), nearly, tolerance=8)[0], 0.0)
        self.assertGreater(D.compare(scene(), nearly, tolerance=2)[0], 50.0)

    def test_region_and_ignore(self):
        moved = scene(shadow_at=44)
        self.assertEqual(D.compare(scene(), moved, region=(0, 0.7, 1, 1))[0], 0.0)
        self.assertEqual(D.compare(scene(), moved, ignore=[(0.2, 0.2, 0.6, 0.7)])[0], 0.0)
        with self.assertRaises(ValueError):
            D.compare(scene(), moved, region=(0, 0, 0.5, 0.5), ignore=[(0, 0, 1, 1)])

    def test_other_shape_is_resized_not_refused(self):
        wide = scene().resize((213, 112))
        self.assertLess(D.compare(scene(), wide)[0], 100.0)


class CommandLine(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        for side in ("reference", "new"):
            (self.root / side / "shots").mkdir(parents=True)
        scene().save(self.root / "reference" / "shots" / "a.png")
        scene().save(self.root / "reference" / "shots" / "b.png")

    def tearDown(self):
        self.folder.cleanup()

    def test_folders_pass(self):
        scene(4).save(self.root / "new" / "shots" / "a.png")
        scene().save(self.root / "new" / "shots" / "b.png")
        code, text = run(self.root / "reference", self.root / "new")
        self.assertEqual(code, 0)
        self.assertEqual(text.strip(), "picture_diff: 2 pictures, 2 the same, 0 differ, 0 missing (tolerance 8, allowed 0.5%)")

    def test_a_difference_and_a_missing_picture_fail_and_are_named(self):
        scene(shadow_at=60).save(self.root / "new" / "shots" / "a.png")
        code, text = run(self.root / "reference", self.root / "new", "--out", self.root / "diff")
        self.assertEqual(code, 1)
        self.assertIn("DIFFERS  shots/a.png", text)
        self.assertIn("MISSING  shots/b.png", text)
        self.assertIn("0 the same, 1 differ, 1 missing", text)
        with Image.open(self.root / "diff" / "shots" / "a.png") as sheet:
            self.assertEqual(sheet.size, (480, 112))

    def test_allow_lets_a_small_difference_pass(self):
        scene(shadow_at=41).save(self.root / "new" / "shots" / "a.png")
        scene().save(self.root / "new" / "shots" / "b.png")
        self.assertEqual(run(self.root / "reference", self.root / "new")[0], 0)
        self.assertEqual(run(self.root / "reference", self.root / "new", "--allow", 0.1)[0], 1)

    def test_two_files_and_nothing_to_compare(self):
        a = self.root / "reference" / "shots" / "a.png"
        self.assertEqual(run(a, a)[0], 0)
        (self.root / "empty").mkdir()
        self.assertEqual(run(self.root / "empty", self.root / "new")[0], 2)


if __name__ == "__main__":
    unittest.main()
