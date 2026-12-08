#!/usr/bin/env python3
"""Checks of tools/bh_cross_room.py's pieces (they read the disc images named in local.json; no game runs):

    python3 tests/test_cross_room.py
"""
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import bh_collision  # noqa: E402
import bh_cross_room as cross  # noqa: E402
import bh_model  # noqa: E402


class GroundHeight(unittest.TestCase):
    def test_file1_ground_read_by_file2_is_negated_and_faces_up(self):
        ground = cross._member("file1", 1, "g0010100.bin")
        converted = bh_collision.Collision(cross.ground_converted(ground, "file1", "file2"))
        original = bh_collision.Collision(ground)
        self.assertEqual(len(converted.triangles), len(original.triangles))
        raised = [t for t in converted.triangles if any(abs(v[1] + 20) < 1e-3 for v in t.p)]
        self.assertTrue(raised, "the bar's raised floor (y 20 in File 1) should be at -20 for File 2")
        for t in converted.triangles:
            self.assertGreater(t.normal[1], 0.9, "ground triangles must face up")

    def test_there_and_back_is_the_same_ground(self):
        ground = cross._member("file1", 1, "g0010100.bin")
        back = cross.ground_converted(cross.ground_converted(ground, "file1", "file2"), "file2", "file1")
        a, b = bh_collision.Collision(ground), bh_collision.Collision(back)
        heights = lambda c: sorted(round(v[1], 2) + 0.0 for t in c.triangles for v in t.p)
        self.assertEqual(heights(a), heights(b))


class PictureNumbers(unittest.TestCase):
    def test_model_pictures_become_consecutive_from_first(self):
        data = cross._member("file1", 1, "r0010100.nbd")
        out, order = cross.renumbered_model(data, 1000)
        model = bh_model.Model(out)
        self.assertEqual(sorted(set(model.pictures())), list(range(1000, 1000 + len(order))))
        self.assertEqual(len(model.pictures()), len(bh_model.Model(data).pictures()))

    def test_every_material_still_shows_its_own_picture(self):
        data = cross._member("file1", 1, "r0010100.nbd")
        before, after = bh_model.Model(data), bh_model.Model(cross.renumbered_model(data, 1000)[0])
        _, order = cross.renumbered_model(data, 1000)
        for material in range(len(before.materials()[0])):
            self.assertEqual(after.picture_of(material), 1000 + order.index(before.picture_of(material)))


if __name__ == "__main__":
    unittest.main()
