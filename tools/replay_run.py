#!/usr/bin/env python3
"""Runs a game through a scripted input sequence, more than once, and says whether the runs are the same.

    replay_run.py GAME --script FILE [--runs 2] [--blanks N] [--hash-every 60] [--build DIR] [--out DIR]
                  [--mode MODE] [--vs-mode MODE] [--tag NAME] [--ported-report]

GAME is file1 or file2. Each run is headless and muted, in lockstep (the runtime's ReplayLockstep: the game's time is its vertical
blanks and the hardware's events, not the host's clock), with the pad driven by vertical blank (the script's lines: "BLANK press
BUTTONS HOLD", "BLANK stick LX LY RX RY HOLD": the runtime's replay.cpp), a fresh settings folder, and the game's memory hashed
(every megabyte of main memory every --hash-every blanks, plus the game's small regions at every blank). Compares the runs' hash
files and prints the first blank and region where two differ, or that they were the same over N blanks.

--mode is PS2_PORTED_MODE for the runs ("" the ported source, recompiled, verify); --vs-mode adds one more run in another mode,
compared with the first (the ported source against the recompiled code: they must leave the game the same). --ported-report
writes each run's counts of the ported functions it called (PS2_PORTED_REPORT) beside its hashes. A run's "forced" is how many
blanks the lockstep timer had to make without every thread waiting: any means the run is not guaranteed repeatable.
Each run waits for the shared game slot (~/Developer/outbreak-decomp/scratch-search/slot.py); run the whole tool inside one
`slot.py -k game -n 3 --` and set REPLAY_SLOT_HELD=1 to hold the slot for all its runs.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DISCS = {"file1": os.environ.get("FILE1_DISC", os.path.expanduser("~/Downloads/Bio Hazard Outbreak - File 1.iso")),
         "file2": os.environ.get("FILE2_DISC", os.path.expanduser(
             "~/Downloads/Biohazard Outbreak File 2 original/Biohazard - Outbreak - File 2 (Japan).iso"))}
# Small regions hashed at every blank: the game's frame counter, the camera block and the first character's record
REGIONS = {"file1": "frames=23BA98:4,camera=306320:70", "file2": "frames=24ACA0:4,camera=313530:70"}
SLOT = os.path.expanduser("~/Developer/outbreak-decomp/scratch-search/slot.py")


def fresh_run_folder(out):
    """A run starts from nothing: no settings and no memory card left by an earlier run of the same name (a card the script formatted and
    saved to would make the next run's menus take another path)."""
    for part in ("settings", "cards"):
        shutil.rmtree(os.path.join(out, part), ignore_errors=True)
    os.makedirs(os.path.join(out, "settings"), exist_ok=True)


def script_env(path):
    """The environment settings a script asks for: lines `# env: NAME=VALUE` (testing switches such as BH_NATIVE_SETTINGS_OFF=1, which
    shows the game's own options screens instead of the port's)."""
    found = {}
    for line in open(path):
        if line.startswith("# env:"):
            for item in line[6:].split():
                name, _, value = item.partition("=")
                found[name] = value
    return found


def run_once(args, name, mode):
    out = os.path.join(args.out, f"{args.game}-{name}")
    fresh_run_folder(out)
    hashes = os.path.join(out, "hashes.txt")
    command = [os.path.join(args.build, f"biohazard-{args.game}"), "--disc", DISCS[args.game], "--headless", "--mute", "--scale", "1",
               "--settings", os.path.join(out, "settings"), "--memcards", os.path.join(out, "cards"), "--replay", args.script,
               "--hash", REGIONS[args.game], "--hash-all", str(args.hash_every), "--hash-file", hashes,
               "--run-vblanks", str(args.blanks)]
    if os.path.exists(SLOT) and not os.environ.get("REPLAY_SLOT_HELD"):
        command = [sys.executable, SLOT, "-k", "game", "-n", "3", "--"] + command
    env = dict(os.environ, PS2_PORTED_MODE=mode, **script_env(args.script))
    if args.ported_report:
        env["PS2_PORTED_REPORT"] = os.path.join(out, "ported.txt")
    log_path = os.path.join(out, "log.txt")
    with open(log_path, "w") as log:
        result = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, env=env)
    log_text = open(log_path, errors="replace").read()
    forced = re.search(r"lockstep, (\d+) blanks made without", log_text)
    return {"name": name, "mode": mode or "ported", "hashes": hashes, "exit": result.returncode, "log": log_path,
            "forced": int(forced.group(1)) if forced else None}


def load(path):
    rows = {}
    order = []
    for line in open(path):
        blank, name, value = line.split()
        key = (int(blank), name)
        rows[key] = value
        order.append(key)
    return rows, order


def compare(base_file, other_file, limit=None, ignore=()):
    """The first (blank, region, base value, other value) where two hash files differ, or None. A run stops a few blanks after its
    last asked-for one (the stop is made on another thread), so with `limit` the blanks after it are not compared; `ignore` names
    regions left out."""
    base, order = load(base_file)
    other, _ = load(other_file)
    for key in order:
        if limit is not None and key[0] > limit:
            break
        if key[1] in ignore:
            continue
        if other.get(key) != base[key]:
            return [key[0], key[1], base[key], other.get(key)]
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("--script", required=True)
    ap.add_argument("--runs", type=int, default=2)
    ap.add_argument("--blanks", type=int, default=3600)
    ap.add_argument("--hash-every", type=int, default=60)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "replay"))
    ap.add_argument("--mode", default="", help="PS2_PORTED_MODE for the runs (recompiled, verify; empty is the ported source)")
    ap.add_argument("--vs-mode", default=None, help="one more run in this mode, compared with the first")
    ap.add_argument("--tag", default="", help="a name put in front of the run folders (two sets of runs side by side)")
    ap.add_argument("--ported-report", action="store_true")
    args = ap.parse_args()
    runs = []
    for n in range(1, args.runs + 1):
        runs.append(run_once(args, f"{args.tag}run{n}", args.mode))
    if args.vs_mode is not None:
        runs.append(run_once(args, f"{args.tag}vs-{args.vs_mode or 'ported'}", args.vs_mode))
    for r in runs:
        if r["exit"] != 0 or not os.path.exists(r["hashes"]):
            sys.exit(f"run {r['name']} failed (exit {r['exit']}); see {r['log']}")
    report = {"game": args.game, "runs": [{k: r[k] for k in ("name", "mode", "forced")} for r in runs], "blanks": args.blanks,
              "lines": len(load(runs[0]["hashes"])[1]), "identical": True, "first": None}
    for r in runs[1:]:
        first = compare(runs[0]["hashes"], r["hashes"], args.blanks)
        if first is not None:
            report["identical"] = False
            if report["first"] is None or first[0] < report["first"][0]:
                report["first"] = first + [r["name"]]
    print(json.dumps(report))
    forced = sum(r["forced"] or 0 for r in runs)
    if report["identical"]:
        print(f"{args.game}: the {len(runs)} runs are the same over {args.blanks} blanks ({report['lines']} hashes each)"
              + (f"; {forced} blanks were forced, so this is luck, not a guarantee" if forced else ""))
    else:
        print(f"{args.game}: the runs DIFFER; the first difference is at blank {report['first'][0]}, region {report['first'][1]}"
              f" ({report['first'][4]})")
    return 0 if report["identical"] else 1


if __name__ == "__main__":
    sys.exit(main())
