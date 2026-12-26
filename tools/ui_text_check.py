#!/usr/bin/env python3
"""Fails when any label, value or description of the settings screens would be cut to fit (a label ending in "..", a description with more
lines than its place has), for every tab of both games in the default look (Classic). The other two looks (Tactical, Dossier) have less room for
labels: what they cut is listed as WARN and does not fail the check.

    ui_text_check.py [--build DIR]

Each game is started for a moment with BH_DUMP_SETTINGS (as tools/controls_check.py does), and build/ui_preview draws every row of every
page of the pause settings, the main menu's options and the Custom page in turn (tests/ui_preview.cpp's `check`), listing what it cut.
A slider row (a bar) must also show its number (the Audio tab's Master volume once showed none), and every row must say what it does. Exit 0 when nothing is cut, 1 otherwise, 77 when a program or disc is missing (ctest's skip)."""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from controls_check import ROOT, dump  # noqa: E402


def sliders_without_number(rows):
    """The rows of the dump drawn as a bar whose value text is empty: (page, label)"""
    found, page, context = [], "", 0
    for line in Path(rows).read_text().splitlines():
        f = line.split("\t")
        if f[0] == "CONTEXT":
            context += 1
        elif f[0] == "PAGE":
            page = f[1]
        elif f[0] == "ROW" and context == 1 and int(f[1]) == 1 and int(f[7]) == 1 and not f[3].strip():
            found.append((page, f[2]))
    return found


def rows_without_description(rows):
    """The rows of the dump a player can choose that say nothing about what they do: (page, label), each once"""
    found, page = [], ""
    for line in Path(rows).read_text().splitlines():
        f = line.split("\t")
        if f[0] == "PAGE":
            page = f[1]
        elif f[0] == "ROW" and int(f[1]) != 0 and not f[4].strip() and (page, f[2]) not in found:
            found.append((page, f[2]))
    return found


# The settings that bring other rows onto the tabs, so that every row is looked at in one of the two: the Cheats tab, the views' own
# settings, the improved partners' and the folded ones
SHOWN = {"modern": "Gameplay: Cheats menu = On\nCamera: View = Modern\nGameplay: Partner AI = Improved\nGameplay: Advanced partners = Show\n"
                   "Comfort: Advanced controls = Show\nControls: Aim at the mouse pointer = On\n",
         "first person": "Gameplay: Cheats menu = On\nCamera: View = First person\n"}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=str(ROOT / "build"))
    a = ap.parse_args()
    preview = Path(a.build) / "ui_preview"
    failed = skipped = 0
    with tempfile.TemporaryDirectory() as folder:
        for game, (shown, options) in ((g, s) for g in ("file1", "file2") for s in SHOWN.items()):
            # (the Saves tab's slot and folder rows are only there while saves are kept as files)
            card = Path(folder) / f"{game}-card"
            card.mkdir(parents=True, exist_ok=True)
            (card / "save-files.txt").write_text("storage=files\n")
            rows = dump(game, a.build, folder, options)
            if rows is None or not preview.exists():
                print(f"{game}: no program, disc or ui_preview: skipped")
                skipped += 1
                continue
            for page, label in sliders_without_number(rows):
                print(f"{game}: FAIL the slider {page} / {label} shows no number")
                failed += 1
            for page, label in rows_without_description(rows):
                print(f"{game}: FAIL {page} / {label} does not say what it does")
                failed += 1
            for style in (0, 1, 2):
                name = f"{game} ({shown}) style {style}"
                out = subprocess.run([str(preview), str(rows), "check", "--style", str(style)], capture_output=True, text=True, check=False)
                cuts = [line for line in out.stdout.splitlines() if line.startswith("CUT\t")]
                for line in cuts:
                    _, where, text = line.split("\t", 2)
                    print(f"{name}: {'FAIL' if style == 0 else 'WARN'} cut ({where}): {text}")
                failed += len(cuts) if style == 0 else 0
                if not cuts and out.returncode == 0:
                    print(f"{name}: ok, nothing is cut")
                elif not cuts:
                    print(f"{name}: FAIL ui_preview ended with {out.returncode}: {out.stderr.strip()[:200]}")
                    failed += 1
    if failed:
        return 1
    return 77 if skipped == 2 * len(SHOWN) else 0


if __name__ == "__main__":
    sys.exit(main())
