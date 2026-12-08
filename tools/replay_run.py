#!/usr/bin/env python3
"""Runs a game through a scripted input sequence, more than once, and says whether the runs are the same.

    replay_run.py GAME --script FILE [--runs 2] [--blanks N] [--hash-every 60] [--build DIR] [--out DIR]

GAME is file1 or file2. Each run is headless and muted, with the pad driven by vertical blank (the script's lines: "BLANK press
BUTTONS HOLD", "BLANK stick LX LY RX RY HOLD": src of the runtime's replay.cpp), a fresh settings folder, and the game's memory
hashed (every megabyte of main memory every --hash-every blanks, plus the game's small regions at every blank). Compares the
runs' hash files and prints the first blank and region where two differ, or that they were the same over N blanks.
"""
import argparse
import json
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DISCS = {"file1": os.environ.get("FILE1_DISC", os.path.expanduser("~/Downloads/Bio Hazard Outbreak - File 1.iso")),
         "file2": os.environ.get("FILE2_DISC", os.path.expanduser(
             "~/Downloads/Biohazard Outbreak File 2 original/Biohazard - Outbreak - File 2 (Japan).iso"))}
# Small regions hashed at every blank: the game's frame counter, the camera block and the first character's record
REGIONS = {"file1": "frames=23BA98:4,camera=306320:70", "file2": "frames=24ACA0:4,camera=313530:70"}


def run_once(args, number):
    out = os.path.join(args.out, f"{args.game}-run{number}")
    os.makedirs(os.path.join(out, "settings"), exist_ok=True)
    hashes = os.path.join(out, "hashes.txt")
    command = [os.path.join(args.build, f"biohazard-{args.game}"), "--disc", DISCS[args.game], "--headless", "--mute", "--scale", "1",
               "--settings", os.path.join(out, "settings"), "--memcards", os.path.join(out, "cards"), "--replay", args.script,
               "--hash", REGIONS[args.game], "--hash-all", str(args.hash_every), "--hash-file", hashes,
               "--run-vblanks", str(args.blanks)]
    slot = os.path.expanduser("~/Developer/outbreak-decomp/scratch-search/slot.py")
    if os.path.exists(slot):
        command = [sys.executable, slot, "--"] + command
    with open(os.path.join(out, "log.txt"), "w") as log:
        result = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, env=dict(os.environ, PS2_PORTED_MODE=args.mode))
    return hashes, result.returncode


def load(path):
    rows = {}
    order = []
    for line in open(path):
        blank, name, value = line.split()
        key = (int(blank), name)
        rows[key] = value
        order.append(key)
    return rows, order


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("--script", required=True)
    ap.add_argument("--runs", type=int, default=2)
    ap.add_argument("--blanks", type=int, default=3600)
    ap.add_argument("--hash-every", type=int, default=60)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "replay"))
    ap.add_argument("--mode", default="", help="PS2_PORTED_MODE for the runs (recompiled, verify)")
    args = ap.parse_args()
    files = []
    for n in range(1, args.runs + 1):
        path, code = run_once(args, n)
        if code != 0 or not os.path.exists(path):
            sys.exit(f"run {n} failed (exit {code}); see {os.path.dirname(path)}/log.txt")
        files.append(path)
    base, order = load(files[0])
    report = {"game": args.game, "runs": args.runs, "blanks": args.blanks, "lines": len(order), "identical": True, "first": None}
    for path in files[1:]:
        other, _ = load(path)
        for key in order:
            if other.get(key) != base[key]:
                report["identical"] = False
                if report["first"] is None or key < tuple(report["first"][:2]):
                    report["first"] = [key[0], key[1], base[key], other.get(key)]
                break
    print(json.dumps(report))
    if report["identical"]:
        print(f"{args.game}: the {args.runs} runs are the same over {args.blanks} blanks ({len(order)} hashes each)")
    else:
        print(f"{args.game}: the runs DIFFER; the first difference is at blank {report['first'][0]}, region {report['first'][1]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
