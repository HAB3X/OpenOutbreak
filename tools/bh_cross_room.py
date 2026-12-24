#!/usr/bin/env python3
"""One game's room laid into another game's room slot (File 3 feasibility, docs/research/file3-feasibility.md).

    bh_cross_room.py SRC_GAME SRC_ROOM DST_GAME DST_ROOM OUT.patch [BASE.patch ...]

SRC_ROOM, DST_ROOM   the room's seven digits: scenario (3), room (2), variant (2), e.g. 0010100 (File 1's bar) and 0400300 (File 2's zoo, room 3)

The slot keeps its number, so the game's own tables (the scenario's script, doors, items, enemies) still find it; its files are the other game's:
  the room (.rdt), its walls (w*.bin), its light (.LIG) and fog (.FOG) as they are; its ground (g*.bin) with each game's own height rule (File 1's people
  stand at the triangles' y, File 2's at its negation: tools/bh_room_patch.py ground_y); its model (.nbd) with every picture it shows brought into the
  destination scenario's pack as a new picture, the model's picture list (TID) renumbered to them. OUT.patch holds the BASE patches (the English one, say)
too, laid inside the files this moves: play with OUT.patch alone.
The game's data is read from your discs and written only into the patch."""
import re
import struct
import sys

import bh_archive as archive
import bh_collision
import bh_model
import bh_room_patch as roompatch
import bh_studio
import bh_studio_build as build

PARTS = ("rdt", "nbd", "LIG", "FOG")
COLLISION = ("w", "g")


def ground_converted(data, source, target):
    """The ground file `data` of game `source`, as game `target` reads it: the same triangles at the height `target` makes people stand at"""
    ground = bh_collision.Collision(data)
    ground.triangles = [bh_collision.upward([(x, roompatch.ground_y(target, roompatch.ground_y(source, y)), z) for x, y, z in t.p])
                        for t in ground.triangles]
    return ground.tobytes()


def renumbered_model(data, first):
    """(the model's bytes with its picture list pointing at `first`, `first` + 1, ..., the old picture numbers in that order)"""
    model = bh_model.Model(data)
    old = model.pictures()
    order = list(dict.fromkeys(old))
    new = {picture: first + k for k, picture in enumerate(order)}
    for i in range(1, 1 + model.tid[0]):
        model.tid[i] = new[model.tid[i]]
    return model.to_bytes(), order


def _member(game, scenario, name):
    pack = f"r{scenario:03d}.afs"
    for member, node in roompatch.rdt_pack_members(game, pack):
        if member.lower() == name.lower():
            return node.read()
    raise FileNotFoundError(f"{game} {pack}: no {name}")


def room_files(source, room, target, slot):
    """({(pack, member): bytes} of the slot's files, {pack: [.sld bytes]} of the pictures to bring in)"""
    if not (re.fullmatch(r"\d{7}", room) and re.fullmatch(r"\d{7}", slot)):
        raise ValueError("rooms are seven digits")
    scenario, slot_scenario = int(room[:3]), int(slot[:3])
    pack = f"r{slot_scenario:03d}.afs"
    members = {}
    for ext in PARTS:
        is_fixed = ext in ("LIG", "FOG")
        name_in = ("R" if is_fixed else "r") + room + "." + ext
        name_out = ("R" if is_fixed else "r") + slot + "." + ext
        members[(pack, name_out)] = _member(source, scenario, name_in)
    for kind in COLLISION:
        data = _member(source, scenario, f"{kind}{room}.bin")
        members[(pack, f"{kind}{slot}.bin")] = ground_converted(data, source, target) if kind == "g" and source != target else data
    first = bh_studio.picture_count(archive.Archive(target), slot_scenario)
    nbd, order = renumbered_model(members[(pack, f"r{slot}.nbd")], first)
    members[(pack, f"r{slot}.nbd")] = nbd
    source_disc = archive.Archive(source)
    return members, {pack: [bh_studio._pack_member(source_disc, scenario, picture) for picture in order]}


def main(argv):
    if len(argv) < 6:
        print(__doc__)
        return 1
    source, room, target, slot, out, *bases = argv[1:]
    members, pictures = room_files(source, room, target, slot)
    for line in build.compose(target, {}, out, base_patches=bases, members=members, pictures=pictures):
        print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
