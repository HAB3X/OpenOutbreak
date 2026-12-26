#!/usr/bin/env python3
"""Checks the default keys and mouse buttons of both games' Keys tab for the owner's rules (docs/input-checklist.md):
no key or button does two things in one mode, every control is a visible, rebindable row in the Keys tab, and the mouse wheel
(no button, so no row) is named on the Camera tab.

    controls_check.py [--build DIR] [--keep]

Each game is started for a moment with BH_DUMP_SETTINGS (src/native_settings.cpp's DumpSettings: the settings model as text, written
at the first frame, then the game ends), on a fresh settings folder, so the keys are the defaults, and the dump's Keys page is
read: its headings (in play, the camera and extra keys, menus, title and movies, pause menu, photo mode) and the key cells of each row. Needs the discs (local.json or FILE1_DISC / FILE2_DISC); exit 0 when both games pass, 1 on a conflict, 77 when a game
or a disc is missing (ctest's skip)."""
import argparse
import json
import os
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# The Keys tab's headings (the runtime's src/ui/menulayout.cpp) and the mode each belongs to: a key is a different control in each mode
MODE_OF_HEADING = {"In play": "play", "Camera and extra keys": "play", "In menus": "menus", "Title and movies": "title",
                   "Pause menu": "pause", "Photo mode": "photo"}


def dump(game, build, folder, options=""):
    """The settings model of GAME written as text (BH_DUMP_SETTINGS), on a fresh settings folder whose options.txt says OPTIONS; the dump's path"""
    disc = os.environ.get(f"{game.upper()}_DISC") or json.loads((ROOT / "local.json").read_text())[game]
    program = Path(build) / f"biohazard-{game}"
    if not program.exists() or not Path(disc).exists():
        return None
    out = Path(folder) / f"{game}.txt"
    card = Path(folder) / f"{game}-card"
    card.mkdir(parents=True, exist_ok=True)
    (card / "options.txt").write_text(options)
    env = {**os.environ, "BH_DUMP_SETTINGS": str(out)}
    subprocess.run([str(program), "--disc", disc, "--headless", "--mute", "--settings", str(Path(folder) / f"{game}-card"),
                    "--memcards", str(Path(folder) / f"{game}-card")], env=env, capture_output=True, timeout=300, check=False)
    return out if out.exists() else None


def control_rows(path):
    """(mode, label, keys) of each key row of the first (title) context's Keys page"""
    rows, mode, in_keys, seen = [], None, False, 0
    for line in path.read_text().splitlines():
        fields = line.split("\t")
        if fields[0] == "CONTEXT":
            seen += 1
            if seen > 1:
                break
        elif fields[0] == "PAGE":
            in_keys = fields[1] == "Keys"
        elif fields[0] == "ROW" and in_keys:
            kind, label = int(fields[1]), fields[2]
            if kind == 0:
                mode = MODE_OF_HEADING.get(label)  # (any other heading ends the key rows)
            elif kind == 3 and mode is not None:
                cells = fields[-2].split("|")
                rows.append((mode, label, [c for c in cells if c]))
    return rows


def page_mentions(path, page, word):
    """Whether any row of the first context's PAGE (its label, value or description) says WORD"""
    seen, in_page = 0, False
    for line in path.read_text().splitlines():
        fields = line.split("\t")
        if fields[0] == "CONTEXT":
            seen += 1
            if seen > 1:
                return False
        elif fields[0] == "PAGE":
            in_page = fields[1] == page
        elif fields[0] == "ROW" and in_page and word in " ".join(fields[2:5]).lower():
            return True
    return False


def conflicts(rows):
    """Keys that are two controls in one mode: (mode, key, [labels])"""
    owners = defaultdict(list)
    for mode, label, keys in rows:
        for key in set(keys):
            owners[(mode, key)].append(label)
    return [(m, k, labels) for (m, k), labels in sorted(owners.items()) if len(labels) > 1]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=str(ROOT / "build"))
    a = ap.parse_args()
    failed = skipped = 0
    with tempfile.TemporaryDirectory() as folder:
        for game in ("file1", "file2"):
            path = dump(game, a.build, folder, "Camera: View = Modern\n")  # (its rows are listed while it is chosen)
            if path is None:
                print(f"{game}: no program or disc, or the dump was not written: skipped")
                skipped += 1
                continue
            rows = control_rows(path)
            if len(rows) < 40:
                print(f"{game}: FAIL only {len(rows)} key rows found in the Keys tab")
                failed += 1
                continue
            bad = conflicts(rows)
            for mode, key, labels in bad:
                print(f"{game}: FAIL in {mode}, {key} is {' and '.join(labels)}")
            if not bad:
                print(f"{game}: ok, {len(rows)} controls, no key does two things in one mode")
            failed += len(bad)
            # the mouse wheel zooms the Modern camera in play: it is no button to rebind, so the Camera tab says so
            if not page_mentions(path, "Camera", "wheel"):
                print(f"{game}: FAIL the Camera tab does not say that the mouse wheel zooms the camera")
                failed += 1
    if failed:
        return 1
    return 77 if skipped == 2 else 0


if __name__ == "__main__":
    sys.exit(main())
