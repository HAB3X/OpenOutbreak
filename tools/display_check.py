#!/usr/bin/env python3
"""Window pictures of the Display tab's picture settings, one game, headless (the runtime's hidden window and --control's `window`):
anti-aliasing (off, FXAA, SMAA), the picture's fit (fit, fill, stretch in a 16:9 window) and in-between frames (the frame between
two pictures at phases 0, 0.5 and 1 while the player walks).

    display_check.py GAME OUT_DIR [--gs metal|hardware] [--scene play|title]

GAME is file1 (the bar) or file2 (the zoo). The pictures are OUT_DIR/GAME/shots/NAME.png. The game runs muted through
slot.py's game slots when this script is run as `slot.py -k game -n 3 -- python3 tools/display_check.py ...`."""
import argparse
import shutil
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as S  # noqa: E402


# (the Difficulty screen after the character select is started with S)
KEYS = {"file1": [("E", 3), ("E", 4), ("E", 3), ("E", 3), ("E", 3), ("S", 10)],
        "file2": [("E", 4), ("E", 6), ("Right", 3), ("E", 4), ("E", 4), ("E", 4), ("E", 3), ("S", 10)]}


def to_play(run):
    """The title menu, the menus' keys once (a loaded machine takes minutes to load a scenario), then until play has begun"""
    S.to_title_menu(run)
    for key, wait in KEYS[run.game]:
        run.key(key, wait=wait)
    for _ in range(300):
        if S.TASKS[run.game]["game"] in S.tasks(run):
            break
        time.sleep(2)
    S.wait_for_play(run, timeout=420)


def window(run, name, wait=1.2):
    """A picture of the window, NAME.png in the run's shots folder"""
    target = run.folder / "shots" / f"{name}.png"
    target.unlink(missing_ok=True)
    run.send(f"window {name}")
    for _ in range(100):
        if target.exists():
            time.sleep(0.2)
            return
        time.sleep(0.1)
    raise RuntimeError(f"no window picture {name}")


def setting(run, name, value, wait=0.8):
    run.send(f"display {name} {value}")
    time.sleep(wait)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("out")
    ap.add_argument("--scene", choices=["play", "title"], default="play", help="in play (the bar or the zoo), or at the title menu: quick")
    ap.add_argument("--gs", choices=["metal", "hardware"], default="metal", help="the renderer: Metal's window or OpenGL's")
    args = ap.parse_args()
    folder = Path(args.out) / args.game
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "card").mkdir(parents=True)
    (folder / "shots").mkdir()
    # in-between frames on from the start (the run is headless: the test phase makes them show), the rest as shipped
    (folder / "card" / "graphics.txt").write_text("in_between = 1\nversion = 2\n")
    (folder / "card" / "options.txt").write_text("pause_in_background = 0\n")
    run = S.Run(args.game, folder, {}, ("--mute", "--gs", args.gs, "--ui", "999999:x"))
    try:
        if args.scene == "title":
            S.to_title_menu(run)
        else:
            to_play(run)
        time.sleep(3)
        # anti-aliasing at the PS2's own resolution (1x, where the edges show) and at the 4x the games draw at
        for scale in (1, 4):
            setting(run, "scale", scale, wait=2.0)
            for choice, name in ((0, "off"), (1, "fxaa"), (2, "smaa")):
                setting(run, "antialiasing", choice)
                window(run, f"aa{scale}x-{name}")
        setting(run, "antialiasing", 0)
        # the picture's fit (the games' picture is 16:9 here) in a 4:3 window and in a very wide one
        for size in ("1280 960", "1920 800"):
            run.send(f"size {size}")
            for choice, name in ((0, "fit"), (1, "fill"), (2, "stretch")):
                setting(run, "fit", choice)
                window(run, f"fit-{size.split()[1]}-{name}")
        setting(run, "fit", 0)
        run.send("size 1280 960")
        # in-between frames while the player walks: a picture, then the frame halfway to the next, then the next
        setting(run, "inbetween", 1)
        if args.scene == "play":
            run.send("stick 0 -1 6")
        time.sleep(1.0)
        run.send("phase -1")
        window(run, "between-1-before")
        run.send("phase 0.5")
        window(run, "between-2-halfway")
        run.send("phase 1")
        window(run, "between-3-after")
        run.send("phase -1")
    finally:
        run.quit()
    print(folder / "shots")


if __name__ == "__main__":
    main()
