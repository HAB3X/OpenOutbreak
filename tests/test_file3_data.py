#!/usr/bin/env python3
"""Checks of tools/bh_file3_data.py and bh_file3_registry.py (the pieces that need no disc; the real archive one reads File 1's disc named in local.json):

    python3 tests/test_file3_data.py
"""
import struct
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import bh_file3_data as data  # noqa: E402
import bh_file3_registry as reg  # noqa: E402


class PitPack(unittest.TestCase):
    def test_layout_is_the_games_momo_pack(self):
        entries = [b"a" * 10, b"b" * 64, b"", b"c" * 100, b"d"]
        pack = data.pit_pack(entries)
        magic, count = struct.unpack_from("<II", pack, 0)
        self.assertEqual((magic, count), (0x4F4D4F4D, 5))
        at = 0x40
        for i, entry in enumerate(entries):
            offset, size = struct.unpack_from("<II", pack, 8 + 8 * i)
            self.assertEqual((offset, size), (at, len(entry)))
            self.assertEqual(pack[offset:offset + size], entry)
            self.assertEqual(offset % 64, 0)
            at += -(-len(entry) // 64) * 64


class Overlay(unittest.TestCase):
    def test_a_patch_range_is_laid_over_the_bytes_it_covers_only(self):
        out = data.overlay(b"0123456789", 100, [(98, b"xxxx", 0), (108, b"yyyy", 0), (103, b"Z", 1), (50, b"q", 0)])
        self.assertEqual(out, b"xx234567yy")

    def test_a_keyboard_or_pad_variant_is_not_laid(self):
        self.assertEqual(data.overlay(b"abc", 0, [(1, b"Z", 2)]), b"abc")


class Registry(unittest.TestCase):
    def test_file1_archives_follow_file2s_27_members_two_each_in_registry_order(self):
        raw = reg.load()
        ids = reg.archive_ids(raw)
        self.assertEqual(list(ids.values()), [(27 + 2 * k, 28 + 2 * k) for k in range(5)])
        self.assertEqual(list(ids), reg.added(raw, "file1"))

    def test_a_number_twice_is_refused(self):
        import tempfile
        with tempfile.NamedTemporaryFile("w", suffix=".toml", delete=False) as f:
            f.write('[[source]]\nname = "file1"\n[[source]]\nname = "file2"\n[[scenario]]\nnumber = 1\nsource = "file1"\nname = "A"\n'
                    '[[scenario]]\nnumber = 1\nsource = "file2"\nname = "B"\n')
        with self.assertRaises(ValueError):
            reg.load(f.name)

    def test_the_header_lists_every_scenario(self):
        text = reg.header(reg.load())
        self.assertEqual(text.count("Source::File1"), 5)
        self.assertEqual(text.count("Source::File2"), 6)
        self.assertIn('{1, Source::File1, "Outbreak", 27, 28}', text)
        self.assertIn('{40, Source::File2, "Wild Things", -1, -1}', text)


class RealArchive(unittest.TestCase):
    def test_file1_scenario_1_gets_a_pit_pack_whose_entries_are_its_own_text_files(self):
        members, pictures = data.scenario_members(1, [])
        by_name = {n: d for n, d, _ in members}
        pack = by_name["pit_s001.dat"]
        for i, name in enumerate(data.PIT_MEMBERS):
            offset, size = struct.unpack_from("<II", pack, 8 + 8 * i)
            self.assertEqual(pack[offset:offset + size], by_name[name.format(n=1)])
        self.assertGreater(pictures, 0)
        self.assertEqual(members[-1][0], "pit_s001.dat")


class RoomSpots(unittest.TestCase):
    def test_a_room_gets_the_place_a_character_stands_who_comes_in_through_its_door(self):
        spots = {(room, variant): (x, z, turn) for room, variant, x, z, turn in reg.rooms({"scenario": [{"number": 1, "source": "file1", "name": "x"}]})[1]}
        x, z, turn = spots[(3, 0)]
        # (measured in the game: through the bar's door the toilets are entered at x 9430, z 13215, the door's own place 9370, 13200, facing 49152)
        self.assertAlmostEqual(x, 9430, delta=10)
        self.assertAlmostEqual(z, 13200, delta=30)
        self.assertEqual(turn, 49152)


if __name__ == "__main__":
    unittest.main()
