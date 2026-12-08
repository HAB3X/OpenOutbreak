#!/usr/bin/env python3
"""Pictures of the game's own Display tab (the main menu's options, the native settings screen), one game, headless:
the title menu, then the keys given, a picture after each.

    display_tab_check.py GAME OUT_DIR KEY[,KEY...]

Each KEY is a key name (Down, E, Right...); the pictures are OUT_DIR/GAME/shots/step-N.png. Run it through slot.py's game slots."""
import shutil
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as S  # noqa: E402


def main():
    game, out, keys = sys.argv[1], Path(sys.argv[2]), sys.argv[3].split(",") if len(sys.argv) > 3 else []
    folder = out / game
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "card").mkdir(parents=True)
    (folder / "shots").mkdir()
    (folder / "card" / "options.txt").write_text("pause_in_background = 0\n")
    run = S.Run(game, folder, {}, ("--mute", "--ui", "999999:x"))
    try:
        S.to_title_menu(run)
        run.send("snap step-0")
        time.sleep(2)
        for n, key in enumerate(keys, 1):
            run.key(key, wait=1.2)
            run.send(f"snap step-{n}")
            time.sleep(1.5)
    finally:
        run.quit()
    print(folder / "shots")


if __name__ == "__main__":
    main()
