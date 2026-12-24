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
import bh_archive  # noqa: E402
import bh_cross_room as cross  # noqa: E402
import bh_cross_scenario as scenario  # noqa: E402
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


class ScenarioNames(unittest.TestCase):
    def test_names_that_carry_the_scenario_number_change(self):
        for name, new in [("r0010100.rdt", "r0400100.rdt"), ("R0011800_old.FOG", "R0401800_old.FOG"), ("DEF01.NBD", "DEF40.NBD"),
                          ("item00100.tbl", "item04000.tbl"), ("sp010100.bin", "sp400100.bin"), ("spm010508.bin", "spm400508.bin"),
                          ("r01.rtp", "r40.rtp"), ("sgl_e001.emd", "sgl_e040.emd"), ("dm001.bin", "dm040.bin"), ("r001_402.sld", "r040_402.sld")]:
            self.assertEqual(scenario.renamed(name, 1, 40), new)

    def test_names_that_only_look_like_the_number_stay(self):
        for name in ["dm0100A.BIN", "OBJ02_01_A_00.NBD", "r006_b61.sld", "OBJ00_06_A_00.NBD"]:
            self.assertEqual(scenario.renamed(name, 1, 40), name)

    def test_every_real_file1_scenario_renames_without_two_names_colliding(self):
        for number in (1, 2, 28, 35, 41):
            names = [scenario.renamed(n, number, 40) for n, _ in bh_archive.Archive("file1").open(f"/NETBIO00.DAT/r{number:03d}.afs").members()]
            self.assertEqual(len(names), len({n.lower() for n in names}), f"scenario {number}")

    def test_the_list_file_names_match_the_games_own_for_an_unchanged_pack(self):
        holder = dict(bh_archive.Archive("file2").open("/NETBIO00.DAT").members())
        head = holder["r040_h.bin"].read()
        pictures = int.from_bytes(head[:4], "little")
        names = [n for n, _ in holder["r040.afs"].members()]
        self.assertEqual(scenario.names_list(names, pictures), head)

    def test_afs_bytes_reads_back_through_the_archive_reader(self):
        pack = dict(bh_archive.Archive("file2").open("/NETBIO00.DAT").members())["r040.afs"]
        members = [(n, m.read()) for n, m in pack.members()][:5]
        block = pack.read()
        names_at = int.from_bytes(block[8 + 8 * len(pack.members()):][:4], "little")
        records = [block[names_at + 48 * i:names_at + 48 * i + 48] for i in range(5)]
        built = scenario.afs_bytes(members, records)
        self.assertEqual(built[:4], b"AFS\0")
        count = int.from_bytes(built[4:8], "little")
        self.assertEqual(count, 5)
        for i, (name, data) in enumerate(members):
            offset, size = int.from_bytes(built[8 + 8 * i:12 + 8 * i], "little"), int.from_bytes(built[12 + 8 * i:16 + 8 * i], "little")
            self.assertEqual(built[offset:offset + size], data)
            self.assertEqual(offset % 2048, 0)


if __name__ == "__main__":
    unittest.main()
