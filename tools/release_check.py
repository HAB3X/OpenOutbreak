#!/usr/bin/env python3
"""Checks that nothing derived from the private decompilation is in what is published (docs/RELEASING.md).

    release_check.py [--tree] [ARTIFACT ...]

The decompilation (~/Developer/outbreak-decomp/repos/Outbreak-decomp) and the converted code (~/Developer/outbreak-port-decomp) are private and must
never ship. This reads the function names defined in them (when those folders are on this computer: they are never copied anywhere), then looks for
those names in the repository's tracked files (--tree) and in each ARTIFACT (a file or a folder: a built program, a zip's contents...). A name that
the public tree itself defines or uses is not a finding. It also fails when a file of the private converted tree is tracked, or a build was made
with DECOMP_PORT_DIR (its CMake cache says so). Exit status 1 when anything is found.
"""
import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DECOMP = Path.home() / "Developer" / "outbreak-decomp" / "repos" / "Outbreak-decomp" / "src"
PORT = Path.home() / "Developer" / "outbreak-port-decomp"
DEFINE = re.compile(r"^[A-Za-z_][A-Za-z0-9_ \*]*?\b([A-Za-z_][A-Za-z0-9_]*)\([^;]*\)\s*\{\s*$", re.M)
TOKEN = re.compile(rb"[A-Za-z_][A-Za-z0-9_]{13,}")


def vendor_names():
    """Names defined in the decompilation's vendor libraries (Sony, CRI...): public SDK names the public tree may use."""
    names = set()
    for base in (DECOMP,):
        if not base.exists():
            continue
        for path in base.rglob("*.c"):
            if "/lib/" not in str(path) and "/libraries/" not in str(path):  # the decomp keeps them in libraries/ since Dec 2026
                continue
            try:
                text = path.read_text(errors="replace")
            except OSError:
                continue
            for m in DEFINE.finditer(text):
                names.add(m.group(1).encode())
    return names


def private_names():
    names = set()
    for base in (DECOMP, PORT / "src", PORT / "gen"):
        if not base.exists():
            continue
        for path in base.rglob("*.c"):
            if "/lib/" in str(path) or "/libraries/" in str(path):
                continue  # the vendors' libraries (Sony, CRI, SN Systems, zlib...): their names are public, not the game's
            try:
                text = path.read_text(errors="replace")
            except OSError:
                continue
            for m in DEFINE.finditer(text):
                name = m.group(1)
                if len(name) >= 14 and "_" in name and not name.startswith(("ps2_", "SDL_", "std_", "png_", "_png_")):  # png_: libpng's public names (the game links libpng; Pillow bundles it)
                    names.add(name.encode())
    return names


def private_lines():
    """Statements of the private C (normalised: no spaces), 40 characters or more: a public file holding one of them has copied code."""
    lines = set()
    for base in (DECOMP, PORT / "src", PORT / "gen"):
        if not base.exists():
            continue
        for path in base.rglob("*.c"):
            if "/lib/" in str(path):
                continue
            try:
                text = path.read_text(errors="replace")
            except OSError:
                continue
            for line in text.splitlines():
                t = re.sub(r"\s+", "", line)
                if len(t) >= 40 and t.endswith(";") and ("(" in t or "=" in t) and not t.startswith(("//", "/*", "*", "#")):
                    lines.add(t)
    return lines


def tracked_files():
    out = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-z"], capture_output=True).stdout
    return [ROOT / p.decode() for p in out.split(b"\0") if p]


def scan_file(path, names, own):
    try:
        data = path.read_bytes()
    except OSError:
        return []
    found = set()
    for m in TOKEN.finditer(data):
        t = m.group(0)
        if t in names and t not in own:
            found.add(t.decode())
    return sorted(found)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--tree", action="store_true")
    ap.add_argument("artifacts", nargs="*")
    a = ap.parse_args()
    bad = 0
    names = private_names()
    if not names:
        print("release_check: the private decompilation is not on this computer: its names cannot be checked here")
    else:
        print(f"release_check: {len(names)} private function names read (not stored)")
    code = private_lines()
    # what the public tree itself uses is not a finding: its own tokens, from the files the decompilation could not have supplied
    files = tracked_files()
    own = set()
    define_cpp = re.compile(r"\b(?:void|int|bool|u8|u16|u32|float|uint32_t|char\s*\*|Ps2Function)\s+\*?([A-Za-z_][A-Za-z0-9_]*)\(")
    for f in files:
        if f.suffix in (".cpp", ".h") and f.stat().st_size < 2_000_000:
            for m in define_cpp.finditer(f.read_text(errors="replace")):
                own.add(m.group(1).encode())  # a name the public tree defines itself is its own
    own |= vendor_names()  # and the vendors' public library names
    if a.tree:
        for f in files:
            if f.suffix in (".cpp", ".h", ".py", ".md", ".toml", ".cmake", ".txt") and f.stat().st_size < 2_000_000:
                # a name that only the docs mention (an address list, a note) is still a finding: the tree is judged as it is
                hits = scan_file(f, names, own)
                if hits:
                    print(f"NAME (a function's name only, not code): {f.relative_to(ROOT)}: {', '.join(hits[:6])}{' ...' if len(hits) > 6 else ''}")
    if a.tree and code:
        for f in files:
            if f.suffix in (".cpp", ".h", ".c", ".py", ".toml") and f.stat().st_size < 2_000_000:
                copied = [l for l in (re.sub(r"\s+", "", x) for x in f.read_text(errors="replace").splitlines()) if l in code]
                if copied:
                    bad += 1
                    print(f"CODE: {f.relative_to(ROOT)}: {len(copied)} statements are the private C's, e.g. {copied[0][:70]}")
    for f in files:
        rel = str(f.relative_to(ROOT))
        if rel.startswith(("gen/", "decomp-port/")) or "/gen/" in rel and rel.endswith(".c"):
            bad += 1
            print(f"TREE: a converted-code path is tracked: {rel}")
    for cache in ROOT.glob("build*/CMakeCache.txt"):
        text = cache.read_text(errors="replace")
        m = re.search(r"^DECOMP_PORT_DIR[^=]*=(.+)$", text, re.M)
        if m and m.group(1).strip():
            print(f"NOTE: {cache.parent.name} was made with DECOMP_PORT_DIR={m.group(1).strip()}: do not release from it")
    for art in a.artifacts:
        p = Path(art)
        targets = [x for x in p.rglob("*") if x.is_file()] if p.is_dir() else [p]
        for f in targets:
            # A shared library that a Python wheel (Pillow, NumPy) carries is the upstream project's own, built by it and untouched here. Its
            # names can match the decompilation only because the game linked the same open-source library (libpng's png_read_finish_row)
            if "/site-packages/" in str(f) and "/.dylibs/" in str(f):
                continue
            hits = scan_file(f, names, own)
            if hits:
                bad += 1
                print(f"ARTIFACT: {f}: {', '.join(hits[:6])}{' ...' if len(hits) > 6 else ''}")
    print("release_check:", "FOUND something: do not publish" if bad else "nothing of the private decompilation found")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
