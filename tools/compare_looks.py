#!/usr/bin/env python3
"""Draws the same moments of play as a PS2 shows them and with the look Clean, for a person to compare. The pictures go to build/compare/.

    python3 -I tools/compare_looks.py            the whole pictures, and list.tsv
    python3 -I tools/compare_looks.py crops      for each setting alone the part it changes most, off and on, and crops.tsv
    python3 -I tools/compare_looks.py [--game 2] older        one room on Linux, drawn with the newest Vulkan and as on an old card, with Khronos's checker on

Every run plays the same script with the same clock, so a moment is the same step of the game in each, and nothing has moved in between.
"""
import re
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import linux_vm  # noqa: E402
import pictures  # noqa: E402
import port  # noqa: E402
import rooms  # noqa: E402
from gamecode import BUILD  # noqa: E402

FOLDER = BUILD / "compare"
SIZES = {"3840x2160": (3840, 2160, 2880), "1920x1080": (1920, 1080, 1440)}       # width, height, and the width of 4:3 in it
# (scenario, room, variant, camera): name, what there is to see
MOMENTS = {
    (1, 1, 0, 6): ("bar", "a dark room with lights, many small things"),
    (1, 4, 0, 0): ("washroom", "a tiled floor and a shadow on it"),
    (1, 5, 0, 0): ("corridor", "a floor and walls seen at a flat angle; in 16:9 the set ends at the right"),
    (1, 8, 0, 4): ("study", "a character close to the camera"),
    (1, 12, 0, 1): ("cellar", "lamps, and a strong shadow on the floor"),
    (1, 14, 0, 7): ("roof", "wire fences"),
    (1, 18, 0, 0): ("street", "a wide place"),
}


def script(scenario):
    text = rooms.start(scenario)
    found = {(r.room, r.variant): r for r in rooms.rooms(scenario)}
    for (number, room, variant, camera), (name, _) in MOMENTS.items():
        if number == scenario:
            text += rooms.enter_with(found[room, variant], camera, name)
    return text


def play(folder, scenario, *options):
    """Plays a scenario's moments once. Answers {name: step of the game}."""
    folder.mkdir(parents=True, exist_ok=True)
    order = folder / "script.txt"
    order.write_text(script(scenario))
    result = port.start(port.build(rooms.SYSTEM), rooms.MOST_STEPS, "--no-window", *port.ORIGINAL_LOOK, "--script", order, "--pictures", folder, "--card", folder / "card", *options)
    if "script: finished" not in result.stdout:
        sys.exit(f"compare_looks: a run did not end\n{(result.stdout + result.stderr)[-1500:]}")
    return {name: int(step) for step, name in re.findall(r"\[ *(\d+)\] script: picture (\S+)", result.stdout)}


def to_png(source, target, *options):
    subprocess.run(["sips", "-s", "format", "png", *options, str(source), "--out", str(target)], check=True, capture_output=True)


# Each setting alone: (file, off, on). The others are as in the original look, but for a floor and hair the edges are smooth in both, so that only the
# textures differ. All in 4:3 at 1920 by 1080.
SMOOTH = ("--setting", "edges", "msaa4")
CROPS = [("textures", SMOOTH, (*SMOOTH, "--setting", "textures", "sharp")), ("edges-msaa4", (), SMOOTH),
         ("edges-smaa", (), ("--setting", "edges", "smaa")), ("shadows-sharp", (), ("--setting", "shadows", "sharp")),
         ("shadows-soft", (), ("--setting", "shadows", "soft"))]
CROP_SIZE = "1440x1080"
CROP, ENLARGED, STEP = (160, 120), 4, 40


def largest_change(before, after):
    """(how much, x, y): the part of a picture of the crop's size that differs most to the eye: a change of 5 shows in a dark corner, not beside a lamp."""
    DARK = 8
    width, height, a = before
    b = after[2]
    sums = {}
    for y in range(0, height, 2):
        row = 3 * y * width
        for x in range(0, width - STEP + 1, STEP):
            at = row + 3 * x
            one, two = a[at:at + 3 * STEP], b[at:at + 3 * STEP]
            if one != two:
                sums[x // STEP, y // STEP] = sums.get((x // STEP, y // STEP), 0) + sum(abs(p - q) for p, q in zip(one, two)) * DARK / (DARK + sum(one) / len(one))
    across, down = CROP[0] // STEP, CROP[1] // STEP
    return max((sum(sums.get((x + i, y + k), 0) for i in range(across) for k in range(down)), x * STEP, y * STEP)
               for x in range(width // STEP - across + 1) for y in range(height // STEP - down + 1))


def enlarge(picture, left, top, right, bottom):
    """A part of a picture as large dots, CROP times ENLARGED; the part's corners may lie between dots."""
    width, _, dots = picture
    out_width, out_height = CROP[0] * ENLARGED, CROP[1] * ENLARGED
    columns = [int(left + (right - left) * (x + 0.5) / out_width) for x in range(out_width)]
    rows = []
    for y in range(out_height):
        at = 3 * width * int(top + (bottom - top) * (y + 0.5) / out_height)
        rows.append(b"".join(dots[at + 3 * x:at + 3 * x + 3] for x in columns))
    return rows


def write_pair(name, off, on):
    gap = bytes([128]) * 3 * 16
    rows = [a + gap + b for a, b in zip(off, on)]
    pictures.write_png(FOLDER / f"crop-{name}.png", len(rows[0]) // 3, len(rows), b"".join(rows))


def crops():
    work, lines, made = FOLDER / "work-crops", ["file\tsetting\toff (left)\ton (right)\tmoment\tpart: x, y, width, height\tenlarged\thow much it changes there"], {}

    def pictures_with(options):
        if options not in made:
            folder = work / ("-".join(options[1:]).replace("--setting-", "") or "plain")
            play(folder, 1, "--size", CROP_SIZE, *options)
            made[options] = {name: pictures.read_ppm(folder / f"{name}.ppm") for name, _ in MOMENTS.values()}
        return made[options]

    for name, off, on in CROPS:
        before, after = pictures_with(off), pictures_with(on)
        (much, x, y), moment = max((largest_change(before[m], after[m]), m) for m in before)
        box = (x, y, x + CROP[0], y + CROP[1])
        write_pair(name, enlarge(before[moment], *box), enlarge(after[moment], *box))
        mean = much / (CROP[0] * CROP[1] / 2 * 3)
        lines.append(f"crop-{name}.png\t{name}\toff\ton\t{moment}\t{x}, {y}, {CROP[0]}, {CROP[1]} of 1440 by 1080\t{ENLARGED} times\t{mean:.2f} of 255 on average, weighed against the brightness")
        print(lines[-1], flush=True)
    # The resolution: a PS2's dots against the screen's, on the face closest to the camera
    play(work / "ps2", 1)
    x, y = 720, 450
    box = (x, y, x + CROP[0], y + CROP[1])
    small = (x * 512 / 1440, y * 448 / 1080, (x + CROP[0]) * 512 / 1440, (y + CROP[1]) * 448 / 1080)
    write_pair("resolution", enlarge(pictures.read_ppm(work / "ps2/study.ppm"), *small), enlarge(pictures_with(())["study"], *box))
    lines.append(f"crop-resolution.png\tresolution\t512 by 448\t1440 by 1080\tstudy\t{x}, {y}, {CROP[0]}, {CROP[1]} of 1440 by 1080\t{ENLARGED} times; the PS2's dots 11 by 10\tchosen by hand: the face")
    (FOLDER / "crops.tsv").write_text("\n".join(lines) + "\n")


# Every kind of drawing at once: many samples, a mix of them, a second picture, the light of flashes, and a filter over the whole picture
ALL_KINDS = ("--setting", "look", "modern", "--setting", "shadows", "soft", "--setting", "sharpening", "50")


def older():
    system, scenario = "linux-arm64", next(number for number in (1, 40) if number in rooms.SCENARIOS)
    command = linux_vm.with_settings(port.build(system), **linux_vm.VULKAN_CHECKER)
    room = next(r for r in rooms.rooms(scenario) if r.cameras)
    made = {}
    for way in ("off", "on"):
        folder = FOLDER / f"older-{way}"
        folder.mkdir(parents=True, exist_ok=True)
        order = folder / "script.txt"
        order.write_text(rooms.start(scenario) + rooms.enter_with(room, 0, "room"))
        result = port.start(command, rooms.MOST_STEPS, "--no-window", *ALL_KINDS, "--setting", "older_graphics", way, "--script", order, "--pictures", folder,
                            "--card", folder / "card")
        said = result.stdout + result.stderr
        (folder / "log.txt").write_text(said)
        if "script: finished" not in said:
            sys.exit(f"compare_looks: a run did not end\n{said[-1500:]}")
        faults = [line for line in said.splitlines() if "VUID" in line or "SYNC-HAZARD" in line]
        print(next(line for line in said.splitlines() if "graphics: Vulkan" in line), f"; {len(faults)} complaints of the checker", *faults[:5], sep="\n")
        made[way] = pictures.read_ppm(folder / "room.ppm")
        pictures.write_png(folder / "room.png", *made[way])
    average, largest, dots, _ = pictures.difference(made["off"], made["on"], 0)
    print(f"{rooms.SCENARIOS[scenario]}, {rooms.name_of(room)}: {dots} dots differ, by at most {largest} of 255, on average {average:.4f}: {FOLDER / 'older-on/room.png'}")
    sys.exit(largest > 0)


def main():
    if sys.argv[1:] == ["crops"]:
        return crops()
    if sys.argv[1:] == ["older"]:
        return older()
    lines = ["file\tmoment\tscenario, room and camera\tstep of the game\tlook\tsize\twhat to see"]
    work = FOLDER / "work"
    for scenario in sorted({key[0] for key in MOMENTS}):
        steps = play(work / "ps2", scenario)
        runs = {"ps2-4x3": steps}
        for size, (width, height, _) in SIZES.items():
            for look, shape in (("clean-4x3", "4:3"), ("clean-16x9", "16:9")):
                runs[look, size] = play(work / f"{look}-{size}", scenario, "--size", size, "--setting", "look", "clean", "--setting", "shape", shape)
                if runs[look, size] != steps:
                    sys.exit(f"compare_looks: {look} at {size} took its pictures at other steps")
        for key, (name, what) in MOMENTS.items():
            if key[0] != scenario:
                continue
            place = f"{rooms.SCENARIOS[scenario]}, room {key[1]}, variant {key[2]}, camera {key[3]}"
            for size, (width, height, tv) in SIZES.items():
                for look in ("ps2-4x3", "clean-4x3", "clean-16x9"):
                    file = FOLDER / f"{name}-{look}-{size}.png"
                    if look == "ps2-4x3":                 # as a television does it: smoothly to 4:3, black beside it
                        to_png(work / "ps2" / f"{name}.ppm", file, "-z", str(height), str(tv))
                        subprocess.run(["sips", "--padToHeightWidth", str(height), str(width), "--padColor", "000000", str(file)], check=True, capture_output=True)
                    else:
                        to_png(work / f"{look}-{size}" / f"{name}.ppm", file)
                    lines.append(f"{file.name}\t{name}\t{place}\t{steps[name]}\t{look}\t{size}\t{what}")
            print(f"{name}: step {steps[name]}", flush=True)
    (FOLDER / "list.tsv").write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
