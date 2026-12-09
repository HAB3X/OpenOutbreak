#!/usr/bin/env python3
"""File 3's converters: one function for each kind of file whose format differs between the games, `File 1 bytes -> File 2 bytes`.

    enemy_file(data)      a scenario's enemy placements (sgl_e<NNN>.emd, e<NNN>.emd)

docs/file3-architecture.md has the table of file kinds and which have a converter. A converter is a plain function of bytes (no disc), so each is tested
on its own (tests/test_file3_convert.py)."""
import struct

RECORD = 96                 # an enemy's record: 24 words
MODE_BYTE = 30              # the record's byte holding the modes it is placed in
ROOM_BYTE, VARIANT_BYTE = 28, 29
END_MARK = 4


def _groups(data):
    """[(offset, size)] of the head's pairs that hold enemy records, in order (the head's last entry is the 4 byte end mark)"""
    head = struct.unpack_from("<I", data, 0)[0]
    return [g for g in (struct.unpack_from("<II", data, 8 * i) for i in range(head // 8)) if g[1] >= RECORD and g[1] % RECORD == 0]


def enemy_file(data):
    """File 1 keeps a copy of a room's enemies for each of four difficulties (the record's mode byte is the copy's number, 0 to 3) in one group each;
    File 2 keeps one copy whose mode byte is a mask, a bit for each difficulty it is placed in (0x0F: all). The copies of one room and variant are
    merged: a record the same in several copies is kept once with their bits. The head is rewritten, one group a room and variant, in the order each first
    appears; a record's number in its group is kept, and made new where two different records of the merge would share one"""
    order, merged = [], {}
    for offset, size in _groups(data):
        for k in range(size // RECORD):
            record = bytearray(data[offset + RECORD * k:offset + RECORD * (k + 1)])
            key = (record[ROOM_BYTE], record[VARIANT_BYTE])
            mode = record[MODE_BYTE]
            if mode > 3:
                raise ValueError(f"an enemy placed for difficulty {mode}: File 1 has four")
            record[MODE_BYTE] = 0
            if key not in merged:
                order.append(key)
                merged[key] = {}
            same = bytes(record)
            if same in merged[key]:
                merged[key][same][1] |= 1 << mode
            else:
                merged[key][same] = [record, 1 << mode]
    head = 8 * (len(order) + 1)                        # the pairs (a group each, then the end mark's)
    body, pairs = bytearray(), []
    for key in order:
        records = list(merged[key].values())
        taken = set()
        for record, _ in records:
            number = record[1]
            if number in taken:
                number = next(n for n in range(256) if n not in taken)
            record[1] = number
            taken.add(number)
        pairs.append((head + len(body), RECORD * len(records)))
        for record, modes in records:
            record[MODE_BYTE] = modes
            body += record
    pairs.append((head + len(body), END_MARK))
    return b"".join(struct.pack("<II", offset, size) for offset, size in pairs) + bytes(body) + b"\xff\xff\xff\xff"


# member kinds (a name with its numbers as "#", as bh_file3_data.file_kind writes them) that have a converter
CONVERTERS = {"sgl_e#.emd": enemy_file, "e#.emd": enemy_file}
