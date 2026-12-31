"""Goes through every pair of neighbouring pictures of a film at 120 pictures a second and finds what does not belong between two steps.

    python3 tools/smooth_sweep.py SCRIPT [SHOWN]        plays the script, which films nothing itself, and lists the SHOWN worst moments (20)
    python3 tools/smooth_sweep.py SCRIPT wide [SHOWN]   the same in a wide picture, 16:9; also whether a picture between shows more at the sides than its step
    Both write the pictures of the worst moments as well, five in a row each: the step before, three between, the step. build/smooth/SCRIPT-WHAT.png

A step has four pictures: three between and its own. Each is cut into fields of 16 by 16 dots. Whatever moves takes its brightness along, so a field
may only have a brightness that it or a field around it has at one of the two ends. A limb that flies or a ghost is brighter or darker than that. The same
holds for each picture and its two neighbours, which finds a flicker. What appears, vanishes or cuts does so between two steps, before the first picture
between; that is right and is not counted.

The film goes through a pipe and is never kept. NumPy is needed.
"""
import heapq
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gamecode import DISC, ROOT  # noqa: E402
from pictures import write_png  # noqa: E402

FIELD, PICTURES = 16, 4
WIDTH, HEIGHT = 512, 384
WIDE = 688
# Of 255, on average over a field. Beside fields that hold thin bright things a little is always left.
OUTSIDE, FLICKER = 8.0, 8.0


def fields(picture):
    grey = picture.astype(np.float32).mean(axis=2)
    return grey.reshape(HEIGHT // FIELD, FIELD, WIDTH // FIELD, FIELD).mean(axis=(1, 3))


def around(field, choose):
    """Of each field and the eight around it, the largest or the smallest."""
    wide = np.pad(field, 1, mode="edge")
    rows, columns = field.shape
    return choose([wide[y:y + rows, x:x + columns] for y in range(3) for x in range(3)], axis=0)


def leaves(picture, ends):
    """How far a picture's fields are brighter or darker than anything at or around their place in the ends."""
    most = np.max([around(e, np.max) for e in ends], axis=0)
    least = np.min([around(e, np.min) for e in ends], axis=0)
    return float(np.maximum(picture - most, least - picture).max())


def judge(before, between, own):
    """How far the pictures between leave the two steps, and how far one of them leaves its two neighbours: a flicker."""
    # What cuts or appears is at its new place from the first picture between on, so that one counts as an end too, and is itself held against the next.
    outside = max(leaves(p, (before, between[0], own)) for p in between[1:])
    flicker = max(leaves(between[0], (before, between[1])), leaves(between[1], (between[0], between[2])), leaves(between[2], (between[1], own)))
    return outside, flicker


def sides(picture):
    """How many columns are black at the left and at the right: what lies beside the width that the room's camera may show."""
    lit = np.flatnonzero(picture.max(axis=(0, 2)) > 0)
    return (int(lit[0]), WIDTH - 1 - int(lit[-1])) if len(lit) else (WIDTH, WIDTH)


def shows_beside(between, own):
    """How many columns more than the step's own picture one of those between shows."""
    left, right = sides(own)
    if left + right >= WIDTH:
        return 0
    return max(max(left - a, right - b) for a, b in map(sides, between))


def pictures_of(stream):
    while head := stream.readline():
        width, height = map(int, stream.readline().split())
        stream.readline()
        assert head == b"P6\n" and (width, height) == (WIDTH, HEIGHT), "not the film that was asked for"
        yield np.frombuffer(stream.read(width * height * 3), np.uint8).reshape(height, width, 3)


def film(script, program, options=()):
    """Plays the script and gives every picture of it as it comes."""
    with tempfile.TemporaryDirectory(dir=ROOT / "build") as folder:
        pipe, playing = Path(folder) / "sweep.ppms", Path(folder) / "script.txt"
        os.mkfifo(pipe)
        playing.write_text("film sweep 120\n" + script.read_text().rstrip() + "\nfilm end\n")
        command = [program, "--disc", (DISC / "disc.iso").resolve(), "--fast", "--fixed-clock", "--steps", 100000, "--size", f"{WIDTH}x{HEIGHT}",
                   "--setting", "look", "clean", "--setting", "frame_rate", "120", "--script", playing, "--pictures", folder,
                   "--card", Path(folder) / "card", *options]
        with open(ROOT / "build/smooth-sweep.log", "w") as log:
            game = subprocess.Popen([str(c) for c in command], stdout=log, stderr=log)
        with open(pipe, "rb") as stream:
            yield from pictures_of(stream)
        if game.wait():
            sys.exit(f"smooth_sweep: the game did not play the script to its end: {ROOT / 'build/smooth-sweep.log'}")


def sweep(script, program, shown):
    """[(outside, flicker, columns shown beside, number of the step's own picture)] for every step of the script, and for each of the three the `shown`
    worst moments with their pictures."""
    found, worst, last, before, group = [], [[], [], []], None, None, []
    for number, picture in enumerate(film(script, program)):
        group.append(picture)
        if len(group) < PICTURES:
            continue
        of_fields = [fields(p) for p in group]
        if before is not None:
            judged = (*judge(before, of_fields[:3], of_fields[3]), shows_beside(group[:3], group[3]) if WIDTH == WIDE else 0)
            found.append((*judged, number))
            for value, kept in zip(judged, worst):
                if value > 0 and (len(kept) < shown or value > kept[0][0]):
                    heapq.heappush(kept, (value, number, [last, *group]))
                    if len(kept) > shown:
                        heapq.heappop(kept)
        before, last, group = of_fields[3], group[3], []
    return found, worst


def main():
    global WIDTH
    program = ROOT / "build/port/mac-arm64/outbreak"
    script, rest = Path(sys.argv[1]), sys.argv[2:]
    if rest[:1] == ["wide"]:
        WIDTH, rest = WIDE, rest[1:]
    (ROOT / "build/smooth").mkdir(exist_ok=True)
    found, worst = sweep(script, program, int(rest[0]) if rest else 20)
    for place, (title, limit) in enumerate((("outside", OUTSIDE), ("flicker", FLICKER), ("beside", 0))):
        kept = sorted(worst[place], key=lambda k: (-k[0], k[1]))
        print(f"{title}: {sum(f[place] > limit for f in found)} of {len(found)} steps above {limit}; the worst, with the picture they end at:")
        print("  " + "  ".join(f"{value:.1f}@{number}" for value, number, _ in kept))
        if kept:
            rows = np.concatenate([np.concatenate(pictures, axis=1) for _, _, pictures in kept])[::2, ::2]
            write_png(ROOT / f"build/smooth/{script.stem}-{title}.png", rows.shape[1], rows.shape[0], rows.tobytes())


if __name__ == "__main__":
    main()
