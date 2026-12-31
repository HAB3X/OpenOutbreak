"""Made-up mods for a blind tester: patterns of our own under the names of textures of the bar, where the game begins, characters of the player's own disc under
other names, and files that are wrong. launcher.py puts them beside the app."""
import shutil
import struct

import disc_image
import pictures
from gamecode import DISC, run

# Textures of the bar by the names that drawing/texture_name.c gives them: its counter, then its floor and lights
COUNTER = "f6b1b0ad232cb4d1-bbcdd87649f5c81b-00005dd4"
FLOOR = ["4d89c07c085e1297-ac0f53c7768bd7fb-00006213", "687d8b9f0c3008c7-823e61ad825decb8-00006214", "d62b9361d7921188-615e67e8be746bdf-00005993",
         "6e5aa5f760a50614-65e0bcad7bb94606-00005994"]
OF_NO_DISC = ["1111111111111111-2222222222222222-00005dd4", "3333333333333333-4444444444444444-00006213"]
SIDE = 256


def tiles(path, light, dark):
    """A pattern of large tiles that nobody can take for the disc's own."""
    dots = b"".join(bytes(light if (x // 64 + y // 64) % 2 else dark) for y in range(SIDE) for x in range(SIDE))
    path.parent.mkdir(parents=True, exist_ok=True)
    pictures.write_png(path, SIDE, SIDE, dots)


def pack(folder, light, dark, names):
    for name in names:
        tiles(folder / "replacements" / f"{name}.png", light, dark)


def archive(made, folder):
    run(["/usr/bin/tar", "-a", "-c", "-f", made, "-C", folder.parent, folder.name])


def make(to):
    work = to / "work"
    red, blue, green = ((230, 40, 30), (120, 10, 10)), ((60, 110, 240), (15, 30, 110)), ((60, 200, 70), (10, 80, 20))
    pack(work / "Red Tiles", *red, [COUNTER, *FLOOR])
    pack(work / "Blue Tiles", *blue, [COUNTER, *OF_NO_DISC])
    pack(work / "Green Floor", *green, FLOOR)
    (work / "Red Tiles/readme.txt").write_text("Red tiles for the bar.\n")
    (work / "Red Tiles/setup.exe").write_bytes(b"MZ" + bytes(500))
    with open(DISC / "disc.iso", "rb") as image:
        names = {"N28.NBD": "Guest.nbd", "P05_00.NBD": "Stranger.nbd"}
        found = {names[name]: disc_image.read(image, file) for file in disc_image.files(image) if (name := file.name.rsplit("/", 1)[-1].upper()) in names}
    for name, character in found.items():
        (to / name).write_bytes(character)
    bent = bytearray(found["Guest.nbd"])
    model = struct.unpack_from("<I", bent, 20)[0]
    struct.pack_into("<I", bent, model + 32, 0x7FFFFFFF)                       # the size of a part, past the file's end
    (to / "Visitor.nbd").write_bytes(bent)
    (work / "Evening Guest").mkdir()
    shutil.copy2(to / "Stranger.nbd", work / "Evening Guest/RENAME ME.NBD")
    tiles(work / "Holiday/beach.png", (240, 220, 160), (90, 160, 230))
    (work / "Holiday/list.txt").write_text("towel\nhat\n")
    archive(to / "Red Tiles.zip", work / "Red Tiles")
    archive(to / "Blue Tiles.7z", work / "Blue Tiles")
    archive(to / "Evening Guest.zip", work / "Evening Guest")
    archive(to / "Holiday.zip", work / "Holiday")
    whole = (to / "Red Tiles.zip").read_bytes()
    (to / "Yellow Tiles.zip").write_bytes(whole[:len(whole) // 3])
    (to / "Grey Tiles.zip.crdownload").write_bytes(whole[:len(whole) // 2])
    (to / "White Tiles.zip.download").mkdir()                                   # as Safari keeps one
    (to / "White Tiles.zip.download/White Tiles.zip").write_bytes(whole[:len(whole) // 2])
    shutil.move(work / "Green Floor", to / "Green Floor")
    shutil.rmtree(work)
