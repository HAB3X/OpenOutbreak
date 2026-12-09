#!/usr/bin/env python3
"""Checks of tools/bh_file3_convert.py (the synthetic ones need no disc; the real one reads File 1's disc named in local.json):

    python3 tests/test_file3_convert.py
"""
import struct
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import bh_file3_convert as convert  # noqa: E402


def record(room, variant, mode, number, x):
    r = bytearray(96)
    r[0], r[1], r[2] = 1, number, 1                 # (kind 1, the number in its group)
    struct.pack_into("<3i", r, 16, x, 0, 0)
    r[convert.ROOM_BYTE], r[convert.VARIANT_BYTE], r[convert.MODE_BYTE] = room, variant, mode
    return bytes(r)


def file_of(groups):
    """An enemy file of `groups` [[records]]: the pairs, the groups, the end mark"""
    head = 8 * (len(groups) + 1)
    pairs, body = [], bytearray()
    for g in groups:
        pairs.append((head + len(body), 96 * len(g)))
        body += b"".join(g)
    pairs.append((head + len(body), 4))
    return b"".join(struct.pack("<II", *p) for p in pairs) + bytes(body) + b"\xff\xff\xff\xff"


def read(data):
    """[(room, variant, mask, x)] of the records in file order"""
    out = []
    for offset, size in convert._groups(data):
        for k in range(size // 96):
            r = data[offset + 96 * k:offset + 96 * k + 96]
            out.append((r[convert.ROOM_BYTE], r[convert.VARIANT_BYTE], r[convert.MODE_BYTE], struct.unpack_from("<i", r, 16)[0]))
    return out


class EnemyFile(unittest.TestCase):
    def test_the_same_enemy_in_all_four_copies_is_one_record_for_all_modes(self):
        data = file_of([[record(1, 0, m, 0, 500)] for m in range(4)])
        self.assertEqual(read(convert.enemy_file(data)), [(1, 0, 0x0F, 500)])

    def test_an_enemy_in_some_copies_only_has_those_modes(self):
        # two enemies in the hard copies (2, 3), one in all
        data = file_of([[record(1, 0, m, 0, 100)] + ([record(1, 0, m, 1, 200)] if m >= 2 else []) for m in range(4)])
        self.assertEqual(sorted(read(convert.enemy_file(data))), [(1, 0, 0x0C, 200), (1, 0, 0x0F, 100)])

    def test_rooms_and_variants_stay_apart(self):
        data = file_of([[record(r, v, m, 0, 10 * r + v)] for r, v in ((1, 0), (1, 1), (2, 0)) for m in range(4)])
        self.assertEqual(read(convert.enemy_file(data)), [(1, 0, 0x0F, 10), (1, 1, 0x0F, 11), (2, 0, 0x0F, 20)])

    def test_two_different_records_never_share_a_number(self):
        data = file_of([[record(1, 0, 0, 3, 100)], [record(1, 0, 1, 3, 200)]])
        out = convert.enemy_file(data)
        numbers = [out[offset + 1] for offset, size in convert._groups(out) for offset in range(offset, offset + size, 96)]
        self.assertEqual(len(set(numbers)), 2)

    def test_the_head_and_end_mark_are_the_games_layout(self):
        out = convert.enemy_file(file_of([[record(1, 0, m, 0, 5)] for m in range(4)]))
        first, size = struct.unpack_from("<II", out, 0)
        self.assertEqual(first, 16)                       # one group and the end pair: the group starts after them
        end_offset, end_size = struct.unpack_from("<II", out, 8)
        self.assertEqual((end_offset, end_size), (16 + 96, 4))
        self.assertEqual(out[-4:], b"\xff\xff\xff\xff")

    def test_a_difficulty_outside_the_four_is_refused(self):
        with self.assertRaises(ValueError):
            convert.enemy_file(file_of([[record(1, 0, 4, 0, 5)]]))


class RealEnemyFile(unittest.TestCase):
    def test_each_copy_of_file1_scenario_1_is_what_its_mode_sees(self):
        import bh_archive
        data = bh_archive.Archive("file1").open("/NETBIO00.DAT/r001.afs/sgl_e001.emd").read()
        converted = convert.enemy_file(data)
        before, after = read(data), read(converted)
        for mode in range(4):
            seen = sorted((r, v, x) for r, v, m, x in before if m == mode)
            kept = sorted((r, v, x) for r, v, m, x in after if m & (1 << mode))
            self.assertEqual(seen, kept, f"mode {mode}")


if __name__ == "__main__":
    unittest.main()
