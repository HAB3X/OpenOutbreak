"""Reads the files of a disc image, and those inside its AFS archives (one big file with a table of its members at the start)."""
import struct
from collections import namedtuple

SECTOR = 2048
NAME_ROW = 48                      # an archive's list of names: 32 bytes of name, then its date and size

File = namedtuple("File", "name start size")      # start: its first byte in the image


def folder_files(image, sector, size):
    """(name, place, size) of every file in a folder of the disc and the folders below it."""
    image.seek(sector * SECTOR)
    folder = image.read(size)
    for start in range(0, size, SECTOR):
        at = start
        while at + 33 < min(start + SECTOR, len(folder)) and folder[at]:
            place, length = struct.unpack_from("<I4xI", folder, at + 2)
            name = folder[at + 33:at + 33 + folder[at + 32]]
            if folder[at + 25] & 2:
                if name not in (b"\0", b"\1"):          # the folder itself and the one above
                    yield from folder_files(image, place, length)
            else:
                yield name.split(b";")[0].decode("ascii", "replace"), place * SECTOR, length
            at += folder[at]


def members(image, name, start, size):
    """The file itself or, when it is an archive, every file in it. A name is the archive's and the member's: r001.afs/r0010100.nbd."""
    image.seek(start)
    head = image.read(8)
    if head[:4] != b"AFS\0":
        yield File(name, start, size)
        return
    count = struct.unpack("<I", head[4:])[0]
    table = struct.unpack(f"<{2 * count + 2}I", image.read(8 * count + 8))
    places, sizes = table[:2 * count:2], table[1:2 * count:2]
    names_at, names_size = table[2 * count:]
    if not names_at and count:                           # some archives have it just before the first member
        image.seek(start + places[0] - 8)
        names_at, names_size = struct.unpack("<2I", image.read(8))
    names = b""
    if names_size == NAME_ROW * count:
        image.seek(start + names_at)
        names = image.read(names_size)
    for i, (place, length) in enumerate(zip(places, sizes)):
        member = names[NAME_ROW * i:NAME_ROW * i + 32].split(b"\0")[0].decode("ascii", "replace") or str(i)
        yield from members(image, f"{name}/{member}", start + place, length)


def files(image):
    """Every file of an open disc image."""
    image.seek(16 * SECTOR + 156)
    root = struct.unpack("<2xI4xI", image.read(14))
    for name, start, size in folder_files(image, *root):
        yield from members(image, name, start, size)


def read(image, file, most=None):
    image.seek(file.start)
    return image.read(file.size if most is None else min(most, file.size))
