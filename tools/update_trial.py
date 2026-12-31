"""Tries an update from one made-up version to the next, the way a player has it: a finished download is unpacked, its launcher finds the next one at a stand-in for the releases
page on the same computer (tools/stand_in_releases.py), gets it, exchanges itself and starts again. No server is asked, and no window opens on this Mac.

    python3 -I tools/update_trial.py make [SYSTEM ...]      both versions as downloads, in build/update-trial; the games as for tools/launcher.py downloads
    python3 -I tools/update_trial.py run [SYSTEM ...]       default: mac windows-x86_64 linux-arm64 linux-x86_64
"""
import os
import plistlib
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import downloads  # noqa: E402
import launcher  # noqa: E402
import linux_vm  # noqa: E402
from gamecode import BUILD, ROOT, run  # noqa: E402

TRIAL = BUILD / "update-trial"
SYSTEMS = ("mac", "windows-x86_64", "linux-arm64", "linux-x86_64")
VERSIONS = {"old": ("0.5.0", "beta"), "new": ("0.5.1", "")}
PORT = 28443
FIRST = "until home\nexpect Update to 0.5.1\npicture line\ncalm\nmouse at What\u2019s New\nclick\nuntil update\nexpect Eight characters\npicture page\nkey tap Escape\nuntil home\n"
UPDATE = "until home\nexpect Update to 0.5.1\ncalm\nmouse at Update to\nclick\n"
CASES = {                                            # what is wrong with the release: what the first launcher sees after Update
    "good": "until game\n",                          # it ends by itself, long before this would come
    "wrong-sum": "expect Couldn\u2019t Update OpenOutbreak.\npicture failed\ncalm\nmouse at Later\nclick\nwait 1\nnot Couldn\u2019t\nnot Update to\n",
    "broken-off": "expect Couldn\u2019t Update OpenOutbreak.\n",
    "does-not-start": "until game\n",
}
QUIET = ("silent", "nonsense", "other-name", "no-file")


def make(systems):
    for name, (number, stage) in VERSIONS.items():
        tree = TRIAL / name
        for file in subprocess.run(["git", "ls-files", "-co", "--exclude-standard"], cwd=ROOT, capture_output=True, text=True, check=True).stdout.splitlines():
            if (ROOT / file).is_file():
                (tree / file).parent.mkdir(parents=True, exist_ok=True)
                if not (tree / file).exists() or (tree / file).stat().st_mtime != (ROOT / file).stat().st_mtime:
                    shutil.copy2(ROOT / file, tree / file)
        project = tree / "launcher/CMakeLists.txt"
        text = re.sub(r"launcher VERSION [\d.]+", f"launcher VERSION {number}", (ROOT / "launcher/CMakeLists.txt").read_text())
        text = re.sub(r"set\(stage \w*\)", f"set(stage {stage})", text)
        project.write_text(re.sub(r"(option\(LAUNCHER_TEST_UPDATES .*) OFF\)", r"\1 ON)", text))
        kit = tree / "tools/downloads.py"            # the machine's folder for building is there for one worktree at a time
        kit.write_text(kit.read_text().replace('"build-launcher"', f'"build-launcher-trial-{name}"'))
        (tree / "build/launcher").mkdir(parents=True, exist_ok=True)
        shutil.copy2(BUILD / "launcher/make_icon", tree / "build/launcher")
        if (BUILD / "pieces-of-discs").exists():
            shutil.copy2(BUILD / "pieces-of-discs", tree / "build")
        run([sys.executable, "-I", "-c", f"import sys; sys.path.insert(0, 'tools'); import downloads; sys.exit(not downloads.main({list(systems)!r}))"], cwd=tree)


def archive(name, system):
    return next((TRIAL / name / "build/downloads").glob(f"OpenOutbreak-*-{downloads.NAMES[system]}"))


def program_in(folder, system):
    name = {"mac": "outbreak-launcher", "windows-x86_64": "OpenOutbreak.exe"}.get(system, "OpenOutbreak")
    return next(path for path in folder.rglob(name) if path.is_file())


def without_dock(app):
    """A made-up app that the system starts by itself must not show up on the Mac of somebody who works there."""
    file = app / "Contents/Info.plist"
    details = plistlib.loads(file.read_bytes())
    details["LSBackgroundOnly"] = True
    file.write_bytes(plistlib.dumps(details))
    run(["codesign", "--force", "--sign", "-", app])


def release(system, case):
    """A folder with the made-up release's file."""
    folder = TRIAL / f"releases-{system}-{case}"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir()
    source = archive("new", system)
    if system != "mac" and case != "does-not-start":
        shutil.copy2(source, folder)
        return folder
    work = folder / "work"
    downloads.unpack(source, work)
    if case == "does-not-start":
        program = program_in(work, system)
        program.write_bytes(b"#!/bin/sh\nexit 1\n" if system != "windows-x86_64" else program.with_name("swap.exe").read_bytes())       # which ends at once, without a plan
    if system == "mac":
        without_dock(work / "OpenOutbreak.app")
        subprocess.run(["zip", "-qryX", folder / source.name, *(p.name for p in sorted(work.iterdir()))], cwd=work, check=True)
    else:
        run(["tar", "-czf", folder / source.name, "-C", work, *(p.name for p in work.iterdir())] if source.suffix == ".gz" else
            ["sh", "-c", f"cd '{work}' && zip -qrX '{folder / source.name}' *"])
    shutil.rmtree(work)
    return folder


def try_one(system, case):
    folder = TRIAL / f"player {system} {case}"
    shutil.rmtree(folder, ignore_errors=True)
    downloads.unpack(archive("old", system), folder / "Games")
    program = program_in(folder / "Games", system)
    root = folder / "Games/OpenOutbreak.app" if system == "mac" else program.parent
    if system == "mac":
        without_dock(root)
    else:
        (root / "my disc.iso").write_text("the player's own")
    for name in ("data/file1/saves", "pictures", "home", "empty"):
        (folder / name).mkdir(parents=True)
    (folder / "data/file1/saves/save").write_text("a save")
    (folder / "data/launcher.ini").write_text("[disc1]\npath=/nowhere/file1.iso\n")
    fault = case if case in ("wrong-sum", "broken-off", *QUIET) else ""
    releases = release(system, case)
    (folder / "first.txt").write_text("until home\nwait 4\nnot Update to\nnot Couldn\u2019t\n" if case in QUIET else (FIRST if case == "wrong-sum" else "") + UPDATE + CASES[case])
    (folder / "second.txt").write_text("until home\ntell all\npicture after\nwait 3\n")
    _, before, path = launcher.starters(system, folder / "home")[0]
    options = ["--data", path(folder / "data"), "--desktop", path(folder / "home"), "--search", path(folder / "empty"), "--pictures", path(folder / "pictures")]
    script = [sys.executable, "-I"] if system == "mac" else [*linux_vm.SHELL, "python3", "-I"]
    server = subprocess.Popen([*script, str(ROOT / "tools/stand_in_releases.py"), str(releases), str(PORT), *filter(None, [fault])], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    given = server.stdout.readline().strip().split(" ", 1)
    settings = [f"OPENOUTBREAK_TEST_UPDATES={given[0]} {path(given[1])}", "OPENOUTBREAK_TEST_NEXT=" + "|".join(["--events", path(folder / "second.txt"), *options])]
    command = ["env", *settings, *before] if system == "mac" else [*before[:len(linux_vm.SHELL) + 1], *settings, *before[len(linux_vm.SHELL) + 1:]]
    try:
        first = subprocess.run([str(c) for c in (*command, program, "--events", path(folder / "first.txt"), *options)], capture_output=True, text=True, errors="replace", timeout=400)
        for _ in range(900):                         # the exchange goes on without it
            ended = not list((folder / "Games").glob(".*.update"))
            if ended and (case in QUIET or fault or (folder / "pictures/after.png").exists()):
                break
            time.sleep(0.1)
    finally:
        asked = server.communicate()[0]              # which ends its input
    seen = version_of(root, system)
    wanted = "new" if case == "good" else "old"
    faults = []
    if seen != wanted:
        faults.append(f"the {seen} version is there")
    if system != "mac" and (not (root / "my disc.iso").exists() or (root / "my disc.iso").read_text() != "the player's own"):
        faults.append("the player's own file is gone")
    if (folder / "data/file1/saves/save").read_text() != "a save":
        faults.append("the save is gone")
    if left := [p.name for p in (folder / "Games").iterdir() if p != root and p.name != "recomplauncher.json"]:
        faults.append(f"left behind: {left}")
    if case in ("good", "does-not-start") and not (folder / "pictures/after.png").exists():
        faults.append("the launcher did not start again")
    if (case in QUIET or fault) and first.returncode:
        faults.append(f"exit {first.returncode}")
    if any("| OpenOutbreak" not in line for line in asked.splitlines()):
        faults.append("a request without the plain name")
    print(f"{'FAIL' if faults else 'PASS'}: {system}: {case}" + "".join(f"\n  {fault}" for fault in faults) + (f"\n{(first.stdout + first.stderr)[-1500:]}\n{asked}" if faults else ""), flush=True)
    return not faults


def version_of(root, system):
    if not root.exists():
        return "missing"
    same = [name for name in VERSIONS if whole(root) == VERSIONS[name][0]] if system == "mac" else [name for name in VERSIONS if VERSIONS[name][0] in (root / "README.txt").read_text()]
    return same[0] if same else "unknown"


def whole(app):
    return plistlib.loads((app / "Contents/Info.plist").read_bytes())["CFBundleShortVersionString"]


def main():
    what, systems = (sys.argv[1] if len(sys.argv) > 1 else ""), [word for word in sys.argv[2:] if word in SYSTEMS] or SYSTEMS
    cases = [word for word in sys.argv[2:] if word in CASES or word in QUIET]
    if what == "make":
        make(systems)
    elif what == "run":
        sys.exit(not all([try_one(system, case) for system in systems for case in cases or ("good", "wrong-sum", "broken-off")]))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
