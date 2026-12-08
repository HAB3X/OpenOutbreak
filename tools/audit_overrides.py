#!/usr/bin/env python3
"""Checks the overrides File 1 and File 2 share against the decompilation's function maps.

    audit_overrides.py [MAP_DIR]

For each override name in both config/file1.toml and config/file2.toml, the two addresses should be twins: the same function in
both games. The decompilation's maps (map/SLPM_*.functions.csv) say so when the two share a name (the shared C); a pair whose
names differ is printed with both sizes so a person can judge. Prints the counts.
"""
import csv
import os
import sys
import tomllib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAPS = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser("~/Developer/outbreak-decomp/map")


def overrides(path):
    data = tomllib.load(open(os.path.join(ROOT, path), "rb"))
    out = {}
    for address, name in data.get("overrides", {}).items():
        out.setdefault(name, []).append(("main", int(address, 16)))
    for overlay in data.get("overlays", []):
        for address, name in overlay.get("overrides", {}).items():
            out.setdefault(name, []).append((overlay.get("name", "?"), int(address, 16)))
    return out


def functions(key):
    return {(r["target"], int(r["address"], 16)): r for r in csv.DictReader(open(os.path.join(MAPS, key + ".functions.csv")))}


one, two = overrides("config/file1.toml"), overrides("config/file2.toml")
m1, m2 = functions("SLPM_654.28"), functions("SLPM_656.92")
agree = differ = unknown = 0
for name in sorted(set(one) & set(two)):
    for t1, a1 in one[name]:
        for t2, a2 in two[name]:
            if t1 != t2:
                continue
            r1, r2 = m1.get((t1, a1)), m2.get((t2, a2))
            if not r1 or not r2:
                unknown += 1
                print(f"NOT A FUNCTION START  {name} {t1} {a1:#x} {a2:#x}")
            elif r1["name"] == r2["name"]:
                agree += 1
            else:
                differ += 1
                print(f"names differ  {name:26s} {t1:7s} F1 {a1:#x} ({r1['size']} bytes, {r1['status']}) / F2 {a2:#x} ({r2['size']} bytes, {r2['status']})")
print(f"{agree} twins confirmed by the maps, {differ} to judge by size, {unknown} not function starts")
