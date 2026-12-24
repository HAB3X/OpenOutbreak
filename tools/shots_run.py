#!/usr/bin/env python3
"""Throwaway picture driver: shots_run.py GAME OUT STEPS [--option "Tab: Name = Label"]... [--graphics "k = v;..."] [--window WxH]

STEPS: lines (or ';' separated, or @FILE), each one of
  title | bar | zoo           boot to the title menu / into J's Bar / into the zoo
  key NAME [WAIT]             a key press (NAME*N repeats N times), then a wait (default 1.0)
  snap NAME [WAIT]            the game's frame as NAME.png, waited for
  window NAME                 the window's picture (aspect, HUD placement)
  raw COMMAND                 a control command (display aspect 2 ...)
  wait SECONDS
  hold NAME SECONDS           key held
"""
import argparse
import shutil
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario as sc  # noqa: E402


def snap(run, name, kind="snap", settle=0.6):
    target = run.folder / "shots" / f"{name}.png"
    target.unlink(missing_ok=True)
    time.sleep(settle)
    run.send(f"{kind} {name}")
    for _ in range(300):
        if target.exists():
            time.sleep(0.4)
            return
        time.sleep(0.2)
    print("NO PICTURE", name, flush=True)


def region(path):
    import numpy as np
    from PIL import Image
    return np.asarray(Image.open(path).convert("L").crop((760, 380, 1700, 1450))).astype(int)


def walk(run, prefix, tabs, step=6, cap=18, entry="Right", leave="Backspace", first=0):
    """From the tab list with the cursor on the first tab: for each tab a picture of the list, then the rows, scrolled STEP rows
    at a time until the rows stop changing; a window picture of each view that scrolled (the GS frame says which); then back to the
    list and down to the next tab"""
    import numpy as np
    shots = run.folder / "shots"
    for i, tab in enumerate(tabs):
        base = f"{prefix}-{first + i + 1:02d}-{tab.lower()}"
        kept = 0

        def keep():
            nonlocal kept
            kept += 1
            snap(run, f"{base}-{kept}", "window", 0.3)

        keep()
        run.key(entry, wait=0.8)
        keep()
        snap(run, "tmp-last")
        last_kept = region(shots / "tmp-last.png")
        previous = last_kept
        for n in range(3, cap + 3):
            for attempt in range(3):  # a press made during a transition is lost on a loaded machine: three tries before the end
                for _ in range(step):
                    run.key("Down", wait=0.0)
                snap(run, "tmp-now")
                now = region(shots / "tmp-now.png")
                if int((abs(now - previous) > 70).sum()) > 0:
                    break
            else:
                break
            previous = now
            if int((abs(now - last_kept) > 70).sum()) > 20000:
                keep()
                last_kept = now
        run.key(leave, wait=0.8)
        run.key("Down", wait=0.8)
    for f in shots.glob("tmp-*.png"):
        f.unlink()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("out")
    ap.add_argument("steps")
    ap.add_argument("--option", action="append", default=[])
    ap.add_argument("--graphics", default="")
    ap.add_argument("--window", default="")
    ap.add_argument("--keep", action="store_true")
    a = ap.parse_args()
    out = Path(a.out).resolve()
    shutil.rmtree(out, ignore_errors=True)
    (out / "card").mkdir(parents=True)
    (out / "shots").mkdir()
    (out / "card" / "options.txt").write_text("\n".join(["pause_in_background = 0", *a.option]) + "\n")
    if a.graphics:
        (out / "card" / "graphics.txt").write_text(a.graphics.replace(";", "\n") + "\nversion = 2\n")
    env = {"PS2_HIDDEN_WINDOW": a.window} if a.window else {}
    text = Path(a.steps[1:]).read_text() if a.steps.startswith("@") else a.steps.replace(";", "\n")
    run = sc.Run(a.game, out, env, ("--mute", "--scale", "4", "--ui", "999999:x"))
    try:
        for line in text.splitlines():
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            w = line.split()
            op = w[0]
            if op == "title":
                sc.to_title_menu(run)
            elif op == "bar":
                sc.to_bar(run)
            elif op == "zoo":
                sc.to_zoo(run)
            elif op == "key":
                name, n = (w[1].split("*") + ["1"])[:2]
                wait = float(w[2]) if len(w) > 2 else 1.0
                for _ in range(int(n)):
                    run.key(name, wait=wait - 0.35 if wait > 0.35 else 0)
            elif op == "hold":
                run.key(w[1], hold=float(w[2]), wait=0.5)
            elif op == "snap":
                snap(run, w[1])
            elif op == "window":
                snap(run, w[1], "window", 1.5)
            elif op == "equip":
                # the pistol sits in the status screen's weapon slot: START opens the screen, Down x3 and circle twice take it
                run.send("key Tab 0.3")
                time.sleep(2.0)
                for k in ["Down", "Down", "Down", "E", "E"]:
                    run.send(f"key {k} 0.25")
                    time.sleep(1.0)
                for _ in range(6):
                    if sc.in_play(run):
                        break
                    run.send("key Tab 0.3")
                    time.sleep(2.0)
            elif op == "walk":
                walk(run, w[1], w[2].split(","), first=int(w[3]) if len(w) > 3 else 0)
            elif op == "raw":
                run.send(" ".join(w[1:]))
                time.sleep(1.0)
            elif op == "wait":
                time.sleep(float(w[1]))
            else:
                print("unknown step", line)
    finally:
        run.quit()
    from PIL import Image
    for f in sorted((out / "shots").glob("*.png")):
        Image.open(f).convert("RGB").save(f, optimize=True)
    print("pictures:", out / "shots", flush=True)


main()
