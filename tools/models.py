#!/usr/bin/env python3
"""Shows every character, every other person and every enemy of the disc: one after another on the same spot of the same room, on sheets.

    python3 -I tools/models.py [WORD ...]              all, or those whose names begin with a word: character, person, enemy-01
    python3 -I tools/models.py --beside-original [WORD ...]     the same steps in the original too; both beside each other, and how many dots differ

The game itself puts them there. Before our character goes into the room, its number, its costume or the other person whose model it wears is changed, or
the kind and form of the enemy that waits in the room. The sheets go to build/models/, named after the kinds.
"""
import re
import struct
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import contact_sheet  # noqa: E402
import disc_image  # noqa: E402
import pictures  # noqa: E402
import port  # noqa: E402
import rooms  # noqa: E402

FOLDER = port.BUILD / "models"
SCENARIO, ROOM, CAMERA = 1, 8, 1                # the owner's room in Outbreak: one enemy waits there, and the camera stands still
OUT_OF_SIGHT = (7958, 500, 12286)
STEPS_ON_THE_SPOT = 5                           # so often both are put back while the room fades in, or a zombie would have our character by the neck
MODELS_A_RUN = 18                               # the 19th or 20th picture of a longer run was black, in the original as well
WIDTH, HEIGHT = 512, 448
SHOWN = (150, 60, 470, 420)                     # of the picture on a sheet: left, top, right, bottom

KINDS_OF_ENEMY, KINDS = 0x357500, 0x3E          # gThingKinds: where each kind's forms are, of 16 bytes, which begin with the numbers of model and textures
ENEMY_ROW = 0x71A030 + 14 * 0x60                # of gEnemySets: the enemy that waits in the room
ROWS_OF_ROOMS = 0x720030                        # how many of these rows belong to each room
ENEMY = 0x429530                                # where the only enemy of a room lives in gEnemyPool
PLAYER = 0x476DD0                               # gPlayers[0]
PLACE, HEALTH, CHARACTER, WORN_PERSON, COSTUME = 0x38, 0x544, 0xB98, 0xBB4, 0xBBC
FORM_IN_SLOT = 0x70E4D5                         # what the game holds loaded for our character: another value has it load the model again
MODELS_ON_A_SHEET = 24
DOTS_OFF = 6                                    # of 255: less is the card's own rounding (docs/ROOMS.md)


def write(address, value, size=1):
    """The order to change one or two bytes of the game's memory."""
    shift = 8 * (address % 4)
    return f"set {address - address % 4:X}&{(1 << 8 * size) - 1 << shift:X}={value << shift:X}\n"


def put(address, place):
    return "".join(f"set {address + 4 * n:X}={struct.pack('>f', value).hex()}\n" for n, value in enumerate(place))


def enemies(command):
    """{name: orders} for every pair of model and textures. The table is read from the game's memory in play."""
    folder = FOLDER / "table"
    folder.mkdir(parents=True, exist_ok=True)
    script = folder / "script.txt"
    script.write_text(rooms.start(SCENARIO) + "memory play\nsteps 3\n")
    result = port.start(command, rooms.MOST_STEPS, "--no-window", *port.ORIGINAL_LOOK, "--script", script, "--pictures", folder,
                        "--card", folder / "card")
    if "script: finished" not in result.stdout:
        sys.exit(f"the game did not come into play:\n{result.stdout[-500:]}{result.stderr[-500:]}")
    memory = (folder / "play.bin").read_bytes()
    found, seen = {}, set()
    for kind in range(KINDS):
        forms, count = struct.unpack_from("<II", memory, KINDS_OF_ENEMY + 8 * kind)
        for form in range(count):
            looks = tuple(memory[forms + 16 * form:forms + 16 * form + 2])
            if looks not in seen and looks != (0xFF, 0xFF):
                seen.add(looks)
                found[f"enemy-{kind:02X}-{form:02d}"] = write(ENEMY_ROW + 2, kind | form << 8, 2) + write(ENEMY_ROW + 0x1C, 600, 2) + write(ROWS_OF_ROOMS + ROOM, 1)
    return found


def people():
    """{name: orders} for our characters in all their clothes and for the other people, after the files on the disc."""
    with (port.DISC / "disc.iso").resolve().open("rb") as image:
        names = sorted({file.name.upper().rsplit("/", 1)[-1] for file in disc_image.files(image)})
    found = {}
    for name in names:
        if own := re.fullmatch(r"P(\d\d)_(\d\d)\.NBD", name):
            found[f"character-{own[1]}-{own[2]}"] = wear(int(own[1]), int(own[2]), 0)
        elif other := re.fullmatch(r"N(\d+)\.NBD", name):
            found[f"person-{int(other[1]):03d}"] = wear(0, 0, int(other[1]) + 1)
    return found


def wear(character, costume, person):
    return (write(PLAYER + CHARACTER, character) + write(PLAYER + COSTUME, costume) + write(PLAYER + WORN_PERSON, person, 2) + write(FORM_IN_SLOT, 2)
            + write(ROWS_OF_ROOMS + ROOM, 0))


def visit(name, orders):
    room = next(room for room in rooms.rooms(SCENARIO) if (room.room, room.variant) == (ROOM, 0))
    middle = room.cameras[CAMERA].middle
    is_enemy = name.startswith("enemy")
    places = put(PLAYER + PLACE, OUT_OF_SIGHT) + put(ENEMY + PLACE, middle) if is_enemy else put(PLAYER + PLACE, middle)
    text = f"# {name}\n" + orders + write(PLAYER + HEALTH, 2000, 2) + rooms.go_in(room, 1)
    text += (places + f"steps {STEPS_ON_THE_SPOT}\n") * (rooms.STEPS_TO_FADE_IN // STEPS_ON_THE_SPOT)
    return text + rooms.hold(room, CAMERA, 1, OUT_OF_SIGHT if is_enemy else middle) + places + f"steps 1\npicture {name}\n"


def draw(command, wanted, beside_original):
    """{name: [file, and the original's]}. A model that stops the program is named, and a new run goes on with the next one."""
    made, waiting = {}, list(wanted)
    while waiting:
        part = waiting[:MODELS_A_RUN]
        script = FOLDER / f"models-{part[0]}.txt"
        script.write_text(rooms.start(SCENARIO) + "".join(visit(name, wanted[name]) for name in part) + "steps 3\n")
        result, files = port.play(command, rooms.SYSTEM, script, "--no-window")
        if files is None:
            log = result.stdout + result.stderr
            done = re.findall(r"script: picture (\S+)", log)
            files = {name: pictures.FOLDER / rooms.SYSTEM / script.stem / f"{name}.ppm" for name in done}
            why = re.search(r"^.*(?:the game used|no answer|it had to stop).*$", log, re.MULTILINE)
            print(f"{part[len(done)]}: {why[0].strip() if why else log[-600:]}", flush=True)
            waiting = [name for name in waiting if name not in done and name != part[len(done)]]
            part = done
        else:
            waiting = waiting[MODELS_A_RUN:]
        others = pictures.original_pictures(script) if beside_original and files else {}
        made.update({name: [files[name], *([others[name]] if name in others else [])] for name in part})
    return made


def read(file):
    return (pictures.read_ppm if file.suffix == ".ppm" else pictures.read_png)(file)[2]


def write_sheet(path, made, columns=6):
    """The middle of each picture, brightened; with the original, ours is at the left of each pair."""
    cells = [(name, file) for name, files in made.items() for file in files]
    left, top, right, bottom = SHOWN
    across, down = right - left, bottom - top
    width, height = columns * (across + 4), -(-len(cells) // columns) * (down + 14)
    sheet = bytearray(3 * width * height)
    for n, (name, file) in enumerate(cells):
        dots, x, y = read(file), n % columns * (across + 4), n // columns * (down + 14)
        for row in range(down):
            first, at = 3 * ((top + row) * WIDTH + left), 3 * ((y + row) * width + x)
            sheet[at:at + 3 * across] = dots[first:first + 3 * across].translate(BRIGHTER)
        contact_sheet.write_label(sheet, width, x + 2, y + down + 1, name)
    pictures.write_png(path, width, height, bytes(sheet))


BRIGHTER = bytes(min(255, int(255 * (value / 255) ** 0.45)) for value in range(256))


def main():
    words = sys.argv[1:]
    beside_original = words[:1] == ["--beside-original"]
    words = tuple(words[beside_original:]) or ("",)
    FOLDER.mkdir(parents=True, exist_ok=True)
    command = port.build(rooms.SYSTEM)
    wanted = {name: orders for name, orders in (people() | enemies(command)).items() if name.startswith(words)}
    made = draw(command, wanted, beside_original)
    for name, files in made.items() if beside_original else ():
        ours, theirs = map(read, files)
        off = sum(max(abs(a - b) for a, b in zip(ours[at:at + 3], theirs[at:at + 3])) > DOTS_OFF for at in range(0, len(ours), 3))
        print(f"{name}: {off} dots of {WIDTH * HEIGHT} differ by more than {DOTS_OFF}", flush=True)
    names = list(made)
    for n in range(0, len(names), MODELS_ON_A_SHEET):
        write_sheet(FOLDER / f"{'both-' if beside_original else ''}{names[n]}.png", {name: made[name] for name in names[n:n + MODELS_ON_A_SHEET]})
    print(f"{len(made)} of {len(wanted)} models: {FOLDER}")


if __name__ == "__main__":
    main()
