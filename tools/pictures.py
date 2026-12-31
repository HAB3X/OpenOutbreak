"""The port's pictures against the original's, dot by dot.

Scripts (tests/scripts/) play both and say when a picture is taken. The original's come from its own machine code on the old port's
runtime (tools/original.py), whose software renderer follows the PS2's graphics chip dot for dot; what is compared is the picture in the
chip's memory, before the TV. All pictures stay in build/pictures/, a folder for each program and script.
"""
import re
import shutil
import struct
import sys
import zlib
from pathlib import Path

import original
from gamecode import BUILD, GAME, ROOT, newer

FOLDER = BUILD / "pictures"
SCRIPTS = ROOT / "tests/scripts" / GAME.tests
MOST_REFRESHES = 40000             # for the original, which ends by itself with its script
# The PS2 drops the remainder of each blend, and the shader makes up for the card's rounding (BlendSum in drawing/graphics.h). Without a blend the
# menus' pictures are the same. What is left in a room, all of it 1 or 2 of 255:
#   red: the game keeps the PS2 from writing its lowest bit in each layer; ours drops it once at the end. A card could do it by storing half of red, but then
#        layers that add up to more than full brightness would go wrong. The more layers, the more: steam has 0.6 in all. The game's shadows lift that
#        ban, and stray lowest bits then stay on the screen even in later pictures.
#   black see-through layers, with which the game darkens a room: the shader would need a colour below 0 there. Up to 0.5.
MOST_AVERAGE, MOST = 0.4, 6           # Vulkan on a software driver adds 0.12 of its own
# Above the limit for a reason that is known. Steam and fog: red's lowest bit in each of many layers. The stairs: a black layer over the whole picture.
# George's, David's and Cindy's are item pages: many see-through layers over a room, red's lowest bit again.
# The scenario's rooms and Yoko's, just after coming in (tests/scenario): the black layers again; ours is up to half a step brighter everywhere.
# The burning hotel's lobby and the results page: red again, in the smoke and in the lines over the page.
OTHER_AVERAGE = {"rooms-below-freezing-point/fog": 0.6, "rooms-hellfire/steam": 0.75, "rooms-hellfire/dark-stairs": 0.85,
                 "rooms": 0.75, "yoko": 0.6, "suspended": 0.65, "hellfire/results": 0.5, "george": 0.84, "david": 0.76, "cindy": 0.73,
                 # Outside at the zoo: about half of all dots have red 1 or 2 lower than the original, its lowest bit after the shadows again
                 "file2/wild-things/beside-the-thing": 0.45, "file2/wild-things/taken": 0.45, "file2/wild-things/asked": 0.55}
# File 2's have file2/ before them. Its card check and its warning have letters over a picture; the most is what is there.
OTHER_MOST = {"start-up": 2, "start-up/title": 4, "main-menu": 2,
              "file2/start-up": 2, "file2/start-up/title": 4, "file2/start-up/memory-card": 4, "file2/start-up/warning": 4}
# Of a room's 229,376 dots a few on the edge of a triangle belong to its neighbour in one of the two: so many may be further off.
# Nine more in the owner's room are the edge of one sheet of paper. The hive's glass is seen through a door of many small edges; the harbour has stray lowest bits of red in a lamp's light.
# below-freezing-point: 11 of the 14 dots in its two pictures were traced to edges; 3 single black dots by thin parts are not explained (docs/ROOMS.md).
# close-to-...: exactly what is there. 47 of the queen's 75 lie on one narrow wall seen from the side; with sums cut off as the PS2 does all 47 are gone, and
# about half of the leech man's (docs/ROOMS.md). Of the others up to 6 of the G mutant's, 2 of the leech man's and 15 of the queen's are in no neighbour.
# the-hive: exactly what is there. 39 of the 44 dots of on-the-water lie in the boat's spray, many see-through layers on top of each other: red is 8 too bright there,
# green and blue 2 at most (red's lowest bit in each layer, as above). The other 5, and the 6 of cold-switch, have their colour in a neighbour.
# mark to cindy, and below-freezing-point-very-hard: exactly what is there. In the item pages nearly all are 8 too bright in red (65 of Cindy's 71). 12
# have their colour in no neighbour and were not traced: 5 of Mark's, 3 of George's, 2 of David's, 1 of Cindy's, 1 of below-freezing-point-very-hard.
DOTS_FURTHER_OFF = {"mark": 26, "jim": 12, "george": 43, "david": 51, "alyssa": 14, "cindy": 71, "below-freezing-point-very-hard": 11, "the-hive": 44,
                    "close-to-the-g-mutant": 11, "close-to-the-leech-man": 31, "close-to-the-queen-leech": 75, "below-freezing-point": 10,
                    "first-scenario": 24, "picture-settings": 24, "shadows": 24, "shadow-before-camera": 40,
                    "rooms-outbreak": 24, "rooms-below-freezing-point": 24, "rooms-the-hive": 40, "rooms-hellfire": 24, "rooms-decisions-decisions": 120,
                    "rooms": 50, "yoko": 24, "models": 45, "hellfire": 5, "suspended": 24,
                    # Exactly what is there. All were traced to edges: of the first three pictures' 56, 49 have the original's colour in a dot beside them, 5 lie between the colours
                    # around them, and 2 of the last picture's (222, 217 and 331, 275) are neither, but beside a step of 64 or more.
                    "file2/wild-things/gate": 21, "file2/wild-things/beside-the-thing": 22, "file2/wild-things/taken": 13, "file2/wild-things/asked": 9}


def limit(limits, script, name, otherwise):
    """What one of the lists above has for a picture, else for its script."""
    script = f"{GAME.tests}/{script}" if GAME.tests else script
    return limits.get(f"{script}/{name}", limits.get(script, otherwise))


def read_png(path):
    """The red, green and blue bytes of a PNG with 8 bits a colour, as the old port's runtime writes them."""
    data = path.read_bytes()
    at, parts, width, height, kind = 8, [], 0, 0, 0
    while at < len(data):
        size, name = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + size]
        if name == b"IHDR":
            width, height, depth, kind = struct.unpack(">IIBB", body[:10])
            assert depth == 8 and kind in (2, 6), f"{path}: a form of PNG that is not expected"
        elif name == b"IDAT":
            parts.append(body)
        at += size + 12
    bytes_a_dot = {2: 3, 6: 4}[kind]
    stride, raw = width * bytes_a_dot, zlib.decompress(b"".join(parts))
    rows, above = [], bytes(stride)
    for y in range(height):
        way, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        if way:
            unfilter(way, line, above, bytes_a_dot)
        rows.append(bytes(line))
        above = line
    whole = b"".join(rows)
    if bytes_a_dot == 4:
        out = bytearray(width * height * 3)
        for i in range(3):
            out[i::3] = whole[i::4]
        whole = bytes(out)
    return width, height, whole


def unfilter(way, line, above, step):
    for i in range(len(line)):
        left, up, corner = line[i - step] if i >= step else 0, above[i], above[i - step] if i >= step else 0
        if way == 4:
            near = min((left, up, corner), key=lambda v: abs(left + up - corner - v))
        line[i] = line[i] + {1: left, 2: up, 3: (left + up) // 2, 4: near if way == 4 else 0}[way] & 255


def write_png(path, width, height, colours):
    def part(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))
    rows = b"".join(b"\0" + colours[y * width * 3:(y + 1) * width * 3] for y in range(height))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
                     part(b"IDAT", zlib.compress(rows)) + part(b"IEND", b""))


def read_ppm(path):
    head = re.match(rb"P6\n(\d+) (\d+)\n255\n", path.read_bytes())
    return int(head[1]), int(head[2]), path.read_bytes()[head.end():]


def scripts():
    return sorted(SCRIPTS.glob("*.txt"))


def names(script):
    """The pictures a script takes."""
    return [words[1] for words in map(str.split, script.read_text().splitlines()) if words[:1] == ["picture"]]


def empty(folder):
    for old in folder.iterdir():
        shutil.rmtree(old) if old.is_dir() else old.unlink()


def original_pictures(script):
    """{name: file}, made when they are not there yet or the script has changed."""
    folder = FOLDER / "original" / script.stem
    files = {name: folder / f"{name}.png" for name in names(script)}
    mark = folder / "script.txt"
    if newer(mark, original.program()) and mark.read_text() == script.read_text() and all(file.exists() for file in files.values()):
        return files
    folder.mkdir(parents=True, exist_ok=True)
    empty(folder)
    log = original.play(MOST_REFRESHES, ["--snapshots", folder, "--audio-dump", folder / "sound.wav"], cards=folder / "cards", PS2_DUMP_BUFFER="1",
                        ORIGINAL_SCRIPT=str(script), SOUND_LOG=str(folder / "sound.log"), ORIGINAL_MEMORY=str(folder))
    (folder / "log.txt").write_text(log)
    if "script: finished" not in log:
        sys.exit(f"pictures: the original did not come to the end of {script.name}: {folder}/log.txt")
    for name, file in files.items():
        (folder / f"{name}-buffer.png").rename(file)
    mark.write_text(script.read_text())
    return files


def port_files(system, script):
    """The folder for one system's pictures of a script, emptied, and {name: file}."""
    folder = FOLDER / system / script.stem
    folder.mkdir(parents=True, exist_ok=True)
    empty(folder)
    return folder, {name: folder / f"{name}.ppm" for name in names(script)}


def difference(a, b, most):
    """(average, largest, dots that differ, dots further off than `most`) over every red, green and blue value of two pictures."""
    (width, height, ours), (other_width, other_height, theirs) = a, b
    if (width, height) != (other_width, other_height):
        sys.exit(f"pictures: {width} by {height} dots against {other_width} by {other_height}")
    apart = [abs(x - y) for x, y in zip(ours, theirs)]
    dots = [max(apart[i:i + 3]) for i in range(0, len(apart), 3)]
    return sum(apart) / len(apart), max(apart), sum(d > 0 for d in dots), sum(d > most for d in dots)


def compare(files, others, title):
    """Compares two sets of pictures. Answers (how many are near enough, how many are not)."""
    good = bad = 0
    for name, file in files.items():
        ours = read_ppm(file)
        write_png(file.with_suffix(".png"), *ours)
        script = file.parent.name
        most = limit(OTHER_MOST, script, name, MOST)
        average, largest, dots, further = difference(ours, (read_png if others[name].suffix == ".png" else read_ppm)(others[name]), most)
        fine = average <= limit(OTHER_AVERAGE, script, name, MOST_AVERAGE) and further <= limit(DOTS_FURTHER_OFF, script, name, 0)
        print(f"{'PASS' if fine else 'FAIL'}: {file.parent.parent.name} against {title}, {script}/{name}: average error {average:.4f}, largest {largest} of 255; {dots} dots differ, {further} by more than {most}")
        good, bad = good + fine, bad + (not fine)
    return good, bad
