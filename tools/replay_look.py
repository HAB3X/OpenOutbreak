#!/usr/bin/env python3
"""Runs a replay script headless and muted, in lockstep, and saves pictures of the screen at chosen blanks, with a contact sheet,
to see where a script's presses have taken the game (a menu, a room, a fight).

    replay_look.py GAME SCRIPT --at BLANK[,BLANK...] | --every BLANKS [--blanks N] [--build DIR] [--out DIR] [--cols N] [--env K=V ...]

GAME is file1 or file2. Pictures are named by the blank (b09500.png); sheet.png has them all with the blank written on each.
The run's counts of the converted functions' calls are in OUT/GAME-SCRIPT/ported.txt.
Runs under the shared game slot (slot.py -k game -n 3) unless REPLAY_SLOT_HELD is set.
"""
import argparse
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import replay_run  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FPS = 59.94


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=("file1", "file2"))
    ap.add_argument("script")
    ap.add_argument("--at", default="", help="blanks to take a picture at, comma separated")
    ap.add_argument("--every", type=int, default=0, help="a picture every this many blanks")
    ap.add_argument("--blanks", type=int, default=0, help="how long to run (default: the last picture)")
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    ap.add_argument("--out", default="/private/tmp/claude-501/decomp4/look")
    ap.add_argument("--cols", type=int, default=4)
    ap.add_argument("--env", nargs="*", default=[], help="K=V environment settings for the run")
    ap.add_argument("--mode", default="recompiled", help="PS2_PORTED_MODE (default recompiled: ported.txt then counts every converted "
                    "function's calls, which tools/hooked_report.py reads)")
    args = ap.parse_args()
    blanks = [int(b) for b in args.at.split(",") if b]
    last = args.blanks or (max(blanks) if blanks else 0)
    if args.every:
        blanks += list(range(args.every, last + 1, args.every))
    if not blanks:
        sys.exit("--at or --every")
    last = args.blanks or max(blanks)
    out = os.path.join(args.out, f"{args.game}-{os.path.splitext(os.path.basename(args.script))[0]}")
    os.makedirs(os.path.join(out, "settings"), exist_ok=True)
    pics = os.path.join(out, "shots")
    os.makedirs(pics, exist_ok=True)
    for f in os.listdir(pics):
        os.remove(os.path.join(pics, f))
    # a picture is taken at the first blank at or after its time; the times are a little early so a blank's own picture is it
    seconds = ",".join(f"{(b - 0.5) / FPS:.4f}" for b in sorted(set(blanks)))
    command = [os.path.join(args.build, f"biohazard-{args.game}"), "--disc", replay_run.DISCS[args.game], "--headless", "--mute",
               "--scale", "1", "--settings", os.path.join(out, "settings"), "--memcards", os.path.join(out, "cards"),
               "--replay", args.script, "--run-vblanks", str(last), "--snapshots", pics, "--snapshot-at", seconds]
    if os.path.exists(replay_run.SLOT) and not os.environ.get("REPLAY_SLOT_HELD"):
        command = [sys.executable, replay_run.SLOT, "-k", "game", "-n", "3", "--"] + command
    env = dict(os.environ, PS2_PORTED_MODE=args.mode, **replay_run.script_env(args.script), PS2_PORTED_REPORT=os.path.join(out, "ported.txt"),
               **dict(e.split("=", 1) for e in args.env))
    with open(os.path.join(out, "log.txt"), "w") as log:
        result = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, env=env)
    names = sorted(f for f in os.listdir(pics) if f.endswith(".png"))
    print(f"exit {result.returncode}, {len(names)} pictures in {pics}")
    # rename by blank
    from PIL import Image, ImageDraw
    images = []
    for n, b in zip(names, sorted(set(blanks))):
        new = os.path.join(pics, f"b{b:05d}.png")
        os.rename(os.path.join(pics, n), new)
        images.append((b, Image.open(new).convert("RGB")))
    if images:
        w, h = images[0][1].size
        w2, h2 = w // 2, h // 2
        rows = (len(images) + args.cols - 1) // args.cols
        sheet = Image.new("RGB", (w2 * args.cols, h2 * rows))
        for i, (b, img) in enumerate(images):
            small = img.resize((w2, h2))
            ImageDraw.Draw(small).text((4, 4), str(b), fill=(255, 255, 0))
            sheet.paste(small, ((i % args.cols) * w2, (i // args.cols) * h2))
        sheet.save(os.path.join(out, "sheet.png"))
        print(os.path.join(out, "sheet.png"))
    return result.returncode


if __name__ == "__main__":
    sys.exit(main())
