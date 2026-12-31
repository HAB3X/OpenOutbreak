#!/usr/bin/env python3
"""Shows what a wider picture lets one see beside the game's own, for every camera of a scenario's rooms.

    python3 -I tools/wide_rooms.py SCENARIO [ROOM[/VARIANT] ...]      scenarios and rooms as for tools/rooms.py

Everything is drawn in 21:9, which holds 16:9 and 4:3 as well. Two of three cameras move with the player, so each of those is looked through with
the player in the middle and in the corners of the zone it is for; and each time with the camera's own list of the room's parts, and with every part. Where nothing is drawn, the picture is
magenta: there the set ends. build/wide/SCENARIO/ gets cameras.tsv with the worst that was counted for each camera, and sheets with the picture that shows
most, the two lists beside each other. A person decides from these (port/drawing/wide_cameras.h).
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import contact_sheet  # noqa: E402
import pictures  # noqa: E402
import rooms  # noqa: E402
from gamecode import BUILD  # noqa: E402

HEIGHT = 448
WIDTH = HEIGHT * 21 // 9 // 2 * 2
SHAPES = {"4:3": HEIGHT * 4 // 3, "16:9": HEIGHT * 16 // 9, "21:9": WIDTH}         # how many dots across each has
OPTIONS = ("--every-side", "--setting", "shape", "21:9", "--size", f"{WIDTH}x{HEIGHT}")
MAGENTA = f"set {rooms.place_of('gBackgroundColour')}&FFFFFF=FF00FF\nsteps 1\n"                                             # gSceneLights.backColor, read with the room
PARTS, CAMERA_SIZE = int(rooms.place_of("gRoomCameras", 0x34 + 0x154), 16), 0x198                                # gRoomCameras.cams[0].parts, 4 words
CAMERAS_ON_A_SHEET, COLUMNS = 60, 2
LISTS = ("listed", "opened")
EVERY_PART = (0xFFFFFFFF,) * 4
STANDS_STILL, ALSO_TURN = 1, (4, 6, 7, 9)                                                # kinds of cameras
JUST_INSIDE = 0.94
ROWS_OF_AN_END = 3                                                                 # of every other one: as little is no more than a crack
SEEN_TO_DIFFER = 18                                                                # of 765, for a dot
LINE = bytes((255, 255, 0))


def with_parts(camera, words):
    """The list is only read when the camera changes, so the present one is made none. Then the game puts it at once where it belongs for the player's place;
    else it would glide there, a sixth of the way in each step."""
    at = PARTS + CAMERA_SIZE * camera
    return "".join(f"set {at + 4 * n:X}={word:X}\n" for n, word in enumerate(words)) + f"set {rooms.CAMERA_NOW}&FF000000=FF000000\nset {rooms.CAMERA_BEFORE}=0\n"      # now, lastCam


def views(camera):
    """The places of the player to look from: the middle of the zone, and just inside its corners. For a camera that only slides, two corners across from each
    other are the two ends of its way."""
    if camera.kind == STANDS_STILL:
        return [camera.middle]
    corners = camera.corners if camera.kind in ALSO_TURN else camera.corners[::2]
    return [camera.middle] + [tuple(middle + JUST_INSIDE * (corner - middle) for middle, corner in zip(camera.middle, one)) for one in corners]


def names(room, n):
    """The pictures of a camera: for each view one with each list."""
    return [[f"{rooms.name_with(room, n)}-{view}-{which}" for which in LISTS] for view in range(len(views(room.cameras[n])))]


def visit(room, only=None):
    """The orders for all cameras of a room, or for these."""
    text = ""
    for n, camera in enumerate(room.cameras):
        if only and n not in only:
            continue
        text += rooms.go_in(room) + MAGENTA
        for place, pair in zip(views(camera), names(room, n)):
            for name, parts in zip(pair, (camera.parts, EVERY_PART)):
                text += with_parts(n, parts) + rooms.hold(room, n, 1, place) + rooms.seen(room, n) + f"picture {name}\n"
    return text


def sample(dots, left, right):
    """Every other dot of every other row, as (red, green, blue)."""
    for y in range(0, HEIGHT, 2):
        row = dots[3 * (y * WIDTH + left):3 * (y * WIDTH + right)]
        yield from zip(row[::6], row[1::6], row[2::6])


def empty(dot):
    """Whether nothing is there. A lamp's glow adds green to the magenta. Darker magenta is a floor that one sees through, as in the game's own part: its boards
    lie over a mirrored room."""
    return dot[0] > 230 and dot[2] > 230 and dot[1] < 200


def edge(shape):
    return (WIDTH - SHAPES[shape]) // 2


def counted(listed, opened):
    """In percent of the side it is on, the larger side of the two: how much is empty with either list, and how much differs between them."""
    zones = {"4:3": [(edge("4:3"), WIDTH - edge("4:3"))]}
    for outer, inner in (("16:9", "4:3"), ("21:9", "16:9")):
        zones[outer] = [(edge(outer), edge(inner)), (WIDTH - edge(inner), WIDTH - edge(outer))]
    found = {}
    for zone, sides in zones.items():
        shares = []
        for left, right in sides:
            pairs = list(zip(sample(listed, left, right), sample(opened, left, right)))
            shares.append([100 * sum(map(test, pairs)) / len(pairs) for test in (
                lambda pair: empty(pair[0]), lambda pair: empty(pair[1]), lambda pair: sum(abs(a - b) for a, b in zip(*pair)) > SEEN_TO_DIFFER)])
        for what, share in zip(("listed", "opened", "differs"), map(max, zip(*shares))):
            found[f"{zone} {what}"] = share
    return {**found, "listed reaches": reaches(listed), "opened reaches": reaches(opened)}


def reaches(dots):
    """How wide the picture can be, in thousandths of its height, before anything empty comes in beside the game's own part."""
    def ends(x):
        return sum(empty(dots[at:at + 3]) for at in range(3 * x, len(dots), 2 * 3 * WIDTH)) >= ROWS_OF_AN_END
    out = edge("4:3")
    for x in range(edge("4:3") - 1, -1, -1):                            # outwards, on both sides at once
        if ends(x) or ends(WIDTH - 1 - x):
            break
        out = x
    return 1000 * (WIDTH - 2 * out) // HEIGHT


def tells(found):
    """How much a view has to say of what lies beside the game's own part."""
    return max(found[f"{shape} {what}"] for shape in ("16:9", "21:9") for what in ("listed", "opened", "differs"))


def write_sheet(path, chosen):
    """The two pictures of each camera beside each other, half as large, with thin lines where 4:3 and 16:9 end."""
    across, down = WIDTH // 2, HEIGHT // 2
    gap, label = contact_sheet.GAP, contact_sheet.LABEL
    rows = -(-len(chosen) // COLUMNS)
    width, height = COLUMNS * 2 * (across + gap) + gap, rows * (down + label + gap) + gap
    sheet = bytearray([contact_sheet.BACKGROUND]) * (3 * width * height)
    marks = [side for name in ("4:3", "16:9") for side in ((WIDTH - SHAPES[name]) // 4, (WIDTH + SHAPES[name]) // 4)]
    for n, (name, files) in enumerate(chosen):
        for k, file in enumerate(files):
            dots = pictures.read_png(file)[2]
            x, y = gap + (n % COLUMNS * 2 + k) * (across + gap), gap + n // COLUMNS * (down + label + gap)
            for row in range(down):
                at = 3 * ((y + row) * width + x)
                line = dots[6 * row * WIDTH:6 * row * WIDTH + 3 * WIDTH]
                for colour in range(3):
                    sheet[at + colour:at + 3 * across:3] = line[colour::6]
                for mark in marks:
                    if row % 8 < 4:
                        sheet[at + 3 * mark:at + 3 * mark + 3] = LINE
            contact_sheet.write_label(sheet, width, x + 2, y + down + 1, f"{name} {LISTS[k]}")
    pictures.write_png(path, width, height, bytes(sheet))


def draw_the_missing(scenario, room, folder):
    """In a long run the scenario goes on, and may take the camera for something of its own; the run stops there. A new one goes on from that camera. One that
    does not come even as the first is given up."""
    given_up = set()
    while missing := [n for n in range(len(room.cameras)) if n not in given_up
                      and not all((folder / f"{one}.ppm").exists() for pair in names(room, n) for one in pair)]:
        list(rooms.draw(scenario, [room], *OPTIONS, folder=folder, visit=lambda room, only=missing: visit(room, only)))
        first = [one for pair in names(room, missing[0]) for one in pair]
        if not all((folder / f"{one}.ppm").exists() for one in first):
            given_up.add(missing[0])
            print(f"{rooms.name_with(room, missing[0])}: NOT DRAWN, the game does not stay with this camera", flush=True)


def main():
    if len(sys.argv) < 2 or not sys.argv[1].isdigit() or int(sys.argv[1]) not in rooms.SCENARIOS:
        sys.exit(__doc__)
    scenario = int(sys.argv[1])
    folder = BUILD / "wide" / rooms.SCENARIOS[scenario]
    folder.mkdir(parents=True, exist_ok=True)
    table, made = {}, []
    for room, why in rooms.draw(scenario, rooms.chosen(scenario, sys.argv[2:]), *OPTIONS, folder=folder, visit=visit):
        print(f"{rooms.name_of(room)}: {why or 'drawn'}", flush=True)
        draw_the_missing(scenario, room, folder)
        for camera in range(len(room.cameras)):
            name = rooms.name_with(room, camera)
            files = [[folder / f"{one}.ppm" for one in pair] for pair in names(room, camera)]
            seen = [[pictures.read_ppm(file)[2] for file in pair] for pair in files if all(file.exists() for file in pair)]
            if not seen:
                continue
            found = [counted(*pair) for pair in seen]
            table[name] = {what: (min if what.endswith("reaches") else max)(one[what] for one in found) for what in found[0]}
            most = max(range(len(found)), key=lambda view: tells(found[view]))
            kept = [folder / f"{name}-{which}.png" for which in LISTS]
            for file, dots in zip(kept, seen[most]):
                pictures.write_png(file, WIDTH, HEIGHT, dots)
            made.append((name, kept))
            for file in folder.glob(f"{name}-*.ppm"):
                file.unlink()
    if table:
        heads = list(next(iter(table.values())))
        (folder / "cameras.tsv").write_text("camera\t" + "\t".join(heads) + "\n" + "".join(
            name + "".join(f"\t{found[head]:.1f}" for head in heads) + "\n" for name, found in table.items()))
    for n in range(0, len(made), CAMERAS_ON_A_SHEET):
        write_sheet(folder / f"sheet-{n // CAMERAS_ON_A_SHEET + 1}.png", made[n:n + CAMERAS_ON_A_SHEET])
    print(f"{len(made)} cameras: {folder}")


if __name__ == "__main__":
    main()
