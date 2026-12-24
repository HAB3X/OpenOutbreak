#!/usr/bin/env python3
"""File 3's data: File 1's scenarios laid into File 2's disc, built on the player's own computer from both discs (nothing of it is shipped).

    bh_file3_data.py OUT.patch [--english]

OUT.patch is a runtime patch for File 2's disc (--patch): File 2's own English patch, then each File 1 scenario (the ones config/file3.toml lists for File 1) added to
NETBIO00.DAT under its own number (no number is shared between the games). What changes in a File 1 scenario's archive:
  - File 1's English patch is laid over its text members first (--english);
  - `pit_s<NNN>.dat` is added: File 2 reads a scenario's item, document, door, map and load texts from one pack of five files in this
    order (docs/research/file3-feasibility.md; the files are File 1's own, read by the same parsers);
  - the other members are File 1's as they are.
The runtime patch holds disc bytes: keep it in the build folder, never in the repository."""
import re
import struct
import sys
from pathlib import Path

import bh_archive as archive
import bh_cross_scenario as cross
import bh_file3_convert as convert
import bh_file3_registry as reg
import bh_patchfile as patchfile
import bh_studio_build as build

ROOT = Path(__file__).resolve().parent.parent
PIT_MAGIC = 0x4F4D4F4D                  # "MOMO"
PIT_ALIGN = 64
# File 2's pit_s<NNN>.dat: five entries, in this order (the members of File 1's archive they come from)
PIT_MEMBERS = ("itmsg{n:03d}.dat", "file{n:03d}.dat", "door{n:03d}.dat", "map{n:03d}.dat", "dlmsg{n:03d}.dat")


def pit_pack(entries):
    """A MOMO pack of `entries` [bytes]: the magic, the count, {offset, size} for each, the entries from 0x40 on 64-byte boundaries"""
    out = bytearray(bytes(max(PIT_ALIGN, -(-(8 + 8 * len(entries)) // PIT_ALIGN) * PIT_ALIGN)))
    struct.pack_into("<II", out, 0, PIT_MAGIC, len(entries))
    for i, data in enumerate(entries):
        struct.pack_into("<II", out, 8 + 8 * i, len(out), len(data))
        out += data + bytes(-len(data) % PIT_ALIGN)
    return bytes(out)


def file_kind(name):
    """The converter table's key for a member name: the name with its scenario and room numbers taken out (sgl_e001.emd: "sgl_e#.emd")"""
    return re.sub(r"\d+", "#", name.lower())


def overlay(data, offset, ranges):
    """`data` (the disc bytes from `offset` on) with the patch ranges [(disc offset, bytes, variant)] laid over it, those of variant 0 only"""
    out = bytearray(data)
    for at, bytes_, variant in ranges:
        if variant == 0 and at < offset + len(out) and at + len(bytes_) > offset:
            lo, hi = max(at, offset), min(at + len(bytes_), offset + len(out))
            out[lo - offset:hi - offset] = bytes_[lo - at:hi - at]
    return bytes(out)


def scenario_members(number, ranges):
    """[(name, bytes, 48 byte name record)] of File 1's scenario `number` as File 3 holds it, and how many of them are pictures"""
    holder = dict(archive.Archive("file1").open(cross.PACK_HOLDER).members())
    pictures = struct.unpack_from("<I", holder[f"r{number:03d}_h.bin"].read(), 0)[0]
    pack = holder[f"r{number:03d}.afs"]
    raw = overlay(pack.read(), pack.offset, ranges)
    members = cross.records_of(raw)
    by_name = {n.lower(): d for n, d, _ in members}
    pit = pit_pack([by_name[m.format(n=number)] for m in PIT_MEMBERS])
    members = [(n, convert.CONVERTERS[kind](d) if (kind := file_kind(n)) in convert.CONVERTERS else d, r) for n, d, r in members]
    members.append((f"pit_s{number:03d}.dat", pit, members[-1][2]))
    return members, pictures


def scenario_files(number, ranges):
    members, pictures = scenario_members(number, ranges)
    names = [n for n, _, _ in members]
    return {f"r{number:03d}.afs": cross.afs_bytes([(n, d) for n, d, _ in members], [r for _, _, r in members]),
            f"r{number:03d}_h.bin": cross.names_list(names, pictures)}


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 1
    out, rest = argv[1], argv[2:]
    registry = reg.load()
    only = [int(rest[i + 1]) for i in range(len(rest) - 1) if rest[i] == "--scenario"]
    ranges = patchfile.read_patch(str(ROOT / "build" / "english-file1.patch")) if "--english" in rest else []
    members = dict(archive.Archive("file2").open(cross.PACK_HOLDER).members())
    if len(members) != reg.BASE_ARCHIVES:
        raise ValueError(f"File 2's NETBIO00.DAT has {len(members)} members, the registry expects {reg.BASE_ARCHIVES}")
    new = {}
    for number in reg.added(registry, "file1"):          # (in the registry's order: the engine finds each archive by its position)
        if only and number not in only:
            raise ValueError("--scenario leaves a gap in the registry's order: give every scenario or none")
        new.update(scenario_files(number, ranges))
    english2 = ROOT / "build" / "english-file2.patch"
    for line in build.compose("file2", {}, out, base_patches=[str(english2)] if english2.exists() else [], new_archives=new):
        print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
