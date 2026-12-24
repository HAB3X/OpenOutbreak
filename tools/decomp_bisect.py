#!/usr/bin/env python3
"""Finds the converted functions that make a replay differ from the recompiled code (or crash), by running the game with chosen
subsets of them (the runtime's PS2_PORTED_MODE=select, PS2_PORTED_ONLY).

    decomp_bisect.py GAME --script FILE [--blanks N] [--hash-every N] [--build DIR] [--port DIR] [--out DIR]
                     [--candidates FILE] [--strict] [--max-bad N]

The reference is a run with the recompiled code alone (PS2_PORTED_MODE=recompiled). A run with a set of converted functions is
bad when it exits with an error, or its hashes differ from the reference's: the small regions (the frame counter and the camera
block) only, or all of main memory with --strict. With every candidate on, a bad run is narrowed down: the smallest prefix of the
list that is bad names a bad function, which is set aside, and the search goes on without it. Prints the bad functions (address,
first blank and region of the difference) as JSON on the last line. Hold the shared game slot around the whole tool
(`slot.py -k game -n 3 -- ...`, with REPLAY_SLOT_HELD=1).
"""
import argparse
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import replay_run  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def run(args, name, env_extra, blanks=None):
    out = os.path.join(args.out, f"{args.game}-{name}")
    replay_run.fresh_run_folder(out)
    hashes = os.path.join(out, "hashes.txt")
    if os.path.exists(hashes):
        os.remove(hashes)
    command = [os.path.join(args.build, f"biohazard-{args.game}"), "--disc", replay_run.DISCS[args.game], "--headless", "--mute",
               "--scale", "1", "--settings", os.path.join(out, "settings"), "--memcards", os.path.join(out, "cards"),
               "--replay", args.script, "--hash", replay_run.REGIONS[args.game], "--hash-all", str(args.hash_every),
               "--hash-file", hashes, "--run-vblanks", str(blanks or args.blanks)]
    log = os.path.join(out, "log.txt")
    with open(log, "w") as f:
        result = subprocess.run(command, stdout=f, stderr=subprocess.STDOUT, env=dict(os.environ, **replay_run.script_env(args.script), **env_extra))
    ok = result.returncode == 0 and os.path.exists(hashes)
    if not ok:
        text = open(log, errors="replace").read()
        why = re.search(r"(SIGBUS|SIGSEGV|SIGILL|Fatal|fatal)[^\n]{0,120}", text)
        return None, why.group(0) if why else f"exit {result.returncode}"
    return hashes, None


def difference(args, reference, hashes, limit=None):
    base, order = replay_run.load(reference)
    other, _ = replay_run.load(hashes)
    for key in order:
        if key[0] > (limit or args.blanks):
            break
        if key[1].startswith("ram") and (not args.strict or key[1] == "ram31"):   # ram31 holds the stack: dead scratch differs
            continue
        if other.get(key) != base[key]:
            return key
    return None


def bad(args, tag, functions, reference, window=None):
    """None when a run with these converted functions on matches the reference, else why not. With `window` (a blank), the run
    stops a little after it: the first difference being looked for is at about that blank."""
    blanks = min(args.blanks, window + 150) if window else args.blanks
    hashes, why = run(args, tag, {"PS2_PORTED_MODE": "select", "PS2_PORTED_ONLY": ",".join(f"{a:x}" for a in functions) or "0"}, blanks)
    if hashes is None:
        return f"crash: {why}"
    key = difference(args, reference, hashes, blanks)
    return None if key is None else f"differs at blank {key[0]}, {key[1]}"


def blank_of(result):
    m = re.search(r"differs at blank (\d+)", result or "")
    return int(m.group(1)) if m else None


def crash_culprit(args, tag, wrappers):
    """The converted function a crash's backtrace names first (the innermost: the others called it), or None."""
    text = open(os.path.join(args.out, f"{args.game}-{tag}", "log.txt"), errors="replace").read()
    for m in re.finditer(r"\b(decomp_f[12]_\w+?)(?: \+ \d+|\s|$)", text):
        if m.group(1) in wrappers:
            return wrappers[m.group(1)]
    # a fatal error of the runtime names the guest's functions that were running, the innermost first
    stack = re.search(r"guest stack:(.*)", text)
    if stack:
        mine = set(wrappers.values())
        for m in re.finditer(r"\b\w+?_([0-9a-f]{8})\b", stack.group(1)):
            if int(m.group(1), 16) in mine:
                return int(m.group(1), 16)
    return None


def table_wrappers(table):
    """wrapper name -> address, from a replace table."""
    return {name: int(a, 16) for a, name in re.findall(r'^"0x([0-9a-f]+)"\s*=\s*"(\w+)"', open(table).read(), re.M)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("--script", required=True)
    ap.add_argument("--blanks", type=int, default=9500)
    ap.add_argument("--hash-every", type=int, default=60)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    ap.add_argument("--port", default=os.path.expanduser("~/Developer/outbreak-port-decomp"))
    ap.add_argument("--table", default=None, help="the replace table (default GAME-replace.toml in --port)")
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "bisect"))
    ap.add_argument("--candidates", help="a file of hex addresses, commas or lines (default: the replace table's)")
    ap.add_argument("--strict", action="store_true", help="all of main memory but the stack's megabyte must match, not only the frame counter and the camera")
    ap.add_argument("--max-bad", type=int, default=40)
    ap.add_argument("--by-file", metavar="MAP_CSV",
                    help="when a function is bad, set aside every candidate of its source file (the decompilation's map CSV says which "
                         "file): what goes wrong tends to be the same in a file's functions, and one search per bad file is far fewer runs")
    ap.add_argument("--called", action="store_true",
                    help="only the converted functions the replay calls: a run with PS2_PORTED_MODE=recompiled counts them first "
                         "(a function the replay never calls can't differ in it, and isn't verified by it)")
    args = ap.parse_args()
    short = {"file1": "f1", "file2": "f2"}[args.game]
    table = args.table or os.path.join(args.port, f"{short}-replace.toml")
    wrappers = table_wrappers(table)
    if args.candidates:
        candidates = [int(a, 16) for a in re.split(r"[,\s]+", open(args.candidates).read().strip()) if a]
    else:
        candidates = sorted(wrappers.values())
    os.makedirs(args.out, exist_ok=True)
    file_of = {}
    if args.by_file:
        import csv
        by_name = {}
        for r in csv.DictReader(open(args.by_file)):
            by_name[(r["target"], int(r["address"], 16))] = r["source_file"] or r["name"]
        for wrapper, a in wrappers.items():
            target = wrapper.split("_")[2]
            file_of[a] = (target, by_name.get((target, a), "?"))
    report = os.path.join(args.out, f"{args.game}-reference", "ported.txt")
    reference, why = run(args, "reference", {"PS2_PORTED_MODE": "recompiled", "PS2_PORTED_REPORT": report})
    if reference is None:
        sys.exit(f"the reference run (recompiled code alone) failed: {why}")
    calls = {}
    for line in open(report):
        if not line.startswith("#") and line.strip():
            a, n = line.split()[:2]
            calls[int(a, 16)] = int(n)
    print(f"{args.game}: the replay calls {sum(1 for a in candidates if calls.get(a, 0) > 0)} of the {len(candidates)} converted functions", flush=True)
    if args.called:
        called_list = [a for a in candidates if calls.get(a, 0) > 0]
        with open(os.path.join(args.out, f"{args.game}-called.txt"), "w") as f:
            f.write(",".join(f"{a:x}" for a in called_list) + "\n")
        candidates = called_list
    found = {}
    pending = list(candidates)
    result = bad(args, "all", pending, reference)
    print(f"{args.game}: all {len(pending)} converted functions on: {result or 'same as the recompiled code'}", flush=True)
    step = 0
    good = 0     # pending[:good] is known to be good together
    last_tag = "all"
    culprits = 0
    while result is not None and pending and culprits < args.max_bad:
        culprits += 1
        culprit = None
        if result.startswith("crash"):
            culprit = crash_culprit(args, last_tag, {n: a for n, a in wrappers.items() if a in pending})
            if culprit is not None:
                step += 1
                last_tag = f"step{step}"
                alone = bad(args, last_tag, [culprit], reference)
                if alone is None:       # not bad by itself: the backtrace only named the place it crashed
                    culprit = None
        if culprit is None:
            lo, hi = good + 1, len(pending)   # the smallest prefix that is bad (the whole list is)
            while lo < hi:
                mid = (lo + hi) // 2
                step += 1
                last_tag = f"step{step}"
                if bad(args, last_tag, pending[:mid], reference, blank_of(result)) is None:
                    lo = mid + 1
                else:
                    hi = mid
            culprit = pending[lo - 1]
            good = lo - 1
            step += 1
            last_tag = f"step{step}"
            alone = bad(args, last_tag, [culprit], reference)
            found[f"{culprit:08x}"] = alone or "bad only together with the functions before it (or later than the window)"
        else:
            found[f"{culprit:08x}"] = alone
            good = min(good, pending.index(culprit))
        print(f"  {culprit:08x}: {found[f'{culprit:08x}']}", flush=True)
        siblings = [a for a in pending if a != culprit and args.by_file and file_of.get(a) == file_of.get(culprit)
                    and file_of.get(culprit, ("", "?"))[1] != "?"]
        if siblings:
            print(f"  set aside with it: {len(siblings)} more of {file_of[culprit][1]} ({file_of[culprit][0]})", flush=True)
            for a in siblings:
                found[f"{a:08x}"] = f"set aside: same source file as {culprit:08x}"
        first = min([pending.index(a) for a in siblings] + [pending.index(culprit)])
        good = 0   # the next difference can be at another blank: what was good for the earlier window proves nothing
        pending = [a for a in pending if a != culprit and a not in siblings]
        step += 1
        last_tag = f"step{step}"
        result = bad(args, last_tag, pending, reference) if pending else None
        print(f"  without it ({len(pending)} left): {result or 'same as the recompiled code'}", flush=True)
    print(json.dumps({"game": args.game, "candidates": len(candidates), "bad": found, "good": len(pending),
                      "clean": result is None}))
    return 0 if result is None else 1


if __name__ == "__main__":
    sys.exit(main())
