#!/usr/bin/env python3
"""The movies on the player's disc, and the tests of our decoder with them.

    python3 -I tools/movies.py list          every movie of File 1, with its size and place
    python3 -I tools/movies.py all           decodes every movie to its end; about 2 minutes
    python3 -I tools/movies.py all IMAGE     the same for another disc image, such as File 2's

tools/port.py test runs the shorter tests. What they make goes to build/movies.
"""
import random
import re
import struct
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import disc_image  # noqa: E402
import original  # noqa: E402
from gamecode import BUILD, DISC, ROOT  # noqa: E402

FOLDER = BUILD / "movies"
IMAGE = DISC / "disc.iso"
PACK = b"\0\0\1\xba"               # a movie file starts with it
# The title screen's three movies, the smallest of the menus' and an online one
SHORT = ("PS2title1_jpn.sfd", "PS2title2_jpn.sfd", "PS2demo01.sfd", "PS2option.sfd", "hassei.sfd")
DAMAGED, DAMAGED_FROM, SEED = 150, "hassei.sfd", 1
LEAST_SPEED = 4 * 30               # pictures a second: four times what the game shows
# Screen refreshes at which the original, run as in original.py, shows a picture of the first movie or the second (the demonstration)
ORIGINAL = ((2300, SHORT[0]), (3200, SHORT[0]), (4540, SHORT[2]))
RECORD = 0x3209E4                  # where the game keeps what it knows of the picture shown (gMovieWork.frm)
# How far a colour value may be from the original's, and the share that may differ. The two round differently: docs/MOVIES.md
MOST_APART, MOST_DIFFERENT = 4, 0.02


def find(path=IMAGE):
    """(name, place, size) of every movie, without the names of the archives around it."""
    with open(path, "rb") as image:
        return [movie._replace(name=movie.name.split("/")[-1]) for movie in disc_image.files(image) if disc_image.read(image, movie, len(PACK)) == PACK]


def write_list(name, movies):
    """A list as tests/movies_test.c reads it: file, place in it, size."""
    FOLDER.mkdir(parents=True, exist_ok=True)
    path = FOLDER / f"{name}.txt"
    path.write_text("".join(f"{file}\t{start}\t{size}\n" for file, start, size in movies))
    return path


def on_disc(names, image=IMAGE):
    found = {name: (image.resolve(), start, size) for name, start, size in find(image)}
    return [found[name] for name in names]


def decode(program, *arguments):
    """Runs tests/movies_test.c: (whether all was well, what it says, pictures a second)."""
    result = subprocess.run([str(a) for a in [*program, *arguments]], capture_output=True, text=True, errors="replace")
    speed = re.search(r"(\d+) a second", result.stderr)
    print(result.stdout, end="")
    return result.returncode == 0, result.stderr.strip()[-3000:], int(speed[1]) if speed else 0


def damaged_copies():
    """Copies with bits turned, pieces lost, moved or filled with noise, and the end cut off. The same ones every time."""
    chance = random.Random(SEED)
    (image, start, size), = on_disc([DAMAGED_FROM])
    with open(image, "rb") as disc:
        disc.seek(start)
        whole = disc.read(size)
    folder, copies = FOLDER / "damaged", []
    folder.mkdir(parents=True, exist_ok=True)
    for i in range(DAMAGED):
        data = bytearray(whole)
        for _ in range(chance.choice((1, 10, 100, 1000))):
            at, length = chance.randrange(size), chance.randrange(1, 64)
            how = chance.randrange(4) if i % 3 else 0
            if how == 0:
                data[at % len(data)] ^= 1 << chance.randrange(8)
            elif how == 1:
                del data[at:at + length]
            elif how == 2:
                data[at:at + length] = data[at // 2:at // 2 + length]
            else:
                data[at:at + length] = chance.randbytes(length)
        if i % 5 == 0:
            del data[chance.randrange(len(data)):]
        path = folder / f"{i}.sfd"
        path.write_bytes(data)
        copies.append((path, 0, len(data)))
    return write_list("damaged", copies)


# ---- Black rows ------------------------------------------------------------------------------------------------------------------

TABLE = ROOT / "tests/films.tsv"
BLACK = 20                         # of 255; black itself is 16
GROWING = (320, 368)               # lines of the films that drawing/films.c enlarges in a wide picture
MEASURED = ("PS2continue.sfd", "PS2youdead.sfd", "25_0_1.sfd")     # again in every test: small ones, the last with black rows
CARDS = 15                         # the makers' own cards, which are no films: docs/PICTURE.md


def measured(program, films):
    """The rows of tests/films.tsv for these films, from all of their pictures."""
    light = FOLDER / "light.txt"
    good, text, speed = decode(program, "--light", light, write_list("measured", [(IMAGE.resolve(), start, size) for _, start, size in films]))
    lines = [[int(dot) for dot in line.split()] for line in light.read_text().splitlines()]
    rows = []
    for (name, _, size), down, across in zip(films, lines[::2], lines[1::2]):
        lit = [row for row, dot in enumerate(down) if dot > BLACK]
        rows.append((name, size, len(across), len(down), lit[0], lit[-1] + 1))
    return rows, good, text, speed


def table():
    return [(name, *map(int, numbers)) for name, *numbers in (line.split("\t") for line in TABLE.read_text().splitlines() if line[0] != "#")]


def faults_of_table():
    """What is wrong with the table by itself: another list of films than the disc's, or a film that grows and has black rows of its own."""
    films, rows = find(), table()
    faults = [] if [(name, size) for name, _, size in films] == [row[:2] for row in rows] else ["its films are not the disc's"]
    dark = [row[0] for row in rows if row[3] in GROWING and row[4:] != (0, row[3])]
    return faults + ([] if len(dark) == CARDS else [f"{len(dark)} films that grow have black rows, not {CARDS}: {', '.join(dark)}"])


# ---- Against the original's own decoder ------------------------------------------------------------------------------------------

def shown_by_original(memory):
    """Number, width, height and address of the picture the game shows."""
    words = struct.unpack_from("<9I", memory, RECORD)
    return words[8], words[2], words[3], words[0]


def as_console(picture, width, height):
    """Our picture as the console's movie chip gives it: red, green, blue and 128 for each dot, in squares of 16 by 16 dots, column by
    column. Its whole-number sums are the EE User's Manual's."""
    dots, colour = width * height, width * height // 4
    y, cb, cr = picture[:dots], picture[dots:dots + colour], picture[dots + colour:]
    red = [(0xCC * (c - 128)) >> 6 for c in range(256)]
    green_r, green_b = [(-0x68 * (c - 128)) >> 6 for c in range(256)], [(-0x32 * (c - 128)) >> 6 for c in range(256)]
    blue = [(0x102 * (c - 128)) >> 6 for c in range(256)]
    light = [(0x95 * max(c - 16, 0)) >> 6 for c in range(256)]
    cut = [min(max((v + 1) >> 1, 0), 255) for v in range(-1024, 1024)]
    out = bytearray()
    for column in range(0, width, 16):
        for down in range(height):
            line, colour_line = down * width, down // 2 * (width // 2)
            for across in range(column, column + 16):
                l, b, r = light[y[line + across]], cb[colour_line + across // 2], cr[colour_line + across // 2]
                out += bytes((cut[l + red[r] + 1024], cut[l + green_r[r] + green_b[b] + 1024], cut[l + blue[b] + 1024], 128))
    return out


def against_original(program):
    """Compares pictures with those in the original's memory. Answers a line for each: (whether it is close enough, text)."""
    for refresh, name in ORIGINAL:
        dump, ours = FOLDER / f"original-{refresh}.bin", FOLDER / "picture.yuv"
        if not original.newer(dump, original.program(), __file__):
            original.play(refresh, PS2_REPLAY_DUMP=f"{refresh}:{dump}")
        memory = dump.read_bytes()
        number, width, height, address = shown_by_original(memory)
        decode(program, "--pictures", number, 1, ours, write_list("one", on_disc([name])))
        expected, found = memory[address:address + width * height * 4], as_console(ours.read_bytes(), width, height)
        apart = [abs(a - b) for a, b in zip(expected, found) if a != b]
        good = len(expected) == len(found) and max(apart, default=0) <= MOST_APART and len(apart) <= MOST_DIFFERENT * len(found)
        yield good, (f"picture {number} of {name} against the original's: {len(apart)} of {len(found)} values differ, "
                     f"by {max(apart, default=0)} of 255 at most")


def main():
    what, image = sys.argv[1:2], Path(sys.argv[2]) if len(sys.argv) > 2 else IMAGE
    if what == ["list"]:
        for name, start, size in find():
            print(f"{name}\t{size}\t{start}")
    elif what == ["all"]:
        import port
        program = port.movie_program("mac-arm64")
        if image == IMAGE:
            rows, good, text, _ = measured(program, find())
            wrong = [row for row, known in zip(rows, table()) if row != known]
            print(text, "\ntests/films.tsv: " + (f"not as measured: {wrong}" if wrong else "as measured"))
            sys.exit(not good or bool(wrong))
        good, text, _ = decode(program, write_list("all", [(image.resolve(), start, size) for _, start, size in find(image)]))
        print(text)
        sys.exit(not good)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
