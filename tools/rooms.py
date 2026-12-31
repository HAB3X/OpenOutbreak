#!/usr/bin/env python3
"""Draws the rooms of a scenario without playing to them: every room file of the disc, seen through every camera the room has.

    python3 -I tools/rooms.py SCENARIO [ROOM[/VARIANT] ...]      1, 2, 28, 35 or 41, with --game 2 40 and others; without rooms, all of them

A script (platform/script.c) starts the scenario, then asks for each room as a door does: it sets the next room and says that a door was
taken. The game's own code loads the room. A camera is held as the game's room scripts hold one, with the player's character in the middle of
the zone it is for, because most cameras move with the player. Such a place can lie in a doorway, and the game then walks the player out. So the
room is entered again for every camera, and the picture is taken before a door has opened. No one touches the controls, but the
game goes on, so people, monsters and events of the room appear as they would. docs/ROOMS.md has the results.
"""
import re
import struct
import sys
from collections import namedtuple
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import contact_sheet  # noqa: E402
import disc_image  # noqa: E402
import gamecode  # noqa: E402
import port  # noqa: E402
from gamecode import BUILD, DISC, GAME  # noqa: E402

FOLDER = BUILD / "rooms"
SYSTEM = "mac-arm64"
SCENARIOS = {1: {1: "outbreak", 35: "below-freezing-point", 28: "the-hive", 2: "hellfire", 41: "decisions-decisions"},
             2: {40: "wild-things", 10: "underbelly", 26: "flashback", 15: "desperate-times", 6: "end-of-the-road", 20: "training-ground", 21: "showdown-1",
                 22: "showdown-2", 23: "showdown-3", 29: "elimination-1", 30: "elimination-2", 27: "elimination-3"}}[GAME.number]
Room = namedtuple("Room", "scenario room variant cameras")       # as the disc names it
# A camera's kind (1 stands still, 2 to 9 move with the player), the middle and the four corners of the zone it is for, on the floor, and its list of the
# room's parts (4 words).
Camera = namedtuple("Camera", "kind middle corners parts")

STEPS_TO_FADE_IN, STEPS_A_CAMERA, MOST_STEPS = 125, 6, 12000
CAMERAS_A_RUN = 60                           # after some 150 the infection has run its course and our character dies
ABOVE_THE_ZONES_FLOOR = 40                   # the zones begin a little below the room's floor


def place_of(name, further=0):
    """The address of a thing of this game, in hexadecimal as a script has it."""
    return f"{int(gamecode.symbols_of('main')[name], 16) + further:X}"


# gOptions.doorTaken, room and nextScenario; gRoomCameras.now (the highest byte there), forced and lastCam; the scenario in gBootInfo (the highest byte)
OPTIONS, DOOR, ROOM, NEXT = (place_of("gOptions", n) for n in (0, 0x18, 0x1C, 0x20))
CAMERA_NOW, CAMERA_FORCED, CAMERA_BEFORE = (place_of("gRoomCameras", n) for n in (0, 4, 0x18))
PHASE, ZONES, ZONES_END, PICKED = place_of("gGame"), place_of("gZoneList"), place_of("gZoneList", -4), place_of("gBootInfo")
# From the title to the difficulty, then into play. File 1 with all five scenarios open (tests/scripts/unlocked.txt); File 2 as in
# tests/scenario/file2/wild-things.txt. The menus take any scenario then: the one wanted is put in as the last choice is made.
TO_DIFFICULTY = {1: """hide-movie
wait 90D1C0=30200
press start
wait 90D1C0&FFFFFF=50501
set 305DD8=1F
press circle
wait 90D1C0&FFFFFF=20202
press circle
wait 9251C4&FFFF=108
steps 40
press circle
wait 9251C4&FFFF=109
steps 40
press circle
wait 9251C4&FFFF=50B
steps 20
press circle
steps 30
press circle
""", 2: """hide-movie
wait 307D98&FF00=700
wait 8BFE40=20000
steps 30
press start
wait 8BFE40=30100
press start
wait 8BFE40&FFFFFF=50501
steps 20
press circle
wait 8BFE40&FFFFFF=20202
press circle
wait 8E8E48&FFFF=108
steps 40
press right
steps 60
press circle
wait 8E8E48&FFFF=109
steps 40
press circle
wait 8E8E48&FFFF=10A,8BFE4C&FF=1
steps 40
press circle
wait 8E8E48&FFFF=10A,8BFE4C&FF=2
steps 40
press circle
wait 8E8E48&FFFF=50B
steps 40
press circle
"""}
START = TO_DIFFICULTY[GAME.number] + f"set {PICKED}&FF000000={{scenario:X}}000000\n{{opening}}wait {PHASE}&FF=2\nsteps 10\n"
# What comes before play, and how to leave it when it is well under way: gGame's state and steps. START leaves the first two. The third is sent on to its own
# next step (GamePhase_PlayMessage), because it has no way out in play and the original's run would take forever over its film.
MOVIE, STAGED_SCENE = (f"{PHASE}&FFFF=40E", "press start"), (f"{PHASE}&FFFFFF=1080E", "press start")
SCENE_IN_THE_ROOM = (f"{PHASE}&FFFF=304", f"set {PHASE}&FF00=400")
OPENINGS = {1: (MOVIE, STAGED_SCENE), 35: (STAGED_SCENE,), 28: (STAGED_SCENE,), 2: (SCENE_IN_THE_ROOM,), 41: (SCENE_IN_THE_ROOM,),
            # The training and the short modes have none.
            40: (MOVIE, STAGED_SCENE), 10: (), 26: (STAGED_SCENE,), 6: (STAGED_SCENE,), 15: (), **dict.fromkeys((20, 21, 22, 23, 27, 29, 30), ())}
# gWorldState.roomVariant, gOptions.nextScenario and nextRoom, gOptions.doorTaken; then gOptions.room and gGame.state, 2 for play
ENTER = f"""set {{variant_at:X}}&{{variant_bits:X}}={{variant:X}}
set {NEXT}={{room:X}}{{scenario:04X}}
set {DOOR}&FF=1
wait {ROOM}&FFFF={{room:X}},{PHASE}&FF=2
set {ZONES}=0
set {ZONES_END}=0
steps {{fade}}
"""
# The two sets empty the list of the room's zones (gZoneList and its other end), as the game does with each room. Our character still stands where the last
# camera left them. If that lies in an exit, they would walk out while the picture fades in, and the pictures would show another room.
# Before a picture: goes on only in this room and with this camera (gOptions.room, gRoomCameras.now). Else the run stops here and is reported.
SEEN = f"wait {ROOM}&FFFF={{room:X}},{CAMERA_NOW}&FF000000={{camera:02X}}000000\n"
VARIANTS = int(place_of("gWorldState", 0x2A0), 16)
# (scenario, room) that cannot be entered this way, in the original either: its script calls address 0, and with the script off the partners stop the game.
NOT_THIS_WAY = {(41, 73)}
# The player's place (gPlayers[0]), then gRoomCameras.forced and forcedTime. FFFE never runs out.
PLACE = "set " + ",".join(f"{place_of('gPlayers', 0x38 + 4 * n)}={{{axis}}}" for n, axis in enumerate("xyz")) + "\n"
CAMERA = PLACE + f"set {CAMERA_FORCED}&FFFFFF00=FFFE{{camera:02X}}00\nsteps {{steps}}\n"


def cameras(data):
    """The cameras of a room, from the room's data (RoomCamFile and RoomCamDef in room_cameras.c)."""
    start = struct.unpack_from("<I", data)[0]
    count = struct.unpack_from("<H", data, start + 4)[0]
    for place in struct.unpack_from(f"<{count}I", data, start + 8):
        corners = struct.unpack_from("<24i", data, start + place + 0x24)
        x, y, z = (corners[axis::3] for axis in range(3))
        at, floor = start + place, min(y) + ABOVE_THE_ZONES_FLOOR
        yield Camera(data[at], (sum(x) / 8, floor, sum(z) / 8), [(x[n], floor, z[n]) for n in range(4)], struct.unpack_from("<4I", data, at + 0xE4))


def rooms(scenario):
    """Every room file of a scenario. Without room data beside it, it has no cameras: the game looks for no other's."""
    with (DISC / "disc.iso").resolve().open("rb") as image:
        files = {file.name.lower().rsplit("/", 1)[-1]: file for file in disc_image.files(image)}
        for name in sorted(files):
            found = re.fullmatch(rf"r{scenario:03d}(\d\d)(\d\d)\.nbd", name)
            if found:
                data = files.get(name[:-3] + "rdt")
                yield Room(scenario, int(found[1]), int(found[2]), list(cameras(disc_image.read(image, data))) if data else [])


def name_of(room):
    return f"r{room.room:02d}{room.variant:02d}"


def go_in(room, fade=STEPS_TO_FADE_IN):
    """The orders to enter a room, as a door does it, and to wait until it is no longer dark."""
    at = VARIANTS + room.room
    shift = 8 * (at % 4)
    return ENTER.format(variant_at=at - at % 4, variant_bits=0xFF << shift, variant=room.variant << shift, room=room.room, scenario=room.scenario,
                        fade=fade)


def hold(room, camera, steps=STEPS_A_CAMERA, at=None):
    """The orders to put the player into the middle of a camera's zone, or at another place, and hold that camera."""
    place = {axis: struct.pack(">f", value).hex() for axis, value in zip("xyz", at or room.cameras[camera].middle)}
    return CAMERA.format(**place, camera=camera, steps=steps)


def seen(room, camera):
    return SEEN.format(room=room.room, camera=camera)


def name_with(room, camera):
    return f"{name_of(room)}-{camera:02d}"


def enter_with(room, camera, name):
    """The orders to enter a room, hold one of its cameras and keep the picture under this name."""
    return go_in(room) + hold(room, camera) + seen(room, camera) + f"picture {name}\n"


def enter(room):
    return f"# {name_of(room)}\n" + "".join(enter_with(room, n, name_with(room, n)) for n in range(len(room.cameras)))


def start(scenario):
    """The orders from the title into play."""
    return START.format(scenario=scenario, opening="".join(f"wait {what}\nsteps 60\n{leave}\n" for what, leave in OPENINGS[scenario]))


def draw(scenario, wanted, *options, folder=None, visit=enter):
    """Yields (room, why it stopped or None). After a room that stops the program, a new run goes on with the next one. `visit(room)` gives the orders for a
    room; its last one keeps a picture."""
    folder = folder or FOLDER / SCENARIOS[scenario]
    folder.mkdir(parents=True, exist_ok=True)
    command = port.build(SYSTEM)
    left = []
    waiting = list(wanted)
    while left or waiting:
        while waiting and (not left or sum(len(room.cameras) for room in [*left, waiting[0]]) <= CAMERAS_A_RUN):
            left.append(waiting.pop(0))
        script = folder / "script.txt"
        script.write_text(start(scenario) + "".join(map(visit, left)))
        result = port.start(command, MOST_STEPS, "--no-window", *port.ORIGINAL_LOOK, "--script", script, "--pictures", folder, "--card", folder / "card", *options)
        log = result.stdout + result.stderr
        (folder / f"log-{name_of(left[0])}.txt").write_text(log)
        if "script: finished" in log:
            for room in left:
                yield room, None
            left = []
            continue
        made = [name for name in re.findall(r"script: picture (\S+)", log)]
        done = [room for room in left if visit(room).split()[-1] in made]
        why = re.findall(r"^\[ *\d+\] (the game .*|.*no answer.*|.*stop.*)$", log, re.M)
        for room in done:
            yield room, None
        if len(done) == len(left):
            left = []
            continue
        last = made[-1] if made else "nothing"
        yield left[len(done)], f"{why[-1] if why else 'it goes no further'}; the last picture was {last}"
        left = left[len(done) + 1:]


def write_sheet(scenario):
    folder = FOLDER / SCENARIOS[scenario]
    files = {file.stem: file for file in sorted(folder.glob("r*.ppm"))}
    contact_sheet.write(FOLDER / f"{SCENARIOS[scenario]}.png", files, 10)
    print(f"{len(files)} pictures: {FOLDER / SCENARIOS[scenario]}.png")


def chosen(scenario, wanted):
    """The rooms with cameras that can be entered: those wanted (ROOM or ROOM/VARIANT), or all."""
    found = [r for r in rooms(scenario) if r.cameras and (not wanted or str(r.room) in wanted or f"{r.room}/{r.variant}" in wanted)]
    for room in [r for r in found if (r.scenario, r.room) in NOT_THIS_WAY]:
        print(f"{name_of(room)}: {len(room.cameras)} cameras; left out, the original stops there too", flush=True)
        found.remove(room)
    return found


def main():
    if len(sys.argv) < 2 or not sys.argv[1].isdigit() or int(sys.argv[1]) not in SCENARIOS:
        sys.exit(__doc__)
    scenario = int(sys.argv[1])
    for room, why in draw(scenario, chosen(scenario, sys.argv[2:])):
        print(f"{name_of(room)}: {len(room.cameras)} cameras; {why or 'drawn'}", flush=True)
    write_sheet(scenario)


if __name__ == "__main__":
    main()
