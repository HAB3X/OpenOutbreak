#!/usr/bin/env python3
"""Plays a game headless and muted into play (File 1's J's Bar, File 2's zoo) with the camera set as asked, and lets a
script of steps drive it: pictures (4x, the game's frame), stick and mouse motion, key presses, memory reads and writes.

    camera_check.py GAME VIEW OUT STEPS [--option "Tab: Name = Label"]...

GAME   file1 | file2
VIEW   Original | Modern | "First person"
OUT    the folder for the run (card, settings, log, pictures)
STEPS  a semicolon-separated script, each step one of:
         snap NAME            the game's frame as NAME.png (the run's shots folder)
         wait SECONDS
         raw COMMAND          a control command sent without waiting for it (raw key X 3: held while the next steps run)
         key NAME HOLD        a key held (E: cross, Escape: start ...)
         stick X Y HOLD       the left stick (-1..1, +y up)
         move DX DY           the mouse's motion
         down NAME / up NAME  a pad button or key held and let go
         peek HEX [N]         N words of guest memory, printed
         pokef HEX VALUE      a float written
Run it through the game slot: python3 ~/Developer/outbreak-decomp/scratch-search/slot.py -k game -n 3 -- python3 tools/camera_check.py ...
"""
import argparse
import json
import os
import shutil
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario as sc  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("view")
    ap.add_argument("out")
    ap.add_argument("steps", help="the steps, or @FILE to read them from a file (one step a line, # for comments)")
    ap.add_argument("--option", action="append", default=[])
    ap.add_argument("--keep", action="store_true", help="leave the run's folder when done")
    ap.add_argument("--arg", action="append", default=[], help="an argument for the game (--arg=--ui --arg=\"20:settings,shot\")")
    ap.add_argument("--title", action="store_true", help="stop at the title menu instead of going into play")
    args = ap.parse_args()

    out = Path(args.out).resolve()
    shutil.rmtree(out, ignore_errors=True)
    (out / "card").mkdir(parents=True)
    (out / "shots").mkdir()
    options = ["pause_in_background = 0", f"Camera: View = {args.view}", *args.option]
    (out / "card" / "options.txt").write_text("\n".join(options) + "\n")
    run = sc.Run(args.game, out, {}, ["--mute", "--scale", "4", *args.arg])
    try:
        if args.title:
            sc.to_title_menu(run)
        else:
            (sc.to_bar if args.game == "file1" else sc.to_zoo)(run)
        time.sleep(2)
        text = Path(args.steps[1:]).read_text() if args.steps.startswith("@") else args.steps
        text = ";".join(l.split("#")[0] for l in text.splitlines()) if args.steps.startswith("@") else text
        for step in [s.strip() for s in text.split(";") if s.strip()]:
            word = step.split()
            if word[0] == "wait":
                time.sleep(float(word[1]))
            elif word[0] == "key":
                run.key(word[1], float(word[2]) if len(word) > 2 else 0.3)
            elif word[0] == "raw":  # sent as it is, not waited for (a key held while later steps run)
                run.send(" ".join(word[1:]))
                time.sleep(0.4)
            elif word[0] == "peek":
                values = run.peek(int(word[1], 16), int(word[2]) if len(word) > 2 else 1)
                print(step, "->", " ".join(f"{v:08x}" for v in values))
            elif word[0] == "snap":
                run.send(f"snap {word[1]}")
                time.sleep(1.2)
            else:
                run.send(step)
                time.sleep(0.4)
    finally:
        run.quit()
    shots = sorted((out / "shots").glob("*.png")) if (out / "shots").exists() else []
    print("pictures:", *[str(s) for s in shots][-12:], sep="\n  ")
    if not args.keep:
        pass


if __name__ == "__main__":
    main()
