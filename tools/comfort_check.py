#!/usr/bin/env python3
"""Runs one game headless for a comfort feature's check: to a screen, a few keys, pictures at 4x.

    comfort_check.py GAME SCRIPT [--out DIR]

GAME is file1 or file2. SCRIPT is a python file that defines run(r, shot), r an ai_scenario.Run and shot(name) taking a picture
(DIR/NAME.png, at 4x). The game is muted, headless and closed at the end; its memory card and settings are in DIR/card (fresh each run
unless --keep is given)."""
import argparse
import os
import runpy
import shutil
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("script")
    ap.add_argument("--out", default=f"/private/tmp/claude-501/comfort/{os.getpid()}")
    ap.add_argument("--keep", action="store_true", help="keep the memory card and settings of an earlier run in --out")
    ap.add_argument("--on", action="append", default=[], help="a Comfort row set before the game starts: its name, or name=choice (On when none)")
    ap.add_argument("--args", default="", help="more options for the game")
    a = ap.parse_args()
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    if not a.keep:
        shutil.rmtree(out / "card", ignore_errors=True)
    (out / "card").mkdir(exist_ok=True)
    if a.on:
        with open(out / "card" / "options.txt", "a") as f:
            for name in a.on:
                name, _, label = name.partition("=")
                f.write(f"Comfort: {name} = {label or 'On'}\n")
    (out / "shots").mkdir(exist_ok=True)
    extra = ["--mute", "--scale", "4", *a.args.split()]
    r = ai_scenario.Run(a.game, out, {}, extra)

    def shot(name, wait=1.5):
        time.sleep(0.4)
        r.send(f"snap {name}.png")
        time.sleep(wait)
        for p in (out / "shots").glob(f"{name}.png"):
            print("picture", p, flush=True)

    try:
        runpy.run_path(a.script, init_globals={"r": r, "shot": shot, "ai": ai_scenario, "out": out, "game": a.game})
    finally:
        r.quit()


main()
