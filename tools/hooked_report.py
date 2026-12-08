#!/usr/bin/env python3
"""Which of the hooked functions (the matched functions the port's overrides replace, config/file1.toml and file2.toml) have
ported source, and which replays call them.

    hooked_report.py GAME REPORT [REPORT ...] [--port DIR] [--map DIR] [--config DIR] [--names]

GAME is f1 or f2. Each REPORT is a replay's ported.txt (replay_run.py --ported-report: the runtime's PS2_PORTED_REPORT; use a
run with the build whose table holds the hooked functions). Prints each hooked function with its hook, whether the port's table
has ported source for it, and the calls each report counted; then the totals and what no report reached. The hooks are read from
the config's overrides and overlay overrides; the matched ones from the map's functions.csv. The table is GAME-replace.toml in
the private port folder. Addresses and the hooks' names are printed; the decompilation's names only with --names.
"""
import argparse
import csv
import os
import re
import sys
import tomllib

MAP_FILES = {"f1": "SLPM_654.28", "f2": "SLPM_656.92"}
CONFIG_FILES = {"f1": "file1.toml", "f2": "file2.toml"}
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def hooks(config):
    """(part of the program, address) -> the hook's name."""
    data = tomllib.load(open(config, "rb"))
    found = {("main", int(a, 16)): n for a, n in data.get("overrides", {}).items()}
    for overlay in data.get("overlays", []):
        for a, n in overlay.get("overrides", {}).items():
            found[(overlay["name"], int(a, 16))] = n
    return found


def table(path):
    """The (part, address) keys of a replace table."""
    data = tomllib.load(open(path, "rb"))
    found = {("main", int(a, 16)) for a in data.get("replace", {})}
    for part, entries in data.get("overlay", {}).items():
        found |= {(part, int(a, 16)) for a in entries}
    return found


def calls(path):
    """address -> calls, by address alone (the report does not say which part of the program)."""
    found = {}
    for line in open(path):
        if line.startswith("#") or not line.strip():
            continue
        a, count = line.split()[:2]
        found[int(a, 16)] = found.get(int(a, 16), 0) + int(count)
    return found


def matched_hooked(game, config, map_dir):
    rows = {}
    for r in csv.DictReader(open(os.path.join(map_dir, MAP_FILES[game] + ".functions.csv"))):
        rows[(r["target"], int(r["address"], 16))] = r
    found = {}
    for key, hook in hooks(os.path.join(config, CONFIG_FILES[game])).items():
        if key in rows and rows[key]["status"] == "matching":
            found[key] = (hook, rows[key]["name"])
    return found


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=MAP_FILES)
    ap.add_argument("reports", nargs="+")
    ap.add_argument("--port", default=os.path.expanduser("~/Developer/outbreak-port-decomp4"))
    ap.add_argument("--map", default=os.path.expanduser("~/Developer/outbreak-decomp/map"))
    ap.add_argument("--config", default=os.path.join(ROOT, "config"))
    ap.add_argument("--names", action="store_true", help="print the decompilation's function names too")
    args = ap.parse_args()
    hooked = matched_hooked(args.game, args.config, args.map)
    ported = table(os.path.join(args.port, f"{args.game}-replace.toml"))
    counts = [calls(r) for r in args.reports]
    labels = [os.path.basename(os.path.dirname(r)) or r for r in args.reports]
    print(f"{args.game}: {len(hooked)} hooked matched functions; columns: {', '.join(labels)}")
    missing, never = [], []
    for key in sorted(hooked, key=lambda k: (k[0], k[1])):
        hook, name = hooked[key]
        has = key in ported
        per = [c.get(key[1], 0) for c in counts]
        line = f"  {key[0]:7} {key[1]:06x} {hook:34}" + (f" {name:40}" if args.names else "") + f" {'ported' if has else 'NO SOURCE':9}"
        print(line + " " + " ".join(f"{p:8d}" for p in per))
        if not has:
            missing.append(key)
        elif not any(per):
            never.append(key)
    reached = len(hooked) - len(missing) - len(never)
    print(f"{args.game}: with ported source {len(hooked) - len(missing)}; called by a replay {reached}; "
          f"ported but never called {len(never)}; no ported source {len(missing)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
