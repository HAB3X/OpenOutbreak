"""Reads Capcom's 3D models from the player's disc, by the rules of the game's own C (chunk.c, gamedata.c, nbd_loading.c).

A bundle (.NBD) starts with a list of its sections; the models are those marked AMO. A model is a tree of chunks, each with a type, a count
and its size in bytes. Its parts (one drawable mesh each) carry their own drawing settings.
"""
import struct
from collections import namedtuple

import disc_image

SECTION = struct.Struct("<4s3I")   # mark, place, size, count
SECTIONS = 8                       # the largest list, a room's or a character's
MODEL = b"AMO\0"
HEADER = 12                        # bytes of a chunk before its data
ANY = None
MESH, STRIPS, PART_LIST = 4, 5, 2
STRIP_MATERIALS, VERTICES, TEXTURE_PLACES, WEIGHTS, SETTINGS = 0x60000, 0x70000, 0xA0000, 0xC0000, 0xF0000
SETTINGS_VERSION = 0x10000

Chunk = namedtuple("Chunk", "type count start end")       # start and end: of its data
Model = namedtuple("Model", "file section data start")      # section: its place in the bundle's list; start: its first byte on the disc
Part = namedtuple("Part", "settings bends textured several_materials points")


def chunk_at(data, at):
    kind, count, size = struct.unpack_from("<3I", data, at)
    if size < HEADER or at + size > len(data):
        raise ValueError(f"a chunk of {size} bytes at {at:X} does not fit its file of {len(data)}")
    return Chunk(kind, count, at + HEADER, at + size)


def children(data, parent, kind=ANY):
    at = parent.start
    for _ in range(parent.count):
        child = chunk_at(data, at)
        if kind in (ANY, child.type):
            yield child
        at = child.end


def child(data, parent, kind):
    return next(children(data, parent, kind), None)


def strip_materials(data, mesh):
    """The material number of every strip; the game keeps them apart from the strips."""
    strips = sum(group.count for group in children(data, child(data, mesh, STRIPS)))
    return struct.unpack_from(f"<{strips}I", data, child(data, mesh, STRIP_MATERIALS).start)


def parts(data):
    """Every mesh the game would build (plAMOCreateClayFromImage): a part of another type has nothing to draw."""
    for mesh in children(data, child(data, chunk_at(data, 0), PART_LIST)):
        if mesh.type != MESH:
            continue
        settings = child(data, mesh, SETTINGS)
        values = struct.unpack_from("<18I", data, settings.start) if settings else None
        if values and values[0] & 0xFFFF0000 != SETTINGS_VERSION:
            values = None
        yield Part(values, child(data, mesh, WEIGHTS) is not None, child(data, mesh, TEXTURE_PLACES) is not None,
                   len(set(strip_materials(data, mesh))) > 1, child(data, mesh, VERTICES).count)


def models(image):
    """Every model on an open disc image."""
    for file in disc_image.files(image):
        name = file.name.lower()
        if name.endswith(".amo"):
            yield Model(file, 0, disc_image.read(image, file), file.start)
        elif name.endswith(".nbd"):
            data = disc_image.read(image, file)
            # A list shorter than SECTIONS runs into the first section's data, whose place is the list's end.
            count = min(SECTIONS, SECTION.unpack_from(data)[1] // SECTION.size)
            for number in range(count):
                mark, start, size, _ = SECTION.unpack_from(data, number * SECTION.size)
                if mark == MODEL:
                    yield Model(file, number, data[start:start + size], file.start + start)
