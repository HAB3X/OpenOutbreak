"""What the game's C reads before it is set, found while it plays: docs/UNSET.md.

The program is built so that every local starts with a mark, and it names each read that finds the mark. A place counts when it is found
with two different marks, and a new one with a third: a value of the game that happens to look like one mark does not look like the others.
"""
import re
import shutil
import subprocess
from pathlib import Path

from gamecode import BUILD, DISC, ROOT

MARKS = ("FDF7FBFE", "F8FAF9FF")         # of bytes that no letter of the game has
THIRD_MARK = "A0FD7FF9"
KNOWN = ROOT / "tests/unset_known.tsv"
FOLDER = BUILD / "unset"
OPEN = "open: "                             # a place whose effect is not known yet: the test passes, and says so each time
SOURCES = "/build/decomp/src/"


def known():
    """{(file, function): why it does no harm}"""
    rows = [line.split("\t") for line in KNOWN.read_text().splitlines() if line and not line.startswith("#")]
    return {(file, function): why for file, function, why in rows}


def reads(log):
    """{(file, function): (line, times)} of the game's own files; the first line of a function that has several."""
    found = {}
    for path, line, function, times in re.findall(r"^unset\t(\S+)\t(\d+)\t(\S+)\t(\d+)$", log, re.M):
        if SOURCES in path:
            key = path.split(SOURCES)[1], function
            before = found.get(key, (int(line), 0))
            found[key] = min(before[0], int(line)), max(before[1], int(times))
    return found


def play(command, script, mark, steps):
    folder = FOLDER / script.stem / mark
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    result = subprocess.run(["env", f"UNSET_MARK={mark}", *map(str, command), "--disc", (DISC / "disc.iso").resolve(), "--fast", "--fixed-clock",
                             "--no-window", "--original", "--steps", str(steps), "--card", folder / "card", "--pictures", folder, "--script",
                             script], capture_output=True, text=True, errors="replace")
    (folder / "log.txt").write_text(result.stdout + result.stderr)
    for memory in folder.glob("*.bin"):
        memory.unlink()
    return "script: finished" in result.stdout, reads(result.stdout)


def find(command, scripts, steps):
    """Plays the scripts. Answers (whether nothing new was found, what to say)."""
    reasons, new, met, unfinished = known(), {}, set(), []
    for script in map(Path, scripts):
        runs = [play(command, script, mark, steps) for mark in MARKS]
        unfinished += [script.stem for finished, _ in runs if not finished][:1]
        found = runs[0][1].keys() & runs[1][1].keys()
        if found - reasons.keys():          # an angle can have the value of both marks once; of three, hardly
            found &= play(command, script, THIRD_MARK, steps)[1].keys() | reasons.keys()
        met |= found
        for key in found - reasons.keys():
            new.setdefault(key, (*runs[0][1][key], script.stem))
    text = f"{len(met)} places of the game read a value before it is set, {len(met) - len(new)} of them in the list of known ones"
    text += "".join(f"\n  {file}:{line} {function}, {times} times in {script}" for (file, function), (line, times, script) in sorted(new.items()))
    text += "".join(f"\n  still open: {function} in {file}: {reasons[file, function][len(OPEN):]}" for file, function in sorted(met & reasons.keys())
                    if reasons[file, function].startswith(OPEN))
    text += "".join(f"\n  {name} did not play to its end" for name in unfinished)
    return not new and not unfinished, text
