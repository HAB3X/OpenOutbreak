#!/usr/bin/env python3
r"""A whole scenario of one game laid in another game's scenario slot (File 3 feasibility, docs/research/file3-feasibility.md).

    bh_cross_scenario.py SRC_GAME SRC_SCENARIO DST_GAME DST_SCENARIO OUT.patch [--keep PATTERN]... [--start-room N] [BASE.patch ...]

The scenario's archive (r<NNN>.afs: every room, picture, model, script, enemy and item file) and its list (r<NNN>_h.bin) are the source's, each member
renamed to carry the destination's number (the games open a scenario's files by names built from its number), and replace the destination's in the
destination's NETBIO00.DAT. The game then plays the source scenario when the destination is chosen in the menu. Rooms keep their own numbers.
--keep PATTERN (a regular expression that must match a whole member name, e.g. r040\.sto, case ignored): the destination's own members of those names stay,
the source's of those names are left out (for a file whose format differs between the games).
--start-room N: the characters start in room N (the destination's own event file, kept with --keep, says where they start).
OUT.patch holds the BASE patches (the English one, say) laid inside the files this moves: play with OUT.patch alone."""
import re
import struct
import sys

import bh_archive as archive
import bh_studio
import bh_studio_build as build

SECTOR = 2048
PACK_HOLDER = "/NETBIO00.DAT"           # (File 1 keeps its scenario archives here; File 2 too)


def renamed(name, source, target):
    """`name`, a member of scenario `source`'s archive, as the archive of scenario `target` calls it: the scenario's number (3 digits in most names,
    2 in some) at the places the games build names from it; room numbers inside names (dm0100A.BIN, OBJ02_...) stay"""
    s3, t3, s2, t2 = f"{source:03d}", f"{target:03d}", f"{source:02d}", f"{target:02d}"
    rules = [(rf"^([rwgeRWGE]){s3}", rf"\g<1>{t3}"), (rf"^(sgl_e|item|sii_|dlmsg|door|file|itmsg|map|obj){s3}", rf"\g<1>{t3}"),
             (rf"^(dm){s3}\.", rf"\g<1>{t3}."), (rf"^(DEF|EF|OBJS|defdat|efdata|r){s2}\.", rf"\g<1>{t2}."),
             (rf"^(sp|spm){s2}(?=[0-9]{{4}}\.)", rf"\g<1>{t2}")]
    for pattern, replacement in rules:
        new = re.sub(pattern, replacement, name)
        if new != name:
            return new
    return name


def names_list(names, pictures):
    """The scenario's list (r<NNN>_h.bin): the count of pictures, the count of the other members, then each other member's name upper-cased,
    its '.' an '_', 16 bytes"""
    others = names[pictures:]
    return struct.pack("<II", pictures, len(others)) + b"".join(n.upper().replace(".", "_").encode("latin-1")[:16].ljust(16, b"\0") for n in others)


def afs_bytes(members, records):
    """An AFS of `members` [(name, bytes)], each on its own sectors, the name table last; `records` the 48 byte name records to take dates from"""
    count = len(members)
    at = -(-(8 + 8 * count + 8) // SECTOR) * SECTOR
    entries, body = [], bytearray()
    for _, data in members:
        entries.append((at + len(body), len(data)))
        body += data + bytes(-len(data) % SECTOR)
    names_at = at + len(body)
    table = bytearray(b"AFS\0" + struct.pack("<I", count))
    for offset, size in entries:
        table += struct.pack("<II", offset, size)
    table += struct.pack("<II", names_at, 48 * count)
    block = b"".join(name.encode("latin-1").ljust(32, b"\0") + record[32:44] + struct.pack("<I", len(data))
                     for (name, data), record in zip(members, records))
    return bytes(table + bytes(at - len(table))) + bytes(body) + block + bytes(-len(block) % SECTOR)


def records_of(raw):
    """[(name, bytes, 48 byte name record)] of the members of an archive's bytes"""
    count = struct.unpack_from("<I", raw, 4)[0]
    names_at = struct.unpack_from("<I", raw, 8 + 8 * count)[0]
    out = []
    for i in range(count):
        offset, size = struct.unpack_from("<II", raw, 8 + 8 * i)
        record = raw[names_at + 48 * i:names_at + 48 * i + 48]
        out.append((record[:32].split(b"\0")[0].decode("latin-1"), raw[offset:offset + size], record))
    return out


def _with_records(pack):
    return records_of(pack.read())


def scenario_files(source, number, target, slot, keep=(), start_room=None):
    """({archive name: bytes} for the destination's r<slot>.afs and r<slot>_h.bin). The members whose names match a pattern of `keep` are the
    destination's own, and the source's of those names are left out"""
    holder = dict(archive.Archive(source).open(PACK_HOLDER).members())
    pictures = struct.unpack_from("<I", holder[f"r{number:03d}_h.bin"].read(), 0)[0]
    pairs = [(renamed(name, number, slot), data, record) for name, data, record in _with_records(holder[f"r{number:03d}.afs"])]
    if len({n.lower() for n, _, _ in pairs}) != len(pairs):
        raise ValueError("two members got one name")
    kept = [re.compile(k, re.I) for k in keep]
    is_kept = lambda name: any(k.fullmatch(name) for k in kept)
    own = _with_records(archive.Archive(target).open(f"{PACK_HOLDER}/r{slot:03d}.afs"))
    first = [p for p in pairs[:pictures] if not is_kept(p[0])]
    members = first + [p for p in pairs[pictures:] if not is_kept(p[0])] + [p for p in own if is_kept(p[0])]
    if start_room is not None:      # the destination's own event file, with its characters starting in that room
        moved = bh_studio.moved_start(target, slot, {"start_room": start_room})
        (evb,) = moved.values()
        members = [(n, evb if n.lower() == f"r{slot:03d}.evb" else d, r) for n, d, r in members]
    names = [n for n, _, _ in members]
    return {f"r{slot:03d}.afs": afs_bytes([(n, d) for n, d, _ in members], [r for _, _, r in members]),
            f"r{slot:03d}_h.bin": names_list(names, len(first))}


def main(argv):
    if len(argv) < 6:
        print(__doc__)
        return 1
    source, number, target, slot, out, *rest = argv[1], int(argv[2]), argv[3], int(argv[4]), argv[5], *argv[6:]
    keep = [rest[i + 1] for i in range(len(rest) - 1) if rest[i] == "--keep"]
    rooms = [int(rest[i + 1]) for i in range(len(rest) - 1) if rest[i] == "--start-room"]
    bases = [x for i, x in enumerate(rest) if not x.startswith("--") and (i == 0 or rest[i - 1] not in ("--keep", "--start-room"))]
    files = scenario_files(source, number, target, slot, keep, rooms[0] if rooms else None)
    for line in build.compose(target, {}, out, base_patches=bases, archives=files):
        print(line)
    print(f"{target}'s scenario {slot} is now {source}'s scenario {number}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
