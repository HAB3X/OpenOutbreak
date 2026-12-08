#!/usr/bin/env python3
"""Checks the inventory size in play, headless, one game: puts items in a character's extra slots, opens the status screen
(START, Tab) and takes pictures of it, and prints the slots and the cells' count.

    inventory_check.py GAME --slots LABEL [--partner LABEL] [--fill N] [--out DIR] [--scale 4]

GAME    file1 (J's Bar, Kevin; partners Mark and Cindy) or file2 (the zoo gate)
LABEL   the Inventory rows' choice: "Game's own", 2, 3, 5, 6, 7 or 8
--fill  items put into the player's slots from the others' (default 0): the first four are the player's own, then the extras"""
import argparse
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_abilities as A  # noqa: E402
import ai_scenario as S  # noqa: E402

SCREEN = {"file1": 0x23BFBC, "file2": 0x24B22C}


def start(name, settings, folder, scale):
    import shutil
    folder = Path(folder)
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "card").mkdir(parents=True)
    (folder / "shots").mkdir()
    (folder / "card" / "options.txt").write_text("pause_in_background = 0\n" + "".join(f"{s}\n" for s in settings))
    log = folder / "ai.log"
    run = S.Run(name, folder, {"BH_AI_LOG": str(log)}, args=("--scale", str(scale)))
    (S.to_bar if name == "file1" else S.to_zoo)(run)
    return run, log


def slots(g, n):
    base = g.record(n) + g.L["pack"]
    return [g.u8(base + k) for k in range(9)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("--slots", default="Game's own")
    ap.add_argument("--partner", default="Game's own")
    ap.add_argument("--fill", type=int, default=0)
    ap.add_argument("--out", default="/private/tmp/claude-501/partner-ai/inventory")
    ap.add_argument("--scale", type=int, default=2)
    ap.add_argument("--keys", default="Right,Right,Right,Right,Down,Right", help="keys pressed on the status screen, a picture after each")
    ap.add_argument("--as-yoko", action="store_true", help="the player's kind byte set to Yoko's (6) once in play: how the game itself shows her extra cells")
    a = ap.parse_args()
    settings = [f"Difficulty: Your inventory slots = {a.slots}", f"Difficulty: Partner 1 inventory slots = {a.partner}",
                f"Difficulty: Partner 2 inventory slots = {a.partner}"]
    run, log = start(a.game, settings, a.out, a.scale)
    g = A.Game(a.game, run)
    try:
        S.wait_game(log, 4)
        print("player's slots at the start:", slots(g, 0))
        if a.as_yoko:
            g.poke(g.record(0) + (0xB98 if a.game == "file1" else 0xBB0), 6, 1)
        # items from the partners put into the player's extra slots (a duplicate is fine for what is drawn)
        donors = [i for n in (1, 2) for i in slots(g, n)[:4] + slots(g, n)[5:] if i]
        base = g.record(0) + g.L["pack"]
        for k in range(a.fill):
            if k < len(donors):
                g.poke(base + 5 + k, donors[k], 1)
        print("player's slots after filling:", slots(g, 0))
        run.send("snap play")
        time.sleep(1.5)
        run.key("Tab", 0.3, wait=1.5)
        run.send("snap status0")
        time.sleep(1.5)
        ui = g.u32(SCREEN[a.game])
        print("status screen records at", hex(ui), "cells for the player:", g.u8(ui + 0x3109), "partner 1:", g.u8(ui + 0x310A))
        for step, key in enumerate(a.keys.split(",")):
            run.key(key, 0.2, wait=0.8)
            run.send(f"snap status{step + 1}")
            time.sleep(1.2)
        run.key("Tab", 0.3, wait=1.0)
    finally:
        run.quit()


if __name__ == "__main__":
    main()
