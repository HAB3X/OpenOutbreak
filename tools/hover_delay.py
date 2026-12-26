#!/usr/bin/env python3
"""Measures how long a menu's highlight takes to follow the mouse, from the mouse's move to the first picture that shows it.

The game is started, taken to its title menu, and the pointer is moved between two rows many times, at times that do not line up with the
game's own steps. Every picture the game makes is read (--control's stream), and the first one in which the row under the pointer looks
different is the answer; so is the first from which it stays so (a highlight that blinks is not steady until it stops). Prints a line a
move (--verbose) and the middle, best and worst of them.

    python3 tools/hover_delay.py file1 [--moves 40]      (the discs: as tools/playtest.py finds them)

The time ends when the picture is made. The window then shows it at the screen's next refresh, which is not counted here."""
import argparse
import os
import random
import re
import statistics
import struct
import sys
import tempfile
import time
from pathlib import Path

import playtest

ROOT = Path(__file__).resolve().parent.parent
TITLE_AFTER = 45        # seconds from the start by which PRESS START is up
WATCH = 0.45            # seconds of pictures read after a move
CHANGED = 0.5           # a row has changed when it is this far (0 to 1) towards how it looks at the end


def pictures(stream, until, last=-1):
    """(number, when it was made, width, height, pixels) of each picture written to `stream` up to the time `until`"""
    while time.time() < until:
        try:
            with open(stream, "rb") as file:
                made = os.fstat(file.fileno()).st_mtime_ns / 1e9
                data = file.read()
        except FileNotFoundError:
            data = b""
        if len(data) > 16:
            width, height, number, _ = struct.unpack_from("<4I", data)
            if number != last:
                last = number
                yield number, made, width, height, data[16:]
        time.sleep(0.001)


def row_look(picture, rect):
    """The pixels' bytes of `rect` (the game's 640 x 448) in the picture"""
    _, _, width, height, pixels = picture
    x0, y0, x1, y1 = rect
    left, right = int(x0 / 640 * width), int(x1 / 640 * width)
    return b"".join(pixels[(y * width + left) * 4:(y * width + right) * 4]
                    for y in range(int(y0 / 448 * height), int(y1 / 448 * height)))


def apart(a, b):
    return sum(abs(x - y) for x, y in zip(a[::4], b[::4])) / max(1, len(a[::4]))


def title_rows(game):
    """The title menu's rows (rectangles), from the log's last list of targets; none while it is not up"""
    text = game.log.read_text(errors="replace")
    at = text.rfind("pointer: title menu")
    rows = []
    for line in text[at:].splitlines()[1:] if at >= 0 else []:
        found = re.search(r"target (-?\d+),(-?\d+)-(-?\d+),(-?\d+) cursor", line)
        if not found:
            break
        rows.append(tuple(int(n) for n in found.groups()))
    return rows


def to_title(game):
    end = time.time() + 100
    time.sleep(TITLE_AFTER)
    while time.time() < end:
        rows = title_rows(game)
        if rows:
            return rows
        game.key("Return", wait=3)
    sys.exit(f"the title menu did not come up: see {game.log}")


def measure(game, rows, moves, verbose):
    stream = game.folder / "stream"
    game.send(f"stream {stream} 1")
    centre = [((r[0] + r[2]) / 2 / 640, (r[1] + r[3]) / 2 / 448) for r in rows]
    game.send("mouse %f %f" % centre[0])
    time.sleep(1)
    answers, missed, here = [], 0, 0
    for _ in range(moves):
        there = 1 if here == 0 else 0
        time.sleep(random.uniform(0, 0.1))      # (no fixed place in the game's own steps)
        before = next(pictures(stream, time.time() + 1))
        moved = time.time()
        game.send("mouse %f %f" % centre[there])
        seen = [p for p in pictures(stream, moved + WATCH, before[0])]
        old, new = row_look(before, rows[there]), row_look(seen[-1], rows[there])
        change = apart(old, new)
        lit = [apart(old, row_look(p, rows[there])) > CHANGED * change for p in seen]
        if change <= 1:
            missed += 1
        else:
            steady = max((n + 1 for n, on in enumerate(lit) if not on), default=0)
            answers.append(tuple((seen[n][1] - moved) * 1000 for n in (lit.index(True), steady)))
            if verbose:
                print("row %d: %.0f ms, steady after %.0f ms" % (there, *answers[-1]))
        here = there
    game.send("stream")
    return answers, missed


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", choices=("file1", "file2"))
    parser.add_argument("--build", default=ROOT / "build", type=Path)
    parser.add_argument("--out", type=Path, help="the run's folder, kept (else a temporary one)")
    parser.add_argument("--moves", type=int, default=40)
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()
    random.seed(1)
    os.environ["BH_POINTER_LOG"] = "1"      # (the game's log lists each menu's rows)
    with tempfile.TemporaryDirectory() as scratch:
        folder = (args.out or Path(scratch) / "run").resolve()
        game = playtest.Game(args.game, folder, args.build, 240)
        try:
            to_title(game)
            time.sleep(1.5)
            answers, missed = measure(game, title_rows(game), args.moves, args.verbose)
            game.send("snap title")
            time.sleep(1)
        finally:
            game.quit()
    if not answers:
        sys.exit("no move changed the picture: nothing measured")
    print(f"{args.game}: {len(answers)} moves, {missed} not seen")
    for what, times in zip(("the highlight followed after", "and was steady after"), zip(*answers)):
        print(f"  {what} {statistics.median(times):.0f} ms (best {min(times):.0f}, worst {max(times):.0f})")


if __name__ == "__main__":
    main()
