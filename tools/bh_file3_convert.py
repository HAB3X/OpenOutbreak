#!/usr/bin/env python3
"""File 3's converters: one function for each kind of file whose format differs between the games, `File 1 bytes -> File 2 bytes`.

    enemy_file(data)      a scenario's enemy placements (sgl_e<NNN>.emd, e<NNN>.emd)
    event_file(data)      a scenario's event script (r<NNN>.evb): the header's tables put where File 2's loader reads them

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


HEADER_WORDS = 32          # the event file's header: 0x20 offsets (made pointers when the file is loaded)
LIST_END, PAIR_NONE = 0x00FF, 0xFFFF


def event_file(data):
    """File 1's event file for File 2's loader. Both games' files start with a header of 0x20 offsets; the scene tables the loader copies out of it
    are the same in kind, in other slots (File 2's loader, `game_0066b860`, reads them as: slot 8 a list ending 0x00FF; slots 9 to 11 three groups,
    each two halfwords (an enemy type and 0xFFFF for none) then a list ending 0x00FF; slot 12 a table of values (the scenario's timings); slots 13 to
    15 three lists ending 0xFFFF. File 1's has: slot 8 the same list; slot 9 a plain list ending 0x00FF (no pair); slots 10 and 11 groups; slot 12 an
    empty 0xFFFF list, slot 13 the table of values, slots 14 and 15 lists ending 0xFFFF).
    Read as File 2's, File 1's slot 13 (values, no 0xFFFF soon) was copied on past its end into the game's memory (the mode byte among it), which
    ended the scenario at once. So slots 12 and 13 trade places, and slot 9's list gets the pair (none, none) in front of it, as a group has it,
    in a copy of the list added to the end of the file"""
    if len(data) < 4 * HEADER_WORDS:
        raise ValueError("an event file is shorter than its header")
    head = list(struct.unpack_from(f"<{HEADER_WORDS}I", data))
    out = bytearray(data)
    start = head[9]
    end = start
    while end + 2 <= len(out) and struct.unpack_from("<H", out, end)[0] != LIST_END:
        end += 2
    if end + 2 > len(out):
        raise ValueError("slot 9's list has no end")
    group = struct.pack("<HH", PAIR_NONE, PAIR_NONE) + bytes(out[start:end + 2])
    out += bytes(-len(out) % 4)
    head[9] = len(out)
    out += group
    head[12], head[13] = head[13], head[12]
    # a slot File 2 reads that File 1 leaves empty (0) is given an empty table: File 2 would read it from address 0 on
    empty = {8: struct.pack("<H", LIST_END), **{slot: struct.pack("<HHH", PAIR_NONE, PAIR_NONE, LIST_END) for slot in (9, 10, 11)},
             **{slot: struct.pack("<H", PAIR_NONE) for slot in (13, 14, 15)}}
    for slot, blob in empty.items():
        if head[slot] == 0:
            out += bytes(-len(out) % 4)
            head[slot] = len(out)
            out += blob
    struct.pack_into(f"<{HEADER_WORDS}I", out, 0, *head)
    return bytes(out)


# member kinds (a name with its numbers as "#", as bh_file3_data.file_kind writes them) that have a converter
CONVERTERS = {"sgl_e#.emd": enemy_file, "e#.emd": enemy_file, "r#.evb": event_file}
