#!/usr/bin/env python3
"""Draws the native screens to pictures without booting a game (docs/research/ui-preview.md).

    ui_preview.py SCREEN [--game file1|file2] [--page NAME_OR_NUMBER] [--row N] [--scroll N] [--style 0|1|2] [--scale N]
                         [--background PICTURE] [--out FILE.png] [--all] [--refresh]

SCREEN: options (the main menu's), pause (the pause settings), custom (the Custom difficulty page).
--all draws every tab into --out as a folder. The rows come from the game itself: the first run (or --refresh, or a newer game binary) starts the
game for one frame, which writes them to ~/.cache/openoutbreak-preview/GAME.tsv and ends; later runs only draw.
"""
import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CACHE = Path.home() / ".cache" / "openoutbreak-preview"
SLOT = Path.home() / "Developer" / "outbreak-decomp" / "scratch-search" / "slot.py"


def rows_file(game, refresh):
    CACHE.mkdir(parents=True, exist_ok=True)
    out = CACHE / f"{game}.tsv"
    binary = ROOT / "build" / f"biohazard-{game}"
    if out.exists() and not refresh and (not binary.exists() or out.stat().st_mtime >= binary.stat().st_mtime):
        return out
    discs = json.load(open(ROOT / "local.json"))
    cmd = [str(binary), "--disc", discs[game], "--patch", str(ROOT / "build" / f"english-{game}.patch"), "--headless", "--run-seconds", "60", "--mute",
           "--memcards", str(CACHE / "card"), "--settings", str(CACHE / "card")]
    if SLOT.exists():
        cmd = [sys.executable, str(SLOT), "-k", "dump", "-n", "1", "--"] + cmd
    subprocess.run(cmd, env={**os.environ, "BH_DUMP_SETTINGS": str(out)}, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=1800)
    if not out.exists():
        sys.exit(f"ui_preview: the game did not write {out}")
    return out


def page_names(path, context):
    names, now = [], None
    for line in open(path, encoding="utf-8"):
        f = line.rstrip("\n").split("\t")
        if f[0] == "CONTEXT":
            now = f[1]
        elif f[0] == "PAGE" and now == context:
            names.append(f[1])
    return names


def draw(rows, screen, page, row, scroll, style, scale, background, out, check=True, glyphs=None):
    ops = out.with_suffix(".ops")
    cmd = [str(ROOT / "build" / "ui_preview"), str(rows), screen, "--page", str(page), "--row", str(row), "--scroll", str(scroll)]
    if style is not None:
        cmd += ["--style", str(style)]
    with open(ops, "w") as f:
        subprocess.run(cmd, stdout=f, check=True)
    cmd = [sys.executable, str(ROOT / "tools" / "ui_render.py"), str(ops), str(out), "--scale", str(scale)]
    if check:
        cmd.append("--check")
    if background:
        cmd += ["--background", background]
    if glyphs:
        cmd += ["--glyphs", glyphs]
    subprocess.run(cmd, check=True)
    ops.unlink()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("screen", choices=["options", "pause", "custom"])
    ap.add_argument("--game", default="file2")
    ap.add_argument("--page", default="0")
    ap.add_argument("--row", type=int, default=-1)
    ap.add_argument("--scroll", type=int, default=0)
    ap.add_argument("--style", type=int)
    ap.add_argument("--scale", type=int, default=3)
    ap.add_argument("--background")
    ap.add_argument("--out", default="preview.png")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--refresh", action="store_true")
    ap.add_argument("--glyphs", help="a glyph folder, or none for the stand-in font (pictures that are published use none: the game's letters are its art)")
    a = ap.parse_args()
    rows = rows_file(a.game, a.refresh)
    context = {"options": "title", "pause": "play", "custom": "rules"}[a.screen]
    names = page_names(rows, context)
    out = Path(a.out)
    if a.all:
        out.mkdir(parents=True, exist_ok=True)
        for i, name in enumerate(names):
            draw(rows, a.screen, i, a.row, 0, a.style, a.scale, a.background, out / f"{a.screen}-{i:02d}-{name.lower().replace(' ', '-')}.png", glyphs=a.glyphs)
        return 0
    page = int(a.page) if a.page.isdigit() else next((i for i, n in enumerate(names) if n.lower() == a.page.lower()), 0)
    draw(rows, a.screen, page, a.row, a.scroll, a.style, a.scale, a.background, out, glyphs=a.glyphs)
    return 0


if __name__ == "__main__":
    sys.exit(main())
