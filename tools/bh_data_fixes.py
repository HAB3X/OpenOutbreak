#!/usr/bin/env python3
"""The port's fixes to the games' own data: byte ranges laid over your disc with the English patch (tools/bh_build_patch.py), which the
apps and `run.sh GAME --english` always lay. Each fix is made from the disc's own files when the patch is built.

    bh_data_fixes.py GAME      lists what the fixes change on your disc

Fixes:
- File 2, the zoo's first street (r040.afs/r0400300.nbd): object 7, a box under the road whose inner faces darken the street, has no face at its +z
  end (only its bottom, sides and -z end). The game's fixed cameras look into it from above, where the bottom covers that end; an eye at
  head height looking up the street saw the bare road through the open end: a pale strip (docs/research/rdt-format.md). The fix adds
  the +z end as a fifth strip: its corners the box's own +z corners (vertices 6, 7, 14, 11, so it meets the sides exactly), its uvs and
  colours the -z end's (vertices 0 to 3), so it is drawn as that end is.
Not left out in the Original game (the setting changes how the game plays, not its data): the game's own cameras never see that end.
"""
import sys

import bh_archive as archive
import bh_model as model
from bh_room_patch import size_entries

ZOO_STREET = ("r040.afs", "r0400300.nbd")


def _changed_runs(old, new, head=128):
    """[(offset, bytes)]: the first `head` bytes (an .nbd's chunk table) when they changed, and `new` from its first later byte that differs from `old`
    to its end (a file that grew moves everything after the change)"""
    runs = [(0, new[:head])] if old[:head] != new[:head] else []
    first = next((i for i in range(head, min(len(old), len(new))) if old[i] != new[i]), min(len(old), len(new)))
    if first < len(new):
        runs.append((first, new[first:]))
    return runs


def zoo_street_end(arc):
    """(disc offset, bytes) ranges: object 7's +z end added"""
    pack, member = ZOO_STREET
    node = arc.open(f"/NETBIO00.DAT/{pack}/{member}")
    old = node.read()
    m = model.Model(old)
    m.add_strip(7, [6, 7, 14, 11], [0, 1, 2, 3])
    new = m.to_bytes()
    return [(node.offset + off, data) for off, data in _changed_runs(old, new)] + \
           [(off, data) for off, data, _ in size_entries("file2", pack, member, len(new))]


FIXES = {"file2": [zoo_street_end]}


def patches(arc, game):
    """[(disc offset, bytes, 0)] of the game's fixes"""
    return [(off, data, 0) for fix in FIXES.get(game, []) for off, data in fix(arc)]


def main(argv):
    if len(argv) != 2 or argv[1] not in ("file1", "file2"):
        print(__doc__)
        return 1
    found = patches(archive.Archive(argv[1]), argv[1])
    print(f"{len(found)} ranges, {sum(len(d) for _, d, _ in found)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
