#!/usr/bin/env python3
"""Pictures of the Audio tab (the game's own native settings screen, opened from the title menu's OPTIONS), headless and muted:

    sound_pictures.py GAME OUT_DIR [--downs N] [--tabs N]

Boots GAME to its title menu, presses Down --downs times to OPTIONS (the fifth row) and Return, takes a snapshot, then presses Right
--tabs times with a snapshot at each tab, then Down --rows times with one at each row, all at 4x. The picture's name has the game and the step; look at them, they're for the owner's review."""
import argparse
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as S  # noqa: E402


def snap(run, name):
    """A picture NAME.png in the run's shots folder, waited for"""
    target = run.folder / "shots" / f"{name}.png"
    target.unlink(missing_ok=True)
    run.send(f"snap {name}")
    for _ in range(300):
        if target.exists():
            time.sleep(0.3)
            return
        time.sleep(0.2)
    raise RuntimeError(f"no picture {name}")


def main():
    p = argparse.ArgumentParser()
    p.add_argument("game", choices=["file1", "file2"])
    p.add_argument("out", type=Path)
    p.add_argument("--downs", type=int, default=4)
    p.add_argument("--tabs", type=int, default=0)
    p.add_argument("--rows", type=int, default=0, help="presses of Down inside the tab")
    p.add_argument("--steps", default="", help="keys pressed after OPTIONS opens, comma separated, a picture after each")
    p.add_argument("--settings", default="", help="lines for options.txt")
    a = p.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    (a.out / "card").mkdir(exist_ok=True)
    (a.out / "card" / "options.txt").write_text(a.settings.replace("|", "\n") + "\n")
    (a.out / "shots").mkdir(exist_ok=True)  # the runtime does not make the folder: without it `snap` writes nothing
    run = S.Run(a.game, a.out, {}, ["--mute", "--scale", "4"])
    try:
        S.to_title_menu(run)
        for _ in range(a.downs):
            run.key("Down", wait=0.5)
        run.key("E", wait=4)       # the game's OPTIONS list
        run.key("E", wait=5)       # its first row, CONTROLLER SETTINGS: with the keyboard in use it opens the native settings screen
        for tab in range(a.tabs + 1):
            if tab:
                run.key("Right", wait=1.0)
            snap(run, f"{a.game}-tab{tab}")
        for row in range(a.rows):
            run.key("Down", wait=0.6)
            snap(run, f"{a.game}-row{row + 1}")
    finally:
        run.quit()
    print("pictures in", a.out / "shots")


main()
