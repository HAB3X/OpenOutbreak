#!/usr/bin/env python3
"""The editor's build: the edits (tools/bh_room_patch.py's EDITS.json) and the patches already laid (the English one) become one disc patch in which
members may be bigger than they were.

    bh_studio_build.py GAME EDITS.json OUT.patch [BASE.patch ...]

Edits that fit are patches in place as before; a room that grew goes through tools/bh_vdisc.py: its archive (and the archive's archive) is rebuilt, moved
to the end of the disc, and every other patch's ranges that fell in a moved file are laid again at the file's new places (a patch that is for a keyboard's or a
pad's prompts keeps its variant). Pass the base patches in the order the game gets them (the English patch first): they come out inside OUT.patch's
moved files, since the game no longer reads the old place.
"""
import json
import struct
import sys

import bh_archive as archive
import bh_patchfile as patchfile
import bh_room_patch as roompatch
import bh_vdisc as vdisc

CONTAINERS = ("/NETBIO00.DAT", "/NETBIO01.DAT", "/NETBIO02.DAT")
NEW_ARCHIVE_HOLDER = "/NETBIO00.DAT"       # (where a scenario archive of another game is added)


def container_of_pack(arc, pack):
    for path in CONTAINERS:
        try:
            node = arc.open(path)
        except FileNotFoundError:
            continue
        if any(name.lower() == pack.lower() for name, _ in node.members()):
            return path
    raise FileNotFoundError(pack)


def compose(game, edits, out_path, base_patches=(), members=None, pictures=None, archives=None, new_archives=None):
    """Builds OUT_PATH; returns the report lines. `members` {(pack, name): bytes} are laid as they are besides the edits (a member of any size;
    {variant: bytes}, all one size, for a member with a version for each kind of pad: the first is laid, the rest over it at its new place);
    `pictures` {pack: [.sld bytes]} are new pictures for a scenario's pack, laid after its own (the pack's first members are its pictures, numbered in
    order, and its _h.bin's first word counts them; the rest are found by their names, listed in the _h.bin after the counts, so they can move on);
    `archives` {name: bytes} take the place of whole members of the NETBIO containers (a scenario's r<NNN>.afs and its _h.bin), after the patches are laid;
    `new_archives` {name: bytes} are members the container doesn't have yet (another game's scenarios), added to NETBIO00.DAT after those"""
    replacements = dict(members or {})
    pictures = {pack: list(new) for pack, new in (pictures or {}).items() if new}
    patches, report = roompatch.build(game, edits, replacements)
    disc = vdisc.VDisc(game)
    ropes = {}
    archives = dict(archives or {})
    new_archives = dict(new_archives or {})
    for pack in [p for p, _ in replacements] + list(pictures) + list(archives):
        path = container_of_pack(disc.arc, pack)
        if path not in ropes:
            ropes[path] = disc.open(path)
    if new_archives and NEW_ARCHIVE_HOLDER not in ropes:
        ropes[NEW_ARCHIVE_HOLDER] = disc.open(NEW_ARCHIVE_HOLDER)
    ranges = {path: (disc.arc.open(path).offset, disc.arc.open(path).size) for path in ropes}
    # every patch laid so far: the base patches first, then the edits'
    stream = []
    for base in base_patches:
        stream += patchfile.read_patch(base)
    stream += list(patches)
    in_place, plain = [], {path: [] for path in ropes}
    for offset, data, variant in stream:
        for path, (start, size) in ranges.items():
            if start <= offset < start + size:
                if variant == 0:
                    plain[path].append((offset, data))
                else:
                    disc.extra.append(("variant", path, offset, data, variant))
                break
        else:
            in_place.append((offset, data, variant))
    for path, items in plain.items():
        # later patches lie over earlier ones: apply in the order given, a range at a time, but in one pass when none overlap
        items.sort(key=lambda x: x[0])
        clean = all(a[0] + len(a[1]) <= b[0] for a, b in zip(items, items[1:]))
        if clean:
            ropes[path].patch_many(items)
        else:
            for offset, data, _ in [x for x in stream if x[2] == 0 and ranges[path][0] <= x[0] < ranges[path][0] + ranges[path][1]]:
                ropes[path].patch_original(offset, data)
    for name, data in archives.items():
        rope = ropes[container_of_pack(disc.arc, name)]
        rope.set_member(name, data)
        report.append(f"{name}: replaced ({len(data) // 1024} KB)")
    for name, data in new_archives.items():
        ropes[NEW_ARCHIVE_HOLDER].add_member(name, data)
        report.append(f"{name}: added ({len(data) // 1024} KB)")
    by_pack, by_variant = {}, {}
    for (pack, member), data in replacements.items():
        if isinstance(data, dict):
            versions = list(data.values())
            if len({len(v) for v in versions}) != 1:
                raise ValueError(f"{pack}/{member}: its versions aren't one size")
            by_variant[(pack, member)] = data
            data = versions[0]
        path = container_of_pack(disc.arc, pack)
        rope = ropes[path]
        inner = rope.member(pack)
        if member.lower() in [n.lower() for n in inner.afs()[4]]:
            inner.set_member(member, data)
        else:
            inner.add_member(member, data)
        rope.set_member(pack, inner)
        by_pack.setdefault((pack, path), []).append(member)
    for pack, new in pictures.items():
        path = container_of_pack(disc.arc, pack)
        rope = ropes[path]
        head_name = pack[:-4] + "_h.bin"
        head_rope = rope.member(head_name)
        head = bytearray(head_rope.read(0, head_rope.size))
        count = struct.unpack_from("<I", head, 0)[0]
        inner = rope.member(pack)
        for k, data in enumerate(new):
            inner.insert_member(count + k, f"{pack[:-4]}_n{k:03d}.sld", data)
        struct.pack_into("<I", head, 0, count + len(new))
        rope.set_member(pack, inner)
        rope.set_member(head_name, bytes(head))
        report.append(f"{pack}: {len(new)} pictures brought in (numbers {count} to {count + len(new) - 1})")
    for (pack, path), members in by_pack.items():
        shown = ", ".join(members[:3]) + (f" and {len(members) - 3} more" if len(members) > 3 else "")
        report.append(f"{pack}: {len(members)} files rebuilt ({shown})")
    placed = {path: disc.move(path, rope) for path, rope in ropes.items()}
    # each version of a member that has one for each kind of pad, over the first at the member's new place
    for (pack, member), versions in by_variant.items():
        path = container_of_pack(disc.arc, pack)
        _, entries, _, _, _ = ropes[path].afs()
        pack_at = entries[ropes[path].index_of(pack)][0]
        inner = ropes[path].member(pack)
        _, inner_entries, _, _, _ = inner.afs()
        at = disc.moved[path][0] + pack_at + inner_entries[inner.index_of(member)][0]
        for variant, data in versions.items():
            disc.extra.append(("variant", None, at, data, variant))
    # the variant ranges at their file's new places
    extra = []
    for item in disc.extra:
        _, path, offset, data, variant = item
        if path is None:            # (already at its new place)
            extra.append((offset, ("data", data), variant))
            continue
        base = disc.moved[path][0]
        for position, original, length in ropes[path].original_positions(offset, len(data)):
            extra.append((base + position, ("data", data[original - offset:original - offset + length]), variant))
    disc.extra = extra
    entries_before = len(disc.literals)
    for offset, data, variant in in_place:
        disc.extra.append((offset, ("data", data), variant))
    disc.write(out_path)
    report.append(f"{len(ropes)} file(s) moved to the end of the disc: " + ", ".join(f"{p} at sector {s}" for p, s in placed.items()))
    return report


def main(argv):
    if len(argv) < 4:
        print(__doc__)
        return 1
    game, edits_path, out = argv[1], argv[2], argv[3]
    with open(edits_path) as f:
        edits = json.load(f)
    print("\n".join(compose(game, edits, out, argv[4:])))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
