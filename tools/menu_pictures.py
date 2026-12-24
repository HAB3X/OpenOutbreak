#!/usr/bin/env python3
"""Pictures of the game's menus, headless: from the title menu, the keys (name or name:seconds), a picture after each.

    menu_pictures.py GAME --keys Down,Down,E,Down --out DIR [--scale 4] [--set "Tab: Name = Label" ...]

The keys are the runtime's key names (E confirms, Escape backs out, Left and Right change a row), each optionally KEY:SECONDS to wait
after it. A key ending in ! takes a picture after it (DIR/shots/NN_KEY.png); without --pictures-only every key does."""
import argparse
import shutil
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as S  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", choices=["file1", "file2", "file3"])
    ap.add_argument("--patch", action="append", default=[], help="a runtime patch laid after the English one (File 3's data)")
    ap.add_argument("--keys", default="")
    ap.add_argument("--out", required=True)
    ap.add_argument("--scale", type=int, default=2)
    ap.add_argument("--set", action="append", default=[])
    ap.add_argument("--pictures-only", action="store_true", help="a picture only after the keys ending in !")
    a = ap.parse_args()
    folder = Path(a.out)
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "card").mkdir(parents=True)
    (folder / "shots").mkdir()
    (folder / "card" / "options.txt").write_text("pause_in_background = 0\n" + "".join(f"{s}\n" for s in a.set))
    run = S.Run(a.game, folder, {}, args=("--scale", str(a.scale), *[x for p in a.patch for x in ("--patch", p)]))
    try:
        S.to_title_menu(run)
        run.send("snap 00_title")
        time.sleep(1.5)
        for n, step in enumerate(k for k in a.keys.split(",") if k):
            shoot = step.endswith("!")
            key, _, wait = step.rstrip("!").partition(":")
            run.key(key, 0.2, wait=float(wait or 1.0))
            if shoot or not a.pictures_only:
                run.send(f"snap {n + 1:02d}_{key}")
                time.sleep(1.5)
    finally:
        run.quit()


if __name__ == "__main__":
    main()
