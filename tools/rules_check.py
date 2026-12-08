#!/usr/bin/env python3
"""Plays a scenario headless with the Custom level and the scenario rules, and keeps what the game's own log says.

    rules_check.py GAME OUT_DIR [--options FILE] [--seconds S] [--snap NAME ...] [--keys KEY:WAIT ...]

GAME      file1 (J's Bar, Kevin) or file2 (the zoo, the first character): the same menus as tools/ai_scenario.py's
OUT_DIR   the run's folder (card, settings, pictures, game.log); BH_RULES_LOG=1 makes the rules' hooks write what they did
--options a file of settings lines as options.txt has them ("Difficulty: Enemy health = 200%"), put in the settings folder
--seconds how long to play after the scenario starts (default 20)
--snap    a picture taken that many seconds into play (4x: --scale is the runtime's own)
--keys    keys pressed in play after the first seconds (KEY:SECONDS held), for walking to a room

The menus: the difficulty box has Easy, Normal, Hard, Very Hard and Custom; Down three times from Normal is Custom, Enter opens
its settings, S plays with them (START). Exit status 0 when the scenario started."""
import argparse
import os
import shutil
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario as ai  # noqa: E402

# The keys of tools/ai_scenario.py's to_bar and to_zoo up to the difficulty box, then Custom and START
BAR = [("E", 3), ("E", 4), ("E", 3), ("E", 3)]
ZOO = [("E", 4), ("E", 6), ("Right", 3), ("E", 4), ("E", 4), ("E", 4), ("E", 3)]
CUSTOM = [("Down", 1), ("Down", 1), ("Down", 1), ("E", 3), ("S", 8)]
# (File 2's difficulty cursor starts on Easy: one more Down)
CUSTOM2 = [("Down", 1)] + CUSTOM


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("out")
    ap.add_argument("--options")
    ap.add_argument("--seconds", type=float, default=20)
    ap.add_argument("--snap", type=float, action="append", default=[])
    ap.add_argument("--keys", action="append", default=[])
    ap.add_argument("--page", type=int, default=0, help="stop on the Custom settings page and take this many pictures of it, a page apart")
    ap.add_argument("--sets", action="store_true", help="on the Custom page: change a row, save it as a rule set through the name box, change it again, put the set back")
    ap.add_argument("--normal", action="store_true", help="the game's own Normal, not Custom (to compare)")
    a = ap.parse_args()
    out = Path(a.out)
    shutil.rmtree(out, ignore_errors=True)
    (out / "card").mkdir(parents=True)
    (out / "shots").mkdir()
    options = "pause_in_background = 0\n"
    if a.options:
        options += Path(a.options).read_text()
    (out / "card" / "options.txt").write_text(options)
    run = ai.Run(a.game, out, {"BH_RULES_LOG": "1"}, ("--mute",))
    try:
        keys = (BAR if a.game == "file1" else ZOO) + ([("E", 10)] if a.normal else CUSTOM if a.game == "file1" else CUSTOM2)
        if a.sets:
            ai.to_title_menu(run)
            for key, wait in (BAR if a.game == "file1" else ZOO) + (CUSTOM if a.game == "file1" else CUSTOM2)[:-1]:
                run.key(key, wait=wait)
            def snap(name):
                time.sleep(1.5)
                run.send(f"snap {name}")
                time.sleep(2)
            snap("sets0-page")
            for _ in range(5):                      # down to Enemy health, one step up in its bar
                run.key("Down", wait=0.3)
            run.key("Right", wait=0.5)
            for _ in range(5):                      # up to the Rule set row, down two to Save: Right asks for the name
                run.key("Up", wait=0.3)
            run.key("Down", wait=0.3)
            run.key("Right", wait=1)
            snap("sets1-name-box")
            for _ in range(3):                      # up to the first row of letters, the second letter
                run.key("Up", wait=0.3)
            run.send("tap circle")
            time.sleep(1)
            for _ in range(3):                      # back down to OK
                run.key("Down", wait=0.3)
            snap("sets2-typed")
            run.send("tap circle")                   # OK
            time.sleep(1.5)
            snap("sets3-saved")
            for _ in range(4):                      # down to Enemy health again
                run.key("Down", wait=0.3)
            run.key("Right", wait=0.5)               # change the row again: the set no longer matches
            snap("sets4-changed")
            for _ in range(5):                      # up to the Rule set row
                run.key("Up", wait=0.3)
            run.key("Right", wait=0.8)               # the set comes back
            snap("sets5-restored")
            print(f"ok: {out}/shots")
            return
        if a.page:
            # The Difficulty screen's Custom page: through the menus to Custom and Enter, pictures, a page down between them
            ai.to_title_menu(run)
            for n, (key, wait) in enumerate((BAR if a.game == "file1" else ZOO) + (CUSTOM if a.game == "file1" else CUSTOM2)[:-1]):
                run.key(key, wait=wait)
                run.send(f"snap key{n:02d}{key}")
                time.sleep(1)
            for n in range(a.page):
                time.sleep(1.5)
                run.send(f"snap page{n}")
                time.sleep(1.5)
                run.key("PageDown", wait=1)
            print(f"ok: {out}/shots")
            return
        ai.through_menus(run, keys)
        start = time.time()
        shots = sorted(a.snap)
        for k in a.keys:
            key, hold = k.split(":")
            run.key(key, float(hold))
        while time.time() - start < a.seconds:
            if shots and time.time() - start >= shots[0]:
                run.send(f"snap t{int(shots.pop(0))}")
            time.sleep(0.5)
    finally:
        run.quit()
    print(f"ok: {out}/game.log")


if __name__ == "__main__":
    main()
