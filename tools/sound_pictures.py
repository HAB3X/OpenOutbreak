#!/usr/bin/env python3
"""Pictures of the Audio tab (the game's own native settings screen, opened from the title menu's OPTIONS), headless and muted:

    sound_pictures.py GAME OUT_DIR [--downs N] [--tabs N]

Boots GAME to its title menu, presses Down --downs times to OPTIONS and Return, then Right --tabs times to the Audio tab and takes
a snapshot at 4x. The picture's name has the game and the step; look at them, they're for the owner's review."""
import argparse
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as S  # noqa: E402


def main():
    p = argparse.ArgumentParser()
    p.add_argument("game", choices=["file1", "file2"])
    p.add_argument("out", type=Path)
    p.add_argument("--downs", type=int, default=2)
    p.add_argument("--tabs", type=int, default=0)
    p.add_argument("--rows", type=int, default=0, help="presses of Down inside the tab")
    p.add_argument("--settings", default="", help="lines for options.txt")
    a = p.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    (a.out / "card").mkdir(exist_ok=True)
    (a.out / "card" / "options.txt").write_text(a.settings.replace("|", "\n") + "\n")
    run = S.Run(a.game, a.out, {}, ["--mute", "--scale", "4"])
    try:
        S.to_title_menu(run)
        for _ in range(a.downs):
            run.key("Down", wait=0.5)
        run.key("E", wait=2)
        for _ in range(a.tabs):
            run.key("Right", wait=0.6)
        for _ in range(a.rows):
            run.key("Down", wait=0.4)
        time.sleep(1)
        run.send(f"snap {a.game}-audio")
        time.sleep(3)
    finally:
        run.quit()
    print("pictures in", a.out / "shots")


main()
