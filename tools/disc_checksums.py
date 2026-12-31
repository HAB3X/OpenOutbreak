#!/usr/bin/env python3
"""Writes launcher/discs/SERIAL.tsv: path, size and SHA-1 of every file on a disc. The launcher compares a player's image with it.

    python3 -I tools/disc_checksums.py IMAGE SERIAL
"""
import hashlib
import struct
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from disc_image import SECTOR  # noqa: E402
from gamecode import ROOT  # noqa: E402

PIECE = 1 << 22


def paths(image, sector, size, above=""):
    """(path, place, size) of every file below a folder. disc_image.folder_files gives names without their folders, which can repeat."""
    image.seek(sector * SECTOR)
    folder = image.read(size)
    for start in range(0, size, SECTOR):
        at = start
        while at + 33 < min(start + SECTOR, size) and folder[at]:
            place, length = struct.unpack_from("<I4xI", folder, at + 2)
            name = folder[at + 33:at + 33 + folder[at + 32]]
            if name not in (b"\0", b"\1"):
                path = above + name.split(b";")[0].decode("ascii")
                if folder[at + 25] & 2:
                    yield from paths(image, place, length, path + "/")
                else:
                    yield path, place * SECTOR, length
            at += folder[at]


def main():
    image_path, serial = sys.argv[1:]
    rows = []
    with open(image_path, "rb") as image:
        image.seek(16 * SECTOR + 156)
        for path, start, size in sorted(paths(image, *struct.unpack("<2xI4xI", image.read(14)))):
            image.seek(start)
            digest = hashlib.sha1()
            for at in range(0, size, PIECE):
                digest.update(image.read(min(PIECE, size - at)))
            rows.append(f"{path}\t{size}\t{digest.hexdigest()}\n")
    target = ROOT / f"launcher/discs/{serial}.tsv"
    target.write_text("# Made by tools/disc_checksums.py: file, size, SHA-1\n" + "".join(rows))
    print(f"{target}: {len(rows)} files")


if __name__ == "__main__":
    main()
