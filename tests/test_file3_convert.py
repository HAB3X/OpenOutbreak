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


def event_header(slots, tail=b""):
    """An event file: the 0x20 header words from `slots` {index: offset}, then `tail`"""
    head = [0] * 32
    for i, v in slots.items():
        head[i] = v
    return struct.pack("<32I", *head) + tail


class EventFile(unittest.TestCase):
    def tables(self, extra=b""):
        """a file whose tables sit one after another: slot 8's list, 9's plain list, 10 and 11's groups, 12's empty list, 13's values, 14 and 15's lists"""
        parts = {8: struct.pack("<3H", 5, 6, 0xFF), 9: struct.pack("<3H", 0, 0, 0xFF), 10: struct.pack("<4H", 1, 0xFFFF, 7, 0xFF),
                 11: struct.pack("<4H", 0xFFFF, 0xFFFF, 8, 0xFF), 12: struct.pack("<2H", 0xFFFF, 0xFFFF), 13: struct.pack("<4I", 1000, 4800, 120, 10500),
                 14: struct.pack("<3H", 0, 1, 0xFFFF), 15: struct.pack("<2H", 0xFFFF, 0)}
        at, slots, body = 128, {}, b""
        for slot, blob in parts.items():
            slots[slot] = at + len(body)
            body += blob + bytes(-len(blob) % 4)
        return event_header(slots, body + extra)

    def slots(self, data):
        return struct.unpack_from("<32I", data)

    def u16s(self, data, at, count):
        return struct.unpack_from(f"<{count}H", data, at)

    def test_the_values_table_and_the_empty_list_trade_places(self):
        before = self.slots(self.tables())
        after = self.slots(convert.event_file(self.tables()))
        self.assertEqual((after[12], after[13]), (before[13], before[12]))

    def test_slot_9_becomes_a_group_with_its_pair_and_the_same_list(self):
        out = convert.event_file(self.tables())
        at = self.slots(out)[9]
        self.assertEqual(self.u16s(out, at, 5), (0xFFFF, 0xFFFF, 0, 0, 0xFF))

    def test_the_lists_File_2s_loader_copies_all_end_where_it_stops(self):
        out = convert.event_file(self.tables())
        slots = self.slots(out)
        for slot in (13, 14, 15):                         # (lists ending 0xFFFF)
            at, n = slots[slot], 0
            while self.u16s(out, at + 2 * n, 1)[0] != 0xFFFF:
                n += 1
                self.assertLess(n, 8, f"slot {slot} runs on")
        for slot in (8, 9, 10, 11):                       # (lists ending 0x00FF)
            at, n = slots[slot], 0
            while self.u16s(out, at + 2 * n, 1)[0] != 0xFF:
                n += 1
                self.assertLess(n, 8, f"slot {slot} runs on")

    def test_an_empty_slot_gets_an_empty_table(self):
        data = bytearray(self.tables())
        struct.pack_into("<I", data, 4 * 12, 0)            # (File 1's scenario 2: nothing in slot 12)
        out = convert.event_file(bytes(data))
        at = self.slots(out)[13]
        self.assertNotEqual(at, 0)
        self.assertEqual(self.u16s(out, at, 1), (0xFFFF,))

    def test_the_scripts_and_the_rest_are_kept(self):
        data = self.tables(extra=b"\x62\x00\x00\x03" * 8)
        out = convert.event_file(data)
        self.assertEqual(out[128:len(data)], data[128:])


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


class RealEventFile(unittest.TestCase):
    def test_every_file1_event_file_has_all_the_tables_file2_reads_ending_where_it_stops(self):
        import bh_archive
        for number in (1, 2, 28, 35, 41):
            raw = bh_archive.Archive("file1").open(f"/NETBIO00.DAT/r{number:03d}.afs/r{number:03d}.evb").read()
            out = convert.event_file(raw)
            slots = struct.unpack_from("<32I", out)
            for slot, end in ((8, 0xFF), (9, 0xFF), (10, 0xFF), (11, 0xFF), (13, 0xFFFF), (14, 0xFFFF), (15, 0xFFFF)):
                at = slots[slot]
                self.assertTrue(0 < at < len(out), f"scenario {number} slot {slot}")
                n = 0
                while struct.unpack_from("<H", out, at + 2 * n)[0] != end:
                    n += 1
                    self.assertLess(n, 0x80, f"scenario {number}: slot {slot}'s list is longer than the game's rows (0x80)")


if __name__ == "__main__":
    unittest.main()
