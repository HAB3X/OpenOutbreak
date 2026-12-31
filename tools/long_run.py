"""Plays the first scenario for a long time with made-up presses, to find what stops the port and whether its memory grows.

The presses come from a number, so a run that stops can be repeated (`chance` in tests/scripts/README.md). Every 30 seconds of the game our
character goes to the next room, by the game's own change of room. So that the play goes on they get their health back and lose the virus
several times in between; everything else is the game's. Our side of the program is built with checks for bad memory use and undefined
behaviour. A run counts only if the time was really played, in all the rooms asked for.
"""
import os
import re
import subprocess
import time

from gamecode import BUILD, DISC, ROOT

FOLDER = BUILD / "long-run"
STEPS_A_MINUTE = 1800
STAY = 900                       # steps in a room
GIFTS = 6                        # of health in that time
HEALTH = "477314&FFFF=8FC,47797C=0,477970&FF=0"      # gPlayers[0]: hp, virus, status' lowest byte (poison, bleeding, dying)
LEAST_PLAYED = 0.9               # of the steps asked for; scenes and loading take the rest
WARM = 0.3                       # of the run: by then all that is loaded once has been
# MB, from the peak in the first half of what follows to the peak in the second. One look alone says little: over an hour without growth it went
# up and down between 232 and 286 with the rooms. The leak of 29 December added 200 in half an hour.
MOST_GROWTH = 40
ENOUGH_TO_JUDGE = 10             # minutes; in fewer, not every room has come round again
LOOKS = 10                       # seconds between two looks at the memory


def changes():
    """(the orders that change to a room, the room) for each room that tests/scenario/rooms.txt changes to."""
    asked = re.findall(r"^(set .*3065B2&FFFF=(\w+).*)$", (ROOT / "tests/scenario/rooms.txt").read_text(), re.M)
    return [(f"wait 48BF60&FF=2\n{order}\nwait 3065AC&FFFF={room},48BF60&FF=2,3065A8&FF=0\n", room) for order, room in asked]


def script(minutes, seed):
    """Answers (the file, the rooms it goes to)."""
    turns, rooms = [(ROOT / "tests/scenario/bar.txt").read_text().split("state first-step")[0]], set()
    all_changes = changes()
    for turn in range(minutes * STEPS_A_MINUTE // STAY):
        order, room = all_changes[turn % len(all_changes)]
        rooms.add(room)
        turns.append(order + f"state came-{turn}\n" + "".join(f"chance {seed * 1000 + turn * GIFTS + n} {STAY // GIFTS}\nset {HEALTH}\n" for n in range(GIFTS)))
        turns.append(f"state turn-{turn}\npress cross\nsteps 20\npress cross\nsteps 20\n")          # out of a menu that may be open
    file = FOLDER / f"seed-{seed}.txt"
    file.write_text("".join(turns))
    return file, rooms


def memory_of(process):
    """In MB, with what the system has put aside to make room; None once the program has ended."""
    text = subprocess.run(["/usr/bin/footprint", "-f", "bytes", "-p", str(process.pid)], capture_output=True, text=True).stdout
    size = re.search(r"phys_footprint: (\d+) B", text)
    return int(size[1]) >> 20 if size else None


def judge(text, ended_well, minutes, rooms, sizes):
    """Answers (whether all went well, what was seen)."""
    played = max(map(int, re.findall(r"state turn-\d+ game: phase \w+2, steps played (\d+)", text)), default=0)
    seen = set(re.findall(r"state came-\d+ character 0: kind \w+, room (\w+)", text))        # he may leave by a door before his time is up
    wrong = []
    if "script: finished" not in text or not ended_well:
        wrong.append("it stopped")
    if "runtime error" in text:
        wrong.append("undefined behaviour")
    if played < minutes * STEPS_A_MINUTE * LEAST_PLAYED:
        wrong.append("not all of the time was played")
    if missing := rooms - seen:
        wrong.append(f"never reached: rooms {', '.join(sorted(missing))}")
    warm = sizes[int(len(sizes) * WARM):]
    half, memory = len(warm) // 2, "memory not judged in so short a run"
    if minutes >= ENOUGH_TO_JUDGE:
        first, second = max(warm[:half], default=0), max(warm[half:], default=0)
        memory = f"memory at most {first} MB in the first half, {second} MB in the second"
        if not first or second - first > MOST_GROWTH:
            wrong.append("memory grows" if first else "memory was never measured")
    return not wrong, (f"{played} steps played ({played / STEPS_A_MINUTE:.1f} minutes) in {len(seen)} rooms; {memory}"
                       f"{'; WRONG: ' + ', '.join(wrong) if wrong else ''}")


def run(command, minutes, seed):
    """Answers (whether all went well, what to say)."""
    FOLDER.mkdir(parents=True, exist_ok=True)
    log, card = FOLDER / f"seed-{seed}.log", FOLDER / f"card-{seed}"
    subprocess.run(["rm", "-rf", card], check=True)
    file, rooms = script(minutes, seed)
    arguments = [*command, "--disc", (DISC / "disc.iso").resolve(), "--fast", "--fixed-clock", "--no-window", "--original", "--card", card,
                 "--pictures", FOLDER, "--script", file]
    sizes, looked = [], 0
    # Freed memory is held back a while, to catch a late use of it; with the usual 256 MB of it that would look like growth.
    checks = {**os.environ, "ASAN_OPTIONS": "quarantine_size_mb=16"}
    with open(log, "w") as out:
        process = subprocess.Popen([str(a) for a in arguments], stdout=out, stderr=subprocess.STDOUT, env=checks)
        while process.poll() is None:
            if time.monotonic() - looked >= LOOKS and (size := memory_of(process)):
                sizes.append(size)
                looked = time.monotonic()
            time.sleep(0.5)
    text = log.read_text(errors="replace")
    good, seen = judge(text, process.returncode == 0, minutes, rooms, sizes)
    end = "" if good else f"\n  {log}\n" + "\n".join(line[:200] for line in text.splitlines() if " item " not in line and "stream " not in line)[-3000:]
    return good, f"{minutes} minutes of made-up presses, seed {seed}: {seen}{end}"
