#!/usr/bin/env python3
"""The automated playthrough test: starts a game with no window and no sound, takes it into a scenario (and a room), plays it with random or
scripted input, and says whether it passed.

    playtest.py list [--game file1|file2] [--rooms] [--quick] [--seconds N]   the run list, one run a line, on standard output
    playtest.py run GAME SCENARIO [options]                              one run
    playtest.py all LIST.tsv --out DIR [--game G] [--only TEXT] [--resume]   every run of a list, one game at a time
    playtest.py missed DIR                                               a list of room runs for the rooms the tours in DIR did not reach
    playtest.py sheet DIR                                                the picture sheets and report.md of DIR made again

GAME is file1 or file2. A run needs only that game's disc (local.json, or $FILE1_DISC / $FILE2_DISC); `all` skips the runs of a game whose
disc or program is not there and says so. SCENARIO is the scenario's number (config/file3.toml lists the eleven): File 1's are 1, 2, 28,
35 and 41, File 2's are 20, 40, 10, 26, 15 and 6. A number is not a place in the select: `run file2 1` is refused, because scenario 1 is
File 1's and File 2's disc has no scripts for it (started anyway, File 2 runs a script pointer that was never set and stops).

Options of `run` (the columns of a list line are the same words):
  --kind play     from the scenario's start (or --room), input for --seconds
         tour     every room the doors reach, --stay seconds in each (the player is put in each door in turn)
         force    the player's and the enemies' action numbers set one after another (--player A-B, --enemy A-B, hexadecimal; --per seconds each)
  --room N        start in room N. --warp start: the scenario's opening records say that room (a small patch, built from the disc).
                  --warp doors: the player is put in the doors that lead there from the start room. The default (auto) is start when
                  the scenario has such records and doors when it has none (four scenarios have none).
  --seed N        random input from this seed (default 1; the same seed gives the same presses). --steps FILE: scripted input instead.
  --seconds N     how long the play lasts on the clock (default 120). --limit N: the whole run's time limit (default 600); the game is
                  stopped when it runs out.
  --classic       the Classic pass: the scenario is started with the "Classic (PS2)" row on (the Original gate, src/original.h), so the
                  untouched game is what is played; the run checks the gate came on
  --mortal        do not refill the player's health (by default it is refilled so a run is not ended by a death)
  --out DIR --build DIR --scale N

What a run can end as: PASS; CRASH (the program ended or said "fatal"); HANG (the game's frame counter stopped, or no answer, or the time
limit ran out); STUCK (the menus did not lead into the scenario, the wrong scenario or room came up, a door did not open, or play did not
come back); MISSING (the log names a file the disc does not have). A forced-action run that fails ends as FORCED: an action number the
game itself never uses can stop the original game too, so those are for a person to look at, not counted with the others.
Each run's folder holds game.log, shots/, sheet.png (the pictures on one page) and result.json; `all` writes report.md and report.tsv.

Nothing here starts a game unless `run` or `all` is called. Wrap those in the shared game slot:
    python3 ~/Developer/outbreak-decomp/scratch-search/slot.py -k game -n 3 -- python3 tools/playtest.py all tests/playtest/runlist.tsv --out DIR
"""
import argparse
import json
import os
import random
import re
import shutil
import signal
import struct
import subprocess
import sys
import threading
import time
from collections import deque
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
os.environ.setdefault("PS2_RUNTIME_DIR", str(ROOT / "ps2-native-runtime"))       # (tools/bh_archive.py finds its disc reader there)
sys.path.insert(0, str(ROOT / "tools"))

GAMES = ("file1", "file2")
# Where each game keeps what a run reads. The records' fields are src/partner_ai.cpp's Layout; the frame counter is tools/replay_run.py's;
# the stage (the scenario's number, a halfword) sits two bytes before the room (docs/agent-notes-sound2.md).
MEMORY = {"file1": dict(player=0x476DD0, hp=0x544, room=0x3065AC, frames=0x23BA98, enemies=0x3FFCA0, enemy_size=0xD90),
          "file2": dict(player=0x47BD30, hp=0x540, room=0x3137BC, frames=0x24ACA0, enemies=0x403DB0, enemy_size=0xDB0)}
ENEMY_COUNT = 50
POSITION = 0x38          # three floats: x, y, z
ACTION = 0x08            # four bytes: what the record is doing (the class of routine, the action's number, two more)
# src: github.com/GalaxyNostalgia/Outbreak-PC tools/dev/force_actions.py (CC0): an action is forced by storing (1, number, 0, 0) there
ACTION_CLASS = 1
# File 2's byte the scenario select writes the chosen scenario's number to (tools/file3_probe.py: measured)
FILE2_CHOSEN_SCENARIO = 0x308073
# The scenario selects' order, for the presses of Right. File 2's is measured for four (tools/bh_autoplay.py); File 1's is the order its
# select shows them in and is NOT measured: a run checks the scenario that came up and ends as STUCK when it is another.
FILE1_ORDER = (1, 2, 28, 35, 41)
VERDICTS = ("PASS", "MISSING", "STUCK", "HANG", "CRASH")          # least to most serious
KNOWN_LINES = ROOT / "tests" / "playtest" / "known_log_lines.txt"


class Stopped(Exception):
    """The run cannot go on: (verdict, what happened)"""

    def __init__(self, verdict, reason):
        super().__init__(reason)
        self.verdict, self.reason = verdict, reason


# ---------------------------------------------------------------------------------------------------------------------------------------
# Input: random (by seed) and scripted. An action is a list of (control line, seconds to wait after it).

MOVES = ("W", "W", "W", "W", "A", "D", "S")
HOLDS = (0.3, 0.7, 1.0, 2.5, 5.0)


def random_actions(seed):
    """An endless series of actions from a seed. The mix (mostly moving, often the action button, now and then the ad-lib, the pause, an
    attack with the weapon ready, the status screen) follows the upstream port's random runs.
    src: github.com/GalaxyNostalgia/Outbreak-PC tools/dev/session/rnd.py (CC0); the keys are this port's default bindings (src/controls.cpp)"""
    r = random.Random(seed)
    while True:
        k = r.random()
        if k < 0.62:
            move, hold = r.choice(MOVES), r.choice(HOLDS)
            keys = f"Left_Shift+{move}" if r.random() < 0.35 else move
            yield [(f"key {keys} {hold}", hold + r.choice((0.1, 0.5, 1.5)))]
        elif k < 0.85:
            yield [("key E 0.3", r.choice((0.5, 1.2, 2.0)))]
        elif k < 0.90:
            yield [("key Space 0.3", 1.0)]
        elif k < 0.92:
            yield [("key Escape 0.3", 1.2), ("key Down 0.3", 0.7), ("key Escape 0.3", 1.2)]          # the pause menu, and out of it
        elif k < 0.96:
            yield [("key Q 2.0", 1.0), ("key E 0.3", 1.5)]                                         # ready the weapon, attack
        else:
            yield [("key Tab 0.3", 1.3), ("key Down 0.3", 0.7), ("key Right 0.3", 0.7), ("key Tab 0.3", 1.3)]      # the status screen


def scripted_actions(text):
    """The actions of a steps file, one a line:
        key NAMES [HOLD] [WAIT]     a key press (names as bindings.txt has them, + between keys held together, _ for a space)
        stick X Y [HOLD] [WAIT]     the left stick
        wait SECONDS
        snap NAME                   a picture
        put X Z [Y]                 the player put at that place
        poke ADDRESS VALUE [BYTES]  a store into the game's memory (hexadecimal)
        raw COMMAND...              any line of the runtime's --control
    Blank lines and lines starting with # are skipped."""
    actions = []
    for number, line in enumerate(text.splitlines(), 1):
        words = line.split("#")[0].split()
        if not words:
            continue
        verb, rest = words[0], words[1:]
        try:
            if verb == "key":
                hold = float(rest[1]) if len(rest) > 1 else 0.3
                actions.append([(f"key {rest[0]} {hold}", hold + (float(rest[2]) if len(rest) > 2 else 0.5))])
            elif verb == "stick":
                hold = float(rest[2]) if len(rest) > 2 else 0.5
                actions.append([(f"stick {float(rest[0])} {float(rest[1])} {hold}", hold + (float(rest[3]) if len(rest) > 3 else 0.2))])
            elif verb == "wait":
                actions.append([("", float(rest[0]))])
            elif verb == "snap":
                actions.append([(f"snap {rest[0]}", 1.0)])
            elif verb == "put":
                actions.append([("put " + " ".join(str(float(v)) for v in rest[:3]), 0.5)])
            elif verb == "poke":
                actions.append([(f"poke {int(rest[0], 16):x} {int(rest[1], 16):x} {int(rest[2]) if len(rest) > 2 else 4}", 0.2)])
            elif verb == "raw" and rest:
                actions.append([(" ".join(rest), 0.5)])
            else:
                raise ValueError("no such step")
        except (IndexError, ValueError) as error:
            raise ValueError(f"steps line {number} ({line.strip()!r}): {error}") from None
    return actions


# ---------------------------------------------------------------------------------------------------------------------------------------
# Doors

def path_by_doors(graph, start, goal, closed=()):
    """The doors to stand in to get from room `start` to room `goal`: [(room entered, (x, z, y))], [] when already there, None when no
    doors lead there. `graph` is {room: [(room it leads to, place)]}; `closed` holds (from, to) pairs not to try."""
    if start == goal:
        return []
    came = {start: None}
    queue = deque([start])
    while queue:
        room = queue.popleft()
        for to, place in graph.get(room, []):
            if to in came or to not in graph or (room, to) in closed:
                continue
            came[to] = (room, place)
            if to == goal:
                hops = []
                while came[to] is not None:
                    before, where = came[to]
                    hops.append((to, where))
                    to = before
                return hops[::-1]
            queue.append(to)
    return None


def next_unseen(graph, current, seen, closed):
    """The nearest room not yet seen that doors lead to from `current`, with the doors to it: (room, hops), or None"""
    best = None
    for room in sorted(graph):
        if room in seen:
            continue
        hops = path_by_doors(graph, current, room, closed)
        if hops and (best is None or len(hops) < len(best[1])):
            best = (room, hops)
    return best


# ---------------------------------------------------------------------------------------------------------------------------------------
# The log

FATAL = re.compile(r"\bfatal: (.*)")
NOT_FOUND = re.compile(r"(cdvd search file: .* not found|\b(?:cannot open|no such file|missing file)\b.*)", re.I)
NOT_DONE = re.compile(r"\[ps2\] (.*(?:not done|isn't one of|unknown).*)")


def known_lines(path=KNOWN_LINES):
    """The log lines known to be harmless (regular expressions, one a line): lines the original game also causes, each with its reason"""
    if not Path(path).exists():
        return []
    return [re.compile(line.split("\t")[0]) for line in Path(path).read_text().splitlines() if line.strip() and not line.startswith("#")]


def read_log(text, known=()):
    """What a game's log says went wrong: {"fatal": [...], "missing": [...], "notes": [...]}, each line once, the known harmless ones left out"""
    found = {"fatal": [], "missing": [], "notes": []}
    for line in text.splitlines():
        if any(k.search(line) for k in known):
            continue
        for key, pattern in (("fatal", FATAL), ("missing", NOT_FOUND), ("notes", NOT_DONE)):
            m = pattern.search(line)
            if m:
                if m.group(1) not in found[key]:
                    found[key].append(m.group(1))
                break
    return found


def verdict_of(problems):
    """The most serious verdict of a run's problems [(verdict, text)]; PASS when there are none"""
    return max((p[0] for p in problems), key=VERDICTS.index, default="PASS")


# ---------------------------------------------------------------------------------------------------------------------------------------
# The game

class Game:
    """One game, no window, no sound, driven through the runtime's --control FIFO. Its process group is ended when `limit` seconds are up."""

    def __init__(self, game, folder, build, limit, scale=1, patches=(), options=()):
        self.game, self.folder = game, Path(folder)
        self.fifo, self.log = self.folder / "c", self.folder / "game.log"
        self.timed_out, self._read, self._text = False, 0, ""
        shutil.rmtree(self.folder, ignore_errors=True)
        (self.folder / "card").mkdir(parents=True)
        (self.folder / "shots").mkdir()
        (self.folder / "card" / "options.txt").write_text("pause_in_background = 0\n" + "".join(f"{line}\n" for line in options))
        command = [str(Path(build) / f"biohazard-{game}"), "--disc", disc_of(game), "--headless", "--mute", "--scale", str(scale), "--fps",
                   "--run-seconds", str(int(limit) + 60), "--control", str(self.fifo), "--snapshots", str(self.folder / "shots"),
                   "--memcards", str(self.folder / "card"), "--settings", str(self.folder / "card")]
        for patch in patches:
            command += ["--patch", str(patch)]
        with open(self.log, "w") as log:
            self.process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        self._timer = threading.Timer(limit, self._time_up)
        self._timer.daemon = True
        self._timer.start()
        for _ in range(600):
            if self.fifo.exists():
                return
            if self.process.poll() is not None:
                break
            time.sleep(0.1)
        self.quit()
        raise Stopped("CRASH", "the game did not start (no control FIFO); see game.log")

    def _time_up(self):
        self.timed_out = True
        self.kill()

    def alive(self):
        return self.process.poll() is None

    def send(self, line):
        if not line:
            return
        for _ in range(40):          # (the FIFO has no reader for a moment between two lines, and for good once the game has ended)
            try:
                fd = os.open(self.fifo, os.O_WRONLY | os.O_NONBLOCK)
                os.write(fd, (line + "\n").encode())
                os.close(fd)
                return
            except OSError:
                if not self.alive():
                    break
                time.sleep(0.05)
        if not self.alive():
            raise Stopped("HANG" if self.timed_out else "CRASH", "the game ended" + (" (time limit)" if self.timed_out else ""))
        raise Stopped("HANG", "the game stopped reading its control FIFO")

    def key(self, keys, hold=0.3, wait=0.0):
        self.send(f"key {keys.replace(' ', '_')} {hold}")
        time.sleep(hold + 0.35 + wait)

    def _new_log(self):
        with open(self.log, "rb") as f:
            f.seek(self._read)
            data = f.read()
        self._read += len(data)
        return data.decode(errors="replace")

    def peek(self, address, words=1):
        self._text = self._text[-400:] + self._new_log()
        mark = len(self._text)
        self.send(f"peek {address:x} {words}")
        tag = f"peek {address:08x}:"
        for _ in range(100):
            time.sleep(0.05)
            self._text += self._new_log()
            at = self._text.find(tag, mark)
            if at >= 0 and "\n" in self._text[at:]:
                return [int(w, 16) for w in self._text[at + len(tag):].split("\n")[0].split()]
            if not self.alive():
                break
        if not self.alive():
            raise Stopped("HANG" if self.timed_out else "CRASH", "the game ended" + (" (time limit)" if self.timed_out else ""))
        raise Stopped("HANG", f"no answer to peek {address:x} in 5 s")

    def kill(self):
        if self.alive():
            try:
                os.killpg(self.process.pid, signal.SIGKILL)          # (this run's own process group)
            except ProcessLookupError:
                pass

    def quit(self):
        self._timer.cancel()
        if self.alive():
            try:
                self.send("quit")
            except Stopped:
                pass
            try:
                self.process.wait(10)
            except subprocess.TimeoutExpired:
                self.kill()
        self.process.wait()
        return self.process.returncode


def disc_of(game):
    return os.environ.get(f"{game.upper()}_DISC") or json.loads((ROOT / "local.json").read_text()).get(game, "")


def can_run(game, build):
    """None, or why this game cannot be run here"""
    program = Path(build) / f"biohazard-{game}"
    if not program.exists():
        return f"{program} is not built"
    try:
        disc = disc_of(game)
    except (OSError, ValueError):
        disc = ""
    if not disc or not Path(disc).exists():
        return f"no {game} disc (local.json or ${game.upper()}_DISC)"
    return None


# ---------------------------------------------------------------------------------------------------------------------------------------
# Reading and writing the game's memory (a `game` here is anything with peek and send: the tests use a stand-in)

def floats(game, address, count):
    return [struct.unpack("<f", struct.pack("<I", w))[0] for w in game.peek(address, count)]


def float_hex(value):
    return f"{struct.unpack('<I', struct.pack('<f', value))[0]:08x}"


def state(game):
    """Where the game is: the scenario and room it says, the player's place and health, the game's frame counter"""
    m = MEMORY[game.game]
    stage = game.peek(m["room"] - 4)[0] >> 16
    room = game.peek(m["room"])[0] & 0xFF
    x, y, z = floats(game, m["player"] + POSITION, 3)
    hp = game.peek(m["player"] + m["hp"])[0]
    signed = lambda v: v - 0x10000 if v & 0x8000 else v          # noqa: E731
    return {"scenario": stage, "room": room, "x": round(x, 1), "y": round(y, 1), "z": round(z, 1), "hp": signed(hp & 0xFFFF),
            "hp_max": signed(hp >> 16), "frames": game.peek(m["frames"])[0]}


def put_player(game, x, z, y=None):
    at = MEMORY[game.game]["player"] + POSITION
    game.send(f"poke {at:x} {float_hex(x)}")
    game.send(f"poke {at + 8:x} {float_hex(z)}")
    if y is not None:
        game.send(f"poke {at + 4:x} {float_hex(y)}")


def refill_health(game, now):
    if 0 < now["hp_max"] and now["hp"] < now["hp_max"]:
        m = MEMORY[game.game]
        game.send(f"poke {m['player'] + m['hp']:x} {now['hp_max']:x} 2")


def active_enemies(game):
    m = MEMORY[game.game]
    records = [m["enemies"] + i * m["enemy_size"] for i in range(ENEMY_COUNT)]
    return [r for r in records if game.peek(r)[0] & 0xFF]


def force_action(game, record, number):
    game.send(f"poke {record + ACTION:x} {ACTION_CLASS | number << 8:x}")


def action_of(game, record):
    return list(struct.pack("<I", game.peek(record + ACTION)[0]))


def do(game, action, sleep=time.sleep):
    for line, wait in action:
        if line.startswith("put "):
            x, z, *y = (float(v) for v in line.split()[1:])
            put_player(game, x, z, y[0] if y else None)
        else:
            game.send(line)
        sleep(wait)


# ---------------------------------------------------------------------------------------------------------------------------------------
# The parts of a run. Each takes the game, the run's settings and `note` (a function taking a line for the run's own log); `sleep` and
# `clock` can be replaced (the tests run these against a stand-in game with no waiting).

class Watch:
    """Keeps an eye on the game between actions: the frame counter must move (HANG), play must come back (STUCK), health is refilled"""

    def __init__(self, game, in_play, nudge, note, mortal=False, hang=20.0, stuck=90.0, clock=time.time):
        self.game, self.in_play, self.nudge, self.note, self.mortal = game, in_play, nudge, note, mortal
        self.hang, self.stuck, self.clock = hang, stuck, clock
        self.frames, self.moved, self.played = None, clock(), clock()
        self.rooms, self.samples = [], []

    def look(self):
        now = state(self.game)
        t = self.clock()
        if now["frames"] != self.frames:
            self.frames, self.moved = now["frames"], t
        elif t - self.moved > self.hang:
            raise Stopped("HANG", f"the game's frame counter stood at {now['frames']} for {self.hang:.0f} s (room {now['room']})")
        if self.in_play(self.game):
            self.played = t
            if not self.mortal:
                refill_health(self.game, now)
        elif t - self.played > self.stuck:
            raise Stopped("STUCK", f"play did not come back for {self.stuck:.0f} s (room {now['room']})")
        else:
            self.nudge(self.game)
        if not self.rooms or self.rooms[-1] != now["room"]:
            self.rooms.append(now["room"])
            self.note(f"room {now['room']}")
        self.samples.append(now)
        return now


def play_for(game, watch, actions, seconds, snap_every, name="play", sleep=time.sleep, clock=time.time):
    """Input for `seconds`, a picture every `snap_every`; returns how many actions were done"""
    start, shot, done = clock(), 0, 0
    for action in actions:
        if clock() - start >= seconds:
            break
        now = watch.look()
        if (clock() - start) // snap_every >= shot:
            game.send(f"snap {name}_{shot:02d}_room{now['room']}")
            shot += 1
        do(game, action, sleep)
        done += 1
    return done


def tour(game, watch, graph, actions, stay, hop_wait, note, budget, sleep=time.sleep, clock=time.time):
    """Every room the doors reach, nearest first: the player is put in a door, the room the game then says is read, and `stay` seconds are
    played there. A door that does not change the room is not tried again. Returns (rooms seen, doors that did not open).
    src: github.com/GalaxyNostalgia/Outbreak-PC tools/dev/session/rooms.py (CC0): the method (exits of the room, warp, stay, seen and bad)"""
    start = clock()
    seen, closed = set(), set()
    current = watch.look()["room"]
    seen.add(current)
    play_for(game, watch, actions, stay, stay, f"room{current:02d}", sleep, clock)
    while clock() - start < budget:
        current = watch.look()["room"]
        seen.add(current)
        target = next_unseen(graph, current, seen, closed)
        if target is None:
            break
        to, place = target[1][0]
        put_player(game, place[0], place[1], place[2])
        sleep(hop_wait)
        after = watch.look()["room"]
        if after != to:
            closed.add((current, to))          # (not tried again, so the tour always ends)
            note(f"door from room {current} to room {to} " + ("did not open" if after == current else f"led to room {after}"))
        if after == current:
            continue
        if after not in seen:
            seen.add(after)
            play_for(game, watch, actions, stay, stay, f"room{after:02d}", sleep, clock)
    return seen, closed


def force_actions(game, watch, player, enemy, per, note, sleep=time.sleep):
    """Each action number in turn stored in the player's record (`player`, a range) and in every active enemy's (`enemy`), `per` seconds
    each; what the record's action was afterwards is noted. Returns the numbers done as [("player" or "enemy", number)]."""
    m = MEMORY[game.game]
    done = []
    for who, numbers in (("player", player), ("enemy", enemy)):
        for number in numbers:
            watch.look()
            records = [m["player"]] if who == "player" else active_enemies(game)
            if not records:
                note(f"{who} action {number:02X}: no record to force")
                continue
            for record in records:
                force_action(game, record, number)
            note(f"{who} action {number:02X} forced on {len(records)}")
            game.send(f"snap force_{who}_{number:02X}")
            sleep(per)
            note(f"{who} action {number:02X}: ended as {action_of(game, records[0])}")
            done.append((who, number))
    return done


# ---------------------------------------------------------------------------------------------------------------------------------------
# Into a scenario (the menus), with what is measured kept apart from what is not

CLASSIC_OPTION = "Difficulty: Classic (PS2) = On"
CLASSIC_LOG = "[original] the untouched game is on for this scenario"          # (src/original.cpp says so as the gate comes on)
# The Classic pass: the gate comes on only for a scenario started from the Custom page of the difficulty box (src/native_settings.cpp), so
# the last presses are Down to the Custom box (under the game's two or four), confirm to open its page, START to play. NOT measured in a
# run: the run looks for CLASSIC_LOG and ends as STUCK when the gate did not come on.
CLASSIC_KEYS = [("Down", 0.6)] * 4 + [("E", 2), ("Tab", 10)]


def not_its_scenario(game, scenario):
    """None, or why `game` cannot start scenario number `scenario`: it is not one of that game's own (config/file3.toml)"""
    own = [(number, title) for source, number, title in scenarios() if source == game]
    if any(number == scenario for number, _ in own):
        return None
    other = [f" (it is {source}'s {title})" for source, number, title in scenarios() if number == scenario]
    return (f"{game} has no scenario {scenario}{other[0] if other else ''}: its scenarios are "
            + ", ".join(f"{number} {title}" for number, title in own))


def menu_keys(game, scenario, classic=False):
    """The presses from the title menu into a scenario with the first character, and the options the run needs"""
    import bh_autoplay as A
    # File 2's select is told the scenario by a store into its own byte: a number the disc has no scenario for must never get there
    why = not_its_scenario(game, scenario)
    if why:
        raise ValueError(why)
    options = [CLASSIC_OPTION] if classic else []
    if game == "file2":
        keys = A.keys_for("file2:1")                   # (Wild Things, measured; any other is chosen by the select's own byte once it has confirmed)
        if scenario != 40:
            keys = keys[:4] + [lambda r: (r.send(f"poke {FILE2_CHOSEN_SCENARIO:x} {scenario:x} 1"), time.sleep(0.5))] + keys[4:]
        return (keys[:-2] + CLASSIC_KEYS if classic else keys), options          # (its last two: Up to Easy, confirm)
    keys = list(A.KEYS["bar"])
    if scenario != 1:
        # File 1 opens only its first scenario on a new card: the port's own "Unlock everything" row opens the rest
        keys = keys[:2] + [("Right", 3)] * FILE1_ORDER.index(scenario) + keys[2:]
        options.append("Comfort: Unlock everything = On")
    return (keys[:-1] + CLASSIC_KEYS if classic else keys), options


def enter(game, scenario, settle, classic=False):
    """From boot through the menus into play; the scenario that came up is checked, and with `classic` that the Original gate came on"""
    import ai_scenario as S
    keys, _ = menu_keys(game.game, scenario, classic)
    try:
        S.through_menus(game, keys)
    except RuntimeError as error:
        if not game.alive():
            raise Stopped("HANG" if game.timed_out else "CRASH", f"the game ended in the menus ({error})") from None
        raise Stopped("STUCK", str(error)) from None
    time.sleep(settle)
    now = state(game)
    if now["scenario"] != scenario:
        raise Stopped("STUCK", f"scenario {now['scenario']} came up, not {scenario} (the menu presses for it are not right)")
    if classic and CLASSIC_LOG not in game.log.read_text(errors="replace"):
        raise Stopped("STUCK", "the Classic (PS2) gate did not come on (the presses to the Custom page's START are not right)")
    return now


def door_graph(game, scenario):
    import file3_tour
    return file3_tour.door_graph(game, scenario)


def start_patch(game, scenario, room, out, base=()):
    """A patch whose only change is the room the scenario's characters start in (tools/bh_studio.py's moved_start), laid over `base`"""
    import bh_studio
    import bh_studio_build
    members = bh_studio.moved_start(game, scenario, {"start_room": room})
    bh_studio_build.compose(game, {"rooms": {}}, str(out), list(base), members=members)
    return out


# ---------------------------------------------------------------------------------------------------------------------------------------
# One run

def hex_range(text):
    if not text:
        return []
    first, _, last = text.partition("-")
    return list(range(int(first, 16), int(last or first, 16) + 1))


def one_run(a, folder):
    """Runs the game for the settings `a` and returns the result (also written to folder/result.json)"""
    import ai_scenario as S
    folder = Path(folder)
    lines, problems = [], []
    started = time.time()

    def note(text):
        lines.append(f"{time.time() - started:6.1f}  {text}")

    result = {"game": a.game, "scenario": a.scenario, "kind": a.kind, "room": a.room, "seed": a.seed, "classic": a.classic, "name": folder.name}
    game = None
    try:
        english = Path(a.build) / f"english-{a.game}.patch"
        patches = [english] if english.exists() else []
        warp = None
        if a.room is not None:
            import bh_studio
            # (auto: the opening records when the scenario has them, the doors when it does not)
            warp = a.warp if a.warp != "auto" else "start" if bh_studio.start_room(a.game, a.scenario) is not None else "doors"
            result["warp"] = warp
        if warp == "start":
            folder.parent.mkdir(parents=True, exist_ok=True)
            try:
                patches = [start_patch(a.game, a.scenario, a.room, folder.parent / f"{folder.name}.patch", patches)]
            except ValueError as error:
                raise Stopped("STUCK", f"{error}: use --warp doors") from None
        graph = door_graph(a.game, a.scenario) if a.kind == "tour" or warp == "doors" else None
        game = Game(a.game, folder, a.build, a.limit, a.scale, patches, menu_keys(a.game, a.scenario, a.classic)[1])
        now = enter(game, a.scenario, a.settle, a.classic)
        note(f"in play: scenario {now['scenario']} room {now['room']}")
        game.send("snap 00_start")
        if warp == "doors":
            hops = path_by_doors(graph, now["room"], a.room)
            if hops is None:
                raise Stopped("STUCK", f"no doors lead from room {now['room']} to room {a.room}")
            for to, place in hops:
                put_player(game, *place[:2], place[2])
                time.sleep(a.hop_wait)
                if state(game)["room"] != to:
                    raise Stopped("STUCK", f"the door to room {to} did not open (still in room {state(game)['room']})")
        if a.room is not None and state(game)["room"] != a.room:
            raise Stopped("STUCK", f"room {state(game)['room']} came up, not {a.room}")
        watch = Watch(game, S.in_play, nudge, note, a.mortal)
        actions = iter(scripted_actions(Path(a.steps).read_text())) if a.steps else random_actions(a.seed)
        if a.kind == "tour":
            seen, closed = tour(game, watch, graph, actions, a.stay, a.hop_wait, note, a.limit - (time.time() - started) - 30)
            result["rooms_seen"], result["rooms_missed"] = sorted(seen), sorted(set(graph) - seen)
            result["doors_closed"] = sorted(closed)
        elif a.kind == "force":
            result["forced"] = len(force_actions(game, watch, hex_range(a.player), hex_range(a.enemy), a.per, note))
        else:
            result["actions"] = play_for(game, watch, actions, a.seconds, a.snap_every)
        watch.look()
        game.send("snap 99_end")
        time.sleep(1.5)
        result["rooms"] = watch.rooms
    except Stopped as stop:
        problems.append((stop.verdict, stop.reason))
    finally:
        if game is not None:
            was_alive = game.alive()
            code = game.quit()
            if game.timed_out:
                if not any(p[0] == "HANG" for p in problems):
                    problems.append(("HANG", f"the time limit of {a.limit} s ran out"))
            elif not was_alive and code != 0 and not any(p[0] == "CRASH" for p in problems):
                problems.append(("CRASH", f"the program ended with status {code}"))
    log = read_log((folder / "game.log").read_text(errors="replace") if (folder / "game.log").exists() else "", known_lines())
    problems += [("CRASH", f"fatal: {line}") for line in log["fatal"]] + [("MISSING", line) for line in log["missing"]]
    verdict = verdict_of(problems)
    if a.kind == "force" and verdict != "PASS":
        verdict = "FORCED"
    try:
        pictures = contact_sheet(folder / "shots", folder / "sheet.png", f"{a.game} scenario {a.scenario} {folder.name}: {verdict}")
    except ImportError:          # (the verdict does not need the sheet; `playtest.py sheet DIR` makes it later with a Python that has Pillow)
        pictures = len(list((folder / "shots").glob("*.png"))) if (folder / "shots").exists() else 0
        result["sheet"] = "not made: this Python has no Pillow"
    result.update(verdict=verdict, problems=[list(p) for p in problems], notes=log["notes"][:20], seconds=round(time.time() - started, 1),
                  log=lines, pictures=pictures)
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "result.json").write_text(json.dumps(result, indent=1))
    return result


def nudge(game):
    """Out of play: a cutscene is skipped (Escape), the status screen closed (Tab), as tools/ai_scenario.py's wait_for_play does"""
    import ai_scenario as S
    t = S.TASKS[game.game]
    active = S.tasks(game)
    if t["status"] in active:
        game.send("key Tab 0.3")
    elif t["cutscene"] in active:
        game.send("key Escape 0.3")


# ---------------------------------------------------------------------------------------------------------------------------------------
# Pictures and reports

def contact_sheet(shots, out, title, columns=5, size=(320, 224)):
    """The pictures of a folder on one page, each with its name under it. Returns how many.
    src: github.com/GalaxyNostalgia/Outbreak-PC tools/dev/session/sheet.sh (CC0): the idea of one sheet a run"""
    from PIL import Image, ImageDraw
    pictures = sorted(Path(shots).glob("*.png"), key=lambda p: p.stat().st_mtime) if Path(shots).exists() else []
    if not pictures:
        return 0
    label, head = 14, 18
    rows = -(-len(pictures) // columns)
    sheet = Image.new("RGB", (size[0] * columns, head + (size[1] + label) * rows), (16, 16, 16))
    draw = ImageDraw.Draw(sheet)
    draw.text((4, 3), title, fill=(255, 255, 255))
    for i, path in enumerate(pictures):
        x, y = (i % columns) * size[0], head + (i // columns) * (size[1] + label)
        try:
            sheet.paste(Image.open(path).convert("RGB").resize(size), (x, y))
        except OSError:
            draw.text((x + 4, y + 4), "unreadable picture", fill=(255, 80, 80))
        draw.text((x + 4, y + size[1] + 1), path.stem[:50], fill=(200, 200, 200))
    sheet.save(out)
    return len(pictures)


def report(out, results, skipped=()):
    """report.tsv (a line a run) and report.md (the counts, then every run that did not pass with its reason) in `out`"""
    out = Path(out)
    counts = {}
    for r in results:
        counts[r["verdict"]] = counts.get(r["verdict"], 0) + 1
    order = [v for v in ("PASS", "CRASH", "HANG", "STUCK", "MISSING", "FORCED") if v in counts]
    md = ["# Playthrough test", "", f"{len(results)} runs: " + ", ".join(f"{counts[v]} {v}" for v in order) + ".", ""]
    md += [f"Skipped: {text}" for text in skipped] + ([""] if skipped else [])
    failed = [r for r in results if r["verdict"] != "PASS"]
    if failed:
        md += ["| Run | Verdict | Why | Pictures |", "|---|---|---|---|"]
        md += [f"| {r['name']} | {r['verdict']} | {'; '.join(p[1] for p in r['problems'])[:300].replace('|', '/')} | {r['name']}/sheet.png |" for r in failed]
        md.append("")
    missed = [(r["name"], r["rooms_missed"]) for r in results if r.get("rooms_missed")]
    if missed:
        md += ["Rooms the tours did not reach (`playtest.py missed` makes their runs):", ""] + [f"- {name}: {rooms}" for name, rooms in missed] + [""]
    (out / "report.md").write_text("\n".join(md))
    rows = ["name\tgame\tscenario\tkind\tverdict\tseconds\trooms\twhy"]
    rows += [f"{r['name']}\t{r['game']}\t{r['scenario']}\t{r['kind']}\t{r['verdict']}\t{r['seconds']}\t{','.join(map(str, r.get('rooms', [])))}\t"
             f"{'; '.join(p[1] for p in r['problems'])}" for r in results]
    (out / "report.tsv").write_text("\n".join(rows) + "\n")
    return counts


# ---------------------------------------------------------------------------------------------------------------------------------------
# The run list

def scenarios():
    """[(game, number, name)] of both games, in the scenario selects' order (config/file3.toml)"""
    import bh_file3_registry as reg
    return [(s["source"], s["number"], s["name"]) for s in reg.load()["scenario"]]


def list_lines(games, rooms, seconds, quick=False, graph_of=door_graph):
    """The run list's lines: for each scenario a tour of its rooms, a play from its start, the same play as the Classic pass, and a forced-action run; with `rooms` a run
    starting in each room too; with `quick` only a one-minute play. `name TAB game TAB scenario TAB options`"""
    lines = []
    for game, number, title in scenarios():
        if game not in games:
            continue
        tag = f"{game}-s{number:02d}"
        lines.append(f"# {title} ({game}, scenario {number})")
        if quick:
            lines.append(f"{tag}-quick\t{game}\t{number}\t--kind play --seconds 60 --seed 1 --limit 420")
            lines.append(f"{tag}-quick-classic\t{game}\t{number}\t--kind play --seconds 60 --seed 1 --limit 420 --classic")
            continue
        found = sorted(graph_of(game, number))
        # (a tour's time limit: the way in, then each room's stay, the wait in its door and a door back)
        lines.append(f"{tag}-tour\t{game}\t{number}\t--kind tour --stay 12 --hop-wait 5 --limit {300 + 30 * len(found)}")
        lines.append(f"{tag}-play\t{game}\t{number}\t--kind play --seconds {seconds} --seed 1")
        lines.append(f"{tag}-classic\t{game}\t{number}\t--kind play --seconds {seconds} --seed 1 --classic")
        lines.append(f"{tag}-force\t{game}\t{number}\t--kind force --player 0-1F --enemy 0-1F --per 2 --limit 900")
        if rooms:
            for room in found:
                lines.append(f"{tag}-room{room:02d}\t{game}\t{number}\t--kind play --room {room} --seconds 45 --seed {room + 1}")
    return lines


def run_parser():
    ap = argparse.ArgumentParser(prog="playtest.py run", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", choices=GAMES)
    ap.add_argument("scenario", type=int)
    ap.add_argument("--kind", choices=("play", "tour", "force"), default="play")
    ap.add_argument("--room", type=int)
    ap.add_argument("--warp", choices=("auto", "start", "doors"), default="auto")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--steps")
    ap.add_argument("--seconds", type=float, default=120)
    ap.add_argument("--stay", type=float, default=20)
    ap.add_argument("--player", default="")
    ap.add_argument("--enemy", default="")
    ap.add_argument("--per", type=float, default=3)
    ap.add_argument("--limit", type=float, default=600)
    ap.add_argument("--settle", type=float, default=8)
    ap.add_argument("--hop-wait", type=float, default=6)
    ap.add_argument("--snap-every", type=float, default=15)
    ap.add_argument("--mortal", action="store_true")
    ap.add_argument("--classic", action="store_true")
    ap.add_argument("--scale", type=int, default=1)
    ap.add_argument("--build", default=str(ROOT / "build"))
    ap.add_argument("--out", default=str(ROOT / "build" / "playtest"))
    ap.add_argument("--name")
    return ap


def parse_list(text):
    """[(name, argument list for run_parser)] of a run list"""
    runs = []
    for line in text.splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        name, game, scenario, options = (line.split("\t") + [""])[:4]
        runs.append((name, [game, scenario] + options.split()))
    return runs


def run_all(argv):
    ap = argparse.ArgumentParser(prog="playtest.py all")
    ap.add_argument("list")
    ap.add_argument("--out", required=True)
    ap.add_argument("--build", default=str(ROOT / "build"))
    ap.add_argument("--game", choices=GAMES)
    ap.add_argument("--only", help="only the runs whose name contains this")
    ap.add_argument("--resume", action="store_true", help="keep the runs of --out that already have a result")
    o = ap.parse_args(argv)
    out = Path(o.out)
    out.mkdir(parents=True, exist_ok=True)
    results, skipped = [], []
    cannot = {g: can_run(g, o.build) for g in GAMES}
    for g, why in cannot.items():
        if why and (o.game in (None, g)):
            skipped.append(f"every {g} run: {why}")
    for name, words in parse_list(Path(o.list).read_text()):
        if (o.game and words[0] != o.game) or (o.only and o.only not in name) or cannot[words[0]]:
            continue
        why = not_its_scenario(words[0], int(words[1]))
        if why:
            skipped.append(f"{name}: {why}")
            continue
        done = out / name / "result.json"
        if o.resume and done.exists():
            results.append(json.loads(done.read_text()))
            continue
        a = run_parser().parse_args(words + ["--build", o.build])
        print(f"{name} ...", end=" ", flush=True)
        r = one_run(a, out / name)                       # one game at a time: the next starts when this one has ended
        print(f"{r['verdict']} ({r['seconds']:.0f} s)" + "".join(f"\n    {p[0]}: {p[1]}" for p in r["problems"]), flush=True)
        results.append(r)
        report(out, results, skipped)
    counts = report(out, results, skipped)
    print(f"{len(results)} runs: " + ", ".join(f"{n} {v}" for v, n in sorted(counts.items())) + f"; report: {out / 'report.md'}")
    for text in skipped:
        print("skipped:", text)
    return 0 if all(r["verdict"] in ("PASS", "FORCED") for r in results) and results else 1


def stored_results(folder):
    return [json.loads(p.read_text()) for p in sorted(Path(folder).glob("*/result.json"))]


def main(argv):
    if len(argv) < 2 or argv[1] not in ("list", "run", "all", "missed", "sheet"):
        print(__doc__)
        return 2
    verb, rest = argv[1], argv[2:]
    if verb == "list":
        ap = argparse.ArgumentParser(prog="playtest.py list")
        ap.add_argument("--game", choices=GAMES)
        ap.add_argument("--rooms", action="store_true")
        ap.add_argument("--quick", action="store_true")
        ap.add_argument("--seconds", type=int, default=180)
        o = ap.parse_args(rest)
        print("\n".join(list_lines([o.game] if o.game else GAMES, o.rooms, o.seconds, o.quick)))
        return 0
    if verb == "run":
        a = run_parser().parse_args(rest)
        why = not_its_scenario(a.game, a.scenario) or can_run(a.game, a.build)
        if why:
            print(f"cannot run: {why}")
            return 2
        name = a.name or f"{a.game}-s{a.scenario:02d}-{a.kind}" + (f"-room{a.room:02d}" if a.room is not None else "")
        r = one_run(a, Path(a.out) / name)
        print(f"{name}: {r['verdict']} in {r['seconds']:.0f} s; {r['pictures']} pictures: {Path(a.out) / name / 'sheet.png'}")
        for p in r["problems"]:
            print(f"  {p[0]}: {p[1]}")
        return 0 if r["verdict"] in ("PASS", "FORCED") else 1
    if verb == "all":
        return run_all(rest)
    if verb == "missed":
        for r in stored_results(rest[0]):
            for room in r.get("rooms_missed", []):
                print(f"{r['game']}-s{r['scenario']:02d}-room{room:02d}\t{r['game']}\t{r['scenario']}\t--kind play --room {room} --seconds 45 --seed {room + 1}")
        return 0
    results = stored_results(rest[0])
    for r in results:
        folder = Path(rest[0]) / r["name"]
        contact_sheet(folder / "shots", folder / "sheet.png", f"{r['game']} scenario {r['scenario']} {r['name']}: {r['verdict']}")
    report(rest[0], results)
    print(f"{len(results)} runs: {Path(rest[0]) / 'report.md'}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
