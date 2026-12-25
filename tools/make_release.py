#!/usr/bin/env python3
"""Makes a test release folder, ready for the owner to look at: builds, tests, packs, checks, and writes the notes. It never publishes:
it makes no tag, pushes nothing and calls no GitHub command. What it leaves is a folder.

    make_release.py [--out DIR] [--since REF] [--only mac,windows,linux] [--fresh] [--no-game-starts] [--dry-run]
                    [--allow-dirty] [--any-branch]

What it does, in order (docs/RELEASING.md is the long form):
  1. Checks first: the version (VERSION in tools/make_app.py), both discs, a clean checkout at the release branch
     (openoutbreak-launcher), the tools each system needs. A system
     whose tools are not on this Mac is skipped and the reason is written down; --only names the systems to make.
  2. Builds, each without the private ported source (-DDECOMP_PORT_DIR= is passed, whatever the folder was configured with before):
     Mac arm64 (build/), Mac Intel (build-x86_64/), the launcher for both (build-launcher/); Windows with MinGW-w64 (build-windows/,
     build-launcher-windows/); Linux in the Lima machine "bh-linux" for arm64 and x86_64 (build-linux-ARCH/, build-launcher-linux-ARCH/).
     --fresh deletes those folders first.
  3. Tests: every tests/test_*.py (first, before the long builds), ctest in the Mac builds, and the runtime's own two test programs.
     A failure stops the release.
     Two ctest entries start each game for a moment with no window to read its settings (controls_check, ui_text_check);
     --no-game-starts leaves those two out and says so in the checks file.
  4. Packs each system (tools/make_app.py, make_windows.py, make_linux.py: each checks what it made).
  5. Checks the downloads: no disc data or memory card in any of them (by file name and kind), and nothing from the private
     decompilation in the tree or the packed folders (tools/release_check.py).
  6. Writes into --out (default ~/Documents/OpenOutbreak-release-VERSION): the downloads, SHA256SUMS.txt, RELEASE_NOTES.md (a draft
     from the commits since --since, grouped by area; default: the newest tag) and CHECKS.md (every step: done, skipped or failed).

--dry-run prints the plan and the commands and runs nothing. Builds go through the shared slot script when it is on this computer.
Game runs are not part of this script: CHECKS.md lists the ones docs/RELEASING.md asks for, to be done by hand with the owner's yes.
"""
import argparse
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tarfile
import time
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HOME = Path.home()
SLOT = HOME / "Developer" / "outbreak-decomp" / "scratch-search" / "slot.py"
QT_MAC = HOME / "Developer" / "qt6-macos-universal" / "6.12.1"
QT_WINDOWS = HOME / "Developer" / "qt6-mingw64" / "6.12.1"
SDL_INTEL = HOME / "Developer" / "sdl3-x86_64"
SDL_WINDOWS = HOME / "Developer" / "sdl3-mingw64"
DEPS = HOME / "Developer" / "outbreak-release-deps"
LINUX_VM = "bh-linux"
LINUX_SDL = {"arm64": "$HOME/sdl3", "x86_64": "$HOME/sdl3-x86_64"}          # (inside the Linux machine)
SYSTEMS = ("mac", "windows", "linux")
GAME_START_TESTS = "controls_check|ui_text_check"
RELEASE_BRANCH = "openoutbreak-launcher"          # the one line releases are made from

# docs/building-windows.md's toolchain file
MINGW_TOOLCHAIN = """set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)
set(CMAKE_FIND_ROOT_PATH /opt/homebrew/opt/mingw-w64/toolchain-x86_64)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
"""


class Failed(Exception):
    pass


# ---------------------------------------------------------------------------------------------------------------------------------------
# What must never be in a download

# Disc images, the discs' own archives and movies, memory cards, and patches made from a disc (the English patch is built on the
# player's computer from their own disc: docs/adr/0001-english-patch-in-the-app.md)
FORBIDDEN_KINDS = (".iso", ".img", ".mdf", ".mds", ".cue", ".chd", ".cso", ".afs", ".pss", ".adx", ".ps2", ".mcd", ".patch", ".gsrec")
FORBIDDEN_NAMES = re.compile(r"(^|/)(NETBIO\d\d\.DAT|SLPM_\d{3}\.\d\d|SLUS_\d{3}\.\d\d|SLES_\d{3}\.\d\d|SYSTEM\.CNF|local\.json)$", re.I)
PROGRAMS = re.compile(r"(^|/)(biohazard-file[123](\.exe)?|biohazard-launcher|OpenOutbreak(\.exe)?)$|\.(dll|dylib|so(\.\d+)*|pyd|ttf|otf)$|"
                      r"\.framework/|/(python|Python)[^/]*$", re.I)
BIG = 8 << 20          # a data file this large that is not a program or a library is asked about


def forbidden_members(members):
    """The files of a download that must not be there: [(name, why)]. `members` is [(name, size)]."""
    found = []
    for name, size in members:
        low = name.lower()
        if low.endswith(FORBIDDEN_KINDS):
            found.append((name, f"a {os.path.splitext(low)[1]} file (disc data, a memory card or a patch made from a disc)"))
        elif FORBIDDEN_NAMES.search(name):
            found.append((name, "a file of the disc, or this computer's own settings"))
        elif size >= BIG and not PROGRAMS.search(name):
            found.append((name, f"{size >> 20} MB and not a program or a library: is it game data?"))
    return found


def members_of(archive):
    archive = Path(archive)
    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as z:
            return [(i.filename, i.file_size) for i in z.infolist() if not i.is_dir()]
    with tarfile.open(archive) as t:
        return [(m.name, m.size) for m in t.getmembers() if m.isfile()]


def sha256_lines(files):
    lines = []
    for path in sorted(files, key=lambda p: p.name):
        digest = hashlib.sha256()
        with open(path, "rb") as f:
            for block in iter(lambda: f.read(1 << 20), b""):
                digest.update(block)
        lines.append(f"{digest.hexdigest()}  {path.name}")
    return lines


# ---------------------------------------------------------------------------------------------------------------------------------------
# Release notes from the commits

# The first area whose path beginnings hold most of a commit's files names its heading; the last catches the rest
AREAS = (("Online", ("src/online", "src/lobby", "src/native_online", "src/network", "src/game_relay", "src/menus_net", "src/menus_lobby")),
         ("Display and camera", ("src/widescreen", "src/sixty_fps", "src/modern_camera", "src/first_person", "src/hud", "ps2-native-runtime/runtime/src/gs",
                                 "ps2-native-runtime/runtime/src/present", "ps2-native-runtime/runtime/src/display")),
         ("Sound", ("src/sound", "src/audio", "src/jukebox", "src/narrator", "src/tsnd", "ps2-native-runtime/runtime/src/sound")),
         ("Controls", ("src/controls", "src/controller", "src/pointer", "src/typing", "src/classic_controls", "src/game_pad", "ps2-native-runtime/runtime/src/input")),
         ("Rules and difficulty", ("src/rules", "src/rule_sets", "src/original", "src/cheats", "src/partner_ai", "src/inventory_size")),
         ("Comfort", ("src/comfort", "src/hints", "src/stats", "src/run_timer", "src/whats_new", "src/report")),
         ("Saves", ("src/saves",)),
         ("File 3", ("src/file3", "tools/bh_file3", "config/file3")),
         ("Launcher and packaging", ("launcher-qt/", "launcher/", "tools/make_", "packs/", "src/packs")),
         ("Menus and settings", ("src/native_settings", "src/mod_settings", "src/menus", "src/ui_kit", "src/mods", "ps2-native-runtime/runtime/src/ui")),
         ("The games themselves", ("src/", "ps2-native-runtime/", "translations/")),
         ("Behind the scenes (tools, tests, documents)", ("tools/", "tests/", "docs/", ".github/", "")))
# A subject with one of these words is about private work or housekeeping and is kept out of the public notes (CHECKS.md lists them)
PRIVATE_WORDS = re.compile(r"decomp|ported source|DECOMP_PORT|verify mode|translator|agent|worktree|\bmerge\b", re.I)


def area_of(files):
    counts = {}
    for path in files:
        for title, starts in AREAS:
            if any(path.startswith(s) for s in starts):
                counts[title] = counts.get(title, 0) + 1
                break
    order = [title for title, _ in AREAS]
    return max(counts, key=lambda t: (counts[t], -order.index(t))) if counts else order[-1]


def read_commits(log_text):
    """[(subject, [files])] from `git log --no-merges --name-only --format=%x01%s`"""
    commits = []
    for block in log_text.split("\x01")[1:]:
        lines = [line for line in block.splitlines() if line.strip()]
        if lines:
            commits.append((lines[0].strip(), lines[1:]))
    return commits


def release_notes(version, since, commits, made, skipped):
    """(the notes as Markdown, the subjects left out of them). `made` and `skipped` are [(system, text)]."""
    groups, left_out = {}, []
    for subject, files in commits:
        if PRIVATE_WORDS.search(subject):
            left_out.append(subject)
        else:
            groups.setdefault(area_of(files), []).append(subject)
    number = re.fullmatch(r"(\d+\.\d+\.\d+)-test(\d+)", version)
    title = f"OpenOutbreak {number.group(1)} test build {number.group(2)}" if number else f"OpenOutbreak {version}"
    out = [f"# {title}", "",
           "> DRAFT written by tools/make_release.py from the commit messages. Read it, cut it down and put it in the owner's words before it goes anywhere.", ""]
    if number:
        out += ["This is a test build, not the main release. Much of it has been seen only in pictures and tests, not played through. Your saves are",
                "kept: the first start of this version backs up your memory card.", ""]
    out += [f"## What is new since {since}", ""]
    for heading, _ in AREAS:
        if heading in groups:
            out += [f"**{heading}**", ""] + [f"- {subject}" for subject in groups[heading]] + [""]
    if not groups:
        out += ["(no commits to list)", ""]
    out += ["## Downloads", ""] + [f"- {system}: {text}" for system, text in made] + [f"- {system}: not in this build ({text})" for system, text in skipped]
    out += ["", "## Not tested, or not finished", "",
            "- (to fill in by hand: what was not played, on which systems, and what is known not to work; docs/OPENOUTBREAK_STATE.md has the list)", "",
            "## What is not in it", "",
            "No game data, no discs, and no copy of the game's code. You need your own disc: the launcher asks for it and makes the English patch from it.", ""]
    return "\n".join(out), left_out


# ---------------------------------------------------------------------------------------------------------------------------------------
# Running things

class Runner:
    def __init__(self, out, dry):
        self.out, self.dry, self.steps = Path(out), dry, []          # steps: [(name, "done" | "skipped" | "FAILED", detail)]
        self.logs = self.out / "logs"

    def note(self, name, state, detail=""):
        self.steps.append((name, state, detail))
        print(f"[{state}] {name}" + (f": {detail}" if detail else ""), flush=True)

    def run(self, name, command, heavy=False, cwd=ROOT, env=None):
        """Runs a command with its output in logs/NAME.log; raises Failed (after noting it) when it does not end with 0"""
        if heavy and SLOT.exists():
            command = [sys.executable, str(SLOT), "--"] + command
        shown = " ".join(shlex.quote(str(c)) for c in command)
        if self.dry:
            print(f"    would run: {shown}")
            return
        self.logs.mkdir(parents=True, exist_ok=True)
        log = self.logs / (re.sub(r"[^A-Za-z0-9_.-]+", "-", name) + ".log")
        started = time.time()
        with open(log, "w") as f:
            f.write(f"$ {shown}\n")
            f.flush()
            status = subprocess.run([str(c) for c in command], cwd=cwd, stdout=f, stderr=subprocess.STDOUT, env={**os.environ, **(env or {})}).returncode
        if status != 0:
            tail = [line for line in log.read_text(errors="replace").splitlines() if re.search(r"error|FAILED|fatal|Traceback", line)][-5:]
            self.note(name, "FAILED", f"status {status}; see {log}" + "".join(f"\n      {line[:200]}" for line in tail))
            raise Failed(name)
        self.note(name, "done", f"{time.time() - started:.0f} s")


def version_now():
    return re.search(r'^VERSION = "([^"]+)"', (ROOT / "tools" / "make_app.py").read_text(), re.M).group(1)


def discs():
    local = json.loads((ROOT / "local.json").read_text()) if (ROOT / "local.json").exists() else {}
    return {game: os.environ.get(f"{game.upper()}_DISC") or local.get(game, "") for game in ("file1", "file2")}


def git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args], capture_output=True, text=True).stdout


def missing_for(system):
    """Why this system cannot be made on this computer, or None"""
    need = {"mac": [(shutil.which("cmake"), "cmake"), (shutil.which("ninja"), "ninja"), ((QT_MAC / "lib").exists(), f"the universal Qt in {QT_MAC}"),
                    ((SDL_INTEL / "lib").exists(), f"the Intel SDL in {SDL_INTEL}"), ((DEPS / "macos-x86_64").exists(), f"the Intel wheels in {DEPS / 'macos-x86_64'}")],
            "windows": [(shutil.which("x86_64-w64-mingw32-gcc"), "MinGW-w64 (brew install mingw-w64)"), ((SDL_WINDOWS / "lib").exists(), f"SDL for MinGW in {SDL_WINDOWS}"),
                        ((QT_WINDOWS / "bin" / "qt-cmake").exists(), f"Qt for MinGW in {QT_WINDOWS}"), ((DEPS / "windows").exists(), f"the Windows Python in {DEPS / 'windows'}")],
            "linux": [(shutil.which("limactl"), "Lima (limactl)")]}[system]
    lacking = [name for have, name in need if not have]
    if lacking:
        return "missing: " + ", ".join(lacking)
    if system == "linux":
        check = "command -v clang patchelf cmake ninja >/dev/null && " + " && ".join(f"test -e {path}/lib" for path in LINUX_SDL.values())
        try:
            ready = subprocess.run(["limactl", "shell", LINUX_VM, "--", "bash", "-lc", check], capture_output=True, timeout=60).returncode == 0
        except (OSError, subprocess.TimeoutExpired):
            ready = False
        if not ready:
            return (f"the Linux machine \"{LINUX_VM}\" is not set up (it needs clang, patchelf, cmake, ninja and SDL 3 built in "
                    f"{' and '.join(LINUX_SDL.values())}: docs/building-linux.md)")
    return None


# ---------------------------------------------------------------------------------------------------------------------------------------
# The systems. Each returns the download(s) it made and the folders to check for private names.

def game_configure(build, d, more=()):
    return ["cmake", "-S", ".", "-B", build, "-G", "Ninja", f"-DFILE1_DISC={d['file1']}", f"-DFILE2_DISC={d['file2']}", "-DDECOMP_PORT_DIR=", "-DPS2_MOVIE_DAV1D=OFF", *more]


def make_mac(r, d, version, work, a):
    r.run("mac arm64: configure", game_configure("build", d))
    r.run("mac arm64: build", ["cmake", "--build", "build"], heavy=True)
    r.run("mac Intel: configure", game_configure("build-x86_64", d, ["-DCMAKE_OSX_ARCHITECTURES=x86_64", f"-DCMAKE_PREFIX_PATH={SDL_INTEL}"]))
    r.run("mac Intel: build", ["cmake", "--build", "build-x86_64"], heavy=True)
    r.run("mac launcher: configure", ["cmake", "-S", "launcher-qt", "-B", "build-launcher", "-G", "Ninja", f"-DCMAKE_PREFIX_PATH={QT_MAC}",
                                      "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64", "-DCMAKE_BUILD_TYPE=Release"])
    r.run("mac launcher: build", ["cmake", "--build", "build-launcher"], heavy=True)
    leave_out = ["-E", GAME_START_TESTS] if a.no_game_starts else []
    for build in ("build", "build-x86_64"):
        r.run(f"ctest in {build}", ["ctest", "--test-dir", build, "--output-on-failure", *leave_out], heavy=True)
    if a.no_game_starts:
        r.note("ctest: controls_check and ui_text_check", "skipped", "--no-game-starts (they start each game for a moment with no window)")
    r.run("the runtime's test programs: build", ["cmake", "--build", "build", "--target", "ps2_platform_test", "ps2_avetcp_test"], heavy=True)
    for name in ("ps2_platform_test", "ps2_avetcp_test"):
        found = sorted((ROOT / "build").rglob(name))
        if not r.dry and not found:
            r.note(name, "FAILED", "built but not found under build/")
            raise Failed(name)
        r.run(name, [found[0] if found else f"build/.../{name}"])
    out = work / "mac"
    r.run("mac: pack", [sys.executable, "tools/make_app.py", "qt-launcher", "--release", "--arch", "universal", "--launcher-build", "build-launcher",
                        "--python-wheels", DEPS / "macos-x86_64", "--out", out], heavy=True)
    return [out / f"OpenOutbreak-{version}-macOS.zip"], [out]


def make_windows(r, d, version, work, a):
    toolchain = work / "mingw-w64-toolchain.cmake"
    if not r.dry:
        work.mkdir(parents=True, exist_ok=True)
        toolchain.write_text(MINGW_TOOLCHAIN)
    r.run("windows: configure", game_configure("build-windows", d, [f"-DCMAKE_TOOLCHAIN_FILE={toolchain}", f"-DCMAKE_PREFIX_PATH={SDL_WINDOWS}"]))
    r.run("windows: build", ["cmake", "--build", "build-windows"], heavy=True)
    r.run("windows launcher: configure", [QT_WINDOWS / "bin" / "qt-cmake", "-S", "launcher-qt", "-B", "build-launcher-windows", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"])
    r.run("windows launcher: build", ["cmake", "--build", "build-launcher-windows"], heavy=True)
    r.note("windows: tests", "skipped", "the Windows test programs need Wine or a Windows PC (docs/RELEASING.md, Not yet checked)")
    out = work / "windows"
    r.run("windows: pack", [sys.executable, "tools/make_windows.py", "launcher", "--build", "build-windows", "--launcher-build", "build-launcher-windows",
                            "--python", DEPS / "windows", "--out", out], heavy=True)
    return [out / f"OpenOutbreak-{version}-Windows-x64.zip"], [out]


def make_linux(r, d, version, work, a):
    made, folders = [], []
    for arch, sdl in LINUX_SDL.items():
        build, launcher, out = f"build-linux-{arch}", f"build-launcher-linux-{arch}", work / f"linux-{arch}"
        toolchain = " -DCMAKE_TOOLCHAIN_FILE=$PWD/tools/linux-x86_64-clang.cmake" if arch == "x86_64" else ""
        script = (f"set -e; cd {shlex.quote(str(ROOT))}; "
                  f"cmake -S . -B {build} -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_PREFIX_PATH={sdl}{toolchain} "
                  f"-DFILE1_DISC={shlex.quote(d['file1'])} -DFILE2_DISC={shlex.quote(d['file2'])} -DDECOMP_PORT_DIR= -DPS2_MOVIE_DAV1D=OFF; cmake --build {build}; "
                  + (f"ctest --test-dir {build} --output-on-failure{' -E ' + shlex.quote(GAME_START_TESTS) if a.no_game_starts else ''}; " if arch == "arm64" else "")
                  + f"cmake -S launcher-qt -B {launcher} -G Ninja -DCMAKE_BUILD_TYPE=Release{toolchain}; cmake --build {launcher}; "
                  f"PS2_RUNTIME_DIR=$PWD/ps2-native-runtime python3 tools/make_linux.py --arch {arch} --build {build} --launcher-build {launcher} "
                  f"--sdl {sdl} --out {shlex.quote(str(out))}")
        r.run(f"linux {arch}: build, test and pack (in the Linux machine)", ["limactl", "shell", LINUX_VM, "--", "bash", "-lc", script], heavy=True)
        made.append(out / f"OpenOutbreak-{version}-Linux-{arch}.tar.gz")
        folders.append(out)
    return made, folders


MAKERS = {"mac": make_mac, "windows": make_windows, "linux": make_linux}
BUILD_FOLDERS = {"mac": ("build", "build-x86_64", "build-launcher"), "windows": ("build-windows", "build-launcher-windows"),
                 "linux": ("build-linux-arm64", "build-linux-x86_64", "build-launcher-linux-arm64", "build-launcher-linux-x86_64")}
BY_HAND = ("Still to do by hand, with the owner's yes for a game run (docs/RELEASING.md, \"Checking them\"):",
           "- each game from the title into a scenario, no window: `python3 tools/playtest.py all tests/playtest/runlist-quick.tsv --out DIR`",
           "- the launcher's own test (`launcher_test`, once a game) on each system",
           "- the Mac zip as a player gets it: unzip, `codesign --verify --deep --strict`, first launch",
           "- then, only when the owner says so: the tag, the files put on GitHub and the README's download table")


def checks_text(version, commit, steps, left_out):
    out = [f"# Checks for OpenOutbreak {version}", "", f"Made from commit {commit} on {time.strftime('%Y-%m-%d %H:%M')}. Nothing was published, tagged or pushed.", "",
           "| Step | Result | Detail |", "|---|---|---|"]
    out += [f"| {name} | {state} | {detail.splitlines()[0] if detail else ''} |" for name, state, detail in steps]
    out += ["", *BY_HAND, ""]
    if left_out:
        out += ["Commit subjects kept out of the notes (private work or housekeeping):", ""] + [f"- {s}" for s in left_out] + [""]
    return "\n".join(out)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out")
    ap.add_argument("--since", help="the notes list the commits after this tag, branch or commit (default: the newest tag)")
    ap.add_argument("--only", default=",".join(SYSTEMS), help="the systems to make: mac,windows,linux")
    ap.add_argument("--fresh", action="store_true", help="delete each system's build folders first")
    ap.add_argument("--no-game-starts", action="store_true")
    ap.add_argument("--allow-dirty", action="store_true", help="go on with changes not committed (a trial only: CHECKS.md says so)")
    ap.add_argument("--any-branch", action="store_true", help=f"go on from a commit that is not {RELEASE_BRANCH}'s (a trial only: CHECKS.md says so)")
    ap.add_argument("--dry-run", action="store_true")
    a = ap.parse_args(argv)
    wanted = [s for s in a.only.split(",") if s]
    if not wanted or any(s not in SYSTEMS for s in wanted):
        ap.error(f"--only takes {', '.join(SYSTEMS)}")
    version = version_now()
    out = Path(a.out or HOME / "Documents" / f"OpenOutbreak-release-{version}")
    work = out / "work"
    r = Runner(out, a.dry_run)
    d = discs()
    commit = git("rev-parse", "--short", "HEAD").strip()
    since = a.since or git("describe", "--tags", "--abbrev=0").strip()
    print(f"OpenOutbreak {version} from {commit} into {out}" + (" (dry run: nothing is run)" if a.dry_run else ""))
    # 1. checks first
    for game, path in d.items():
        if not path or not Path(path).is_file():
            sys.exit(f"no {game} disc image (local.json or ${game.upper()}_DISC): the builds are made from the discs")
    dirty = git("status", "--porcelain", "--untracked-files=no").strip()
    if dirty and not a.allow_dirty:
        sys.exit("there are changes not committed: a release is made from a commit (or --allow-dirty for a trial)\n" + dirty[:400])
    if dirty:
        r.note("clean checkout", "skipped", "--allow-dirty: this folder is a trial, not a release")
    line = git("rev-parse", "--verify", "--quiet", RELEASE_BRANCH).strip()
    if line != git("rev-parse", "HEAD").strip():
        if not a.any_branch:
            sys.exit(f"this checkout is not at {RELEASE_BRANCH} ({line[:7] or 'no such branch'}): a release is made from that branch (or --any-branch for a trial)")
        r.note(f"made from {RELEASE_BRANCH}", "skipped", "--any-branch: this folder is a trial, not a release")
    if not since:
        sys.exit("no tag to start the notes from: give --since")
    if out.exists() and any(out.iterdir()) and not a.dry_run:
        sys.exit(f"{out} is not empty: move it away or give another --out (nothing is overwritten)")
    systems, skipped = [], []
    for system in wanted:
        why = missing_for(system)
        if why:
            skipped.append((system, why))
            r.note(f"{system}", "skipped", why)
        else:
            systems.append(system)
    if not systems:
        sys.exit("no system can be made on this computer")
    if not a.dry_run:
        out.mkdir(parents=True, exist_ok=True)
    failed = None
    downloads, folders = [], []
    try:
        for test in sorted((ROOT / "tests").glob("test_*.py")):          # (the quick tests first: a failure stops before the long builds)
            r.run(f"python: {test.name}", [sys.executable, test], env={"PS2_RUNTIME_DIR": str(ROOT / "ps2-native-runtime")})
        for system in systems:
            if a.fresh:
                for folder in BUILD_FOLDERS[system]:
                    if not a.dry_run:
                        shutil.rmtree(ROOT / folder, ignore_errors=True)
                    r.note(f"{folder}: deleted for a fresh build", "done")
            made, packed = MAKERS[system](r, d, version, work, a)
            downloads += made
            folders += packed
        # 5. what must not be in a download
        r.run("nothing private in the tree or the packed folders", [sys.executable, "tools/release_check.py", "--tree", *folders], heavy=True)
        for download in downloads:
            if a.dry_run:
                continue
            if not download.exists():
                r.note(download.name, "FAILED", "the packing tool ended well but this file is not there")
                raise Failed(download.name)
            bad = forbidden_members(members_of(download))
            if bad:
                r.note(f"{download.name}: no disc data", "FAILED", "; ".join(f"{name} ({why})" for name, why in bad[:6]))
                raise Failed(download.name)
            r.note(f"{download.name}: no disc data", "done", f"{len(members_of(download))} files, {download.stat().st_size >> 20} MB")
            shutil.copy2(download, out / download.name)
    except Failed as stop:
        failed = str(stop)
    if a.dry_run:
        print("dry run: nothing was built, packed or written")
        return 0
    # 6. the folder
    commits = read_commits(git("log", "--no-merges", "--name-only", "--format=%x01%s", f"{since}..HEAD"))
    final = [out / p.name for p in downloads if (out / p.name).exists()]
    notes, left_out = release_notes(version, since, commits, [(p.name, f"{p.stat().st_size >> 20} MB") for p in final], skipped)
    if failed is None:
        (out / "SHA256SUMS.txt").write_text("\n".join(sha256_lines(final)) + "\n")
        (out / "RELEASE_NOTES.md").write_text(notes)
        shutil.rmtree(work, ignore_errors=True)
    (out / "CHECKS.md").write_text(checks_text(version, commit, r.steps, left_out))
    if failed is not None:
        print(f"STOPPED at: {failed}. No release was made; {out / 'CHECKS.md'} and {out / 'logs'} say why.")
        return 1
    print(f"Ready for the owner in {out}: {len(final)} downloads, SHA256SUMS.txt, RELEASE_NOTES.md (a draft), CHECKS.md. Nothing was published.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
